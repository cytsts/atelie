// SPDX-License-Identifier: MIT
#include "atelie/game_trial.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <set>

#include "atelie/screen_view.h"

namespace atelie {
namespace {
constexpr const char* Tabs[] = {"chaves", "variaveis", "eventos"}, * Lists[] = {"chave", "variavel", "evento"};
constexpr int FirstAction = (1 << 20) + 100;                // longe das do jogo e das das telas dele
constexpr std::pair<const char*, int> Steps[] = {{"menos-10", -10}, {"menos-1", -1}, {"mais-1", 1}, {"mais-10", 10}};
bool has(const std::vector<InputEnum>& list, InputEnum k) { return std::find(list.begin(), list.end(), k) != list.end(); }
// Sem acento nem maiúscula, e com um espaço no lugar de todo sinal: "Porta da Adega" e "porta-da-adega" se acham do mesmo jeito.
std::string plain(std::string_view s) {
    static constexpr std::string_view Latin = "aaaaaaaceeeeiiiidnooooo ouuuuy  aaaaaaaceeeeiiiidnooooo ouuuuy y";  // de À a ÿ
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        const auto c = uint8_t(s[i]);
        if (c == 0xC3 && i + 1 < s.size()) o += Latin[uint8_t(s[++i]) & 63];
        else if (c >= 'A' && c <= 'Z') o += char(c + 32);
        else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) o += char(c);
        else if (c < 0x80) o += ' ';
    }
    return o;
}
std::string shorten(std::string s, size_t most) {
    if (s.size() <= most) return s;
    while (most > 0 && (uint8_t(s[most]) & 0xC0) == 0x80) most--;
    return s.substr(0, most) + "…";
}
}  // namespace

// ---- o que há ----
void GameTrial::gather() {
    for (auto& list : all) list.clear();
    const Tales& tales = events.tales;
    const GameState& state = events.story.state;
    std::set<std::string, std::less<>> seen;
    const auto add = [&](Part p, const std::string& name, const std::string& label, const std::string& about) { if (p != Switches || seen.insert(name).second) all[p].push_back({name, label, about, plain(label + " " + about)}); };
    const auto seats = events.seats();
    for (const Story::Place& s : seats) {                   // as próprias das peças desta cena, que não estão em estado.toml: as que o evento delas diz
        const std::string home = events.story.home(s.piece);
        const auto one = [&](const Arguments& with) {
            for (const char* field : {"chave", "sem_chave"}) if (const auto i = with.find(field); i != with.end()) for (const std::string& n : Story::switches(i->second, home))
                if (n.starts_with(home + ".")) add(Switches, n, s.piece + " · " + n.substr(home.size() + 1), "");
        };
        for (const EventPage& p : tales.events.find(s.event)->second.pages) { one(p.fields); for (const EventLine& l : p.lines) one(l.with); }
    }
    for (const auto& [name, about] : tales.state.switches) add(Switches, name, name, about);
    for (const std::string& name : state.switches) add(Switches, name, name, "");  // as que um script ligou, e as das outras cenas
    for (const auto& [name, about] : tales.state.variables) add(Variables, name, name, about);
    for (const auto& [name, value] : state.variables) if (!tales.state.variables.contains(name)) add(Variables, name, name, "");
    for (const auto& [name, e] : tales.events) {
        const auto title = e.fields.find("nome");
        const auto* t = title == e.fields.end() ? nullptr : title->second.as<std::string>();
        const auto seat = std::find_if(seats.begin(), seats.end(), [&](const Story::Place& s) { return s.event == name; });
        add(Events, name, name, (t ? game.languages.say(*t) : "") + (seat == seats.end() || seat->piece.empty() ? "" : (t ? " · " : "") + seat->piece));
    }
}
void GameTrial::build() {
    GameScreen s;
    s.add("quadro", "caixa", "", {{"largura", 1400}}), s.add("procura", "texto", "quadro"), s.add("partes", "abas", "quadro");
    for (int i = 0; i < 3; i++) s.add(Tabs[i], "aba", "partes", {{"texto", std::string("@provas.") + Tabs[i]}}), s.add(Lists[i], "lista", Tabs[i], {{"linhas", 7}});
    s.add("numero", "texto", "quadro", {{"visivel", false}}), s.add("fundo", "caixa", "quadro", {{"linha", true}, {"moldura", false}, {"visivel", false}});
    for (const auto& [id, by] : Steps) s.add(id, "botao", "fundo", {{"texto", (by > 0 ? "+" : "-") + std::to_string(std::abs(by))}});
    s.add("sair", "botao", "quadro", {{"texto", "@provas.sair"}}), s.add("aviso", "texto", "quadro", {{"tamanho", "pequeno"}});
    s.change(GameScreen::Itself, "volta", "sair");
    screens.words = [this](const std::string& written) { return game.languages.say(written); };
    screens.put(Name, std::move(s));
}
void GameTrial::put(const char* id, const char* field, const Value& v) {
    GameScreen* s = screens.find(Name);
    const auto* t = v.as<std::string>();
    s->change(id, field, t && t->starts_with('@') ? Value("@" + *t) : v);
}
void GameTrial::find() {
    std::vector<std::string> words(1);
    for (const char c : plain(wanted)) if (c == ' ') words.emplace_back(); else words.back() += c;
    found.clear();
    const auto& list = all[part];
    for (size_t i = 0; i < list.size(); i++) if (std::all_of(words.begin(), words.end(), [&](const std::string& w) { return list[i].looked.find(w) != std::string::npos; })) found.push_back(i);
    const size_t many = found.size();
    found.resize(std::min(many, MostRows));
    fill();
    to_first_row();
    put("procura", "texto", tell("procura", {wanted + "_", game.languages.number(double(found.size())), game.languages.number(double(many))}));
    say(tell(list.empty() ? std::array{"sem_chave", "sem_variavel", "sem_evento"}[part] : found.empty() ? "nada" : found.size() < many ? "mais" : part == Switches ? "dica_chave" : part == Variables ? "dica_variavel" : "dica_evento"));
}
void GameTrial::to_first_row() {                            // a lista vai à linha quando a escolhida muda: escolhe a primeira, e no fim nenhuma fica marcada
    for (const int row : {0, found.empty() ? 0 : 1, 0}) put(Lists[part], "escolhido", row), screens.arrange();
}
void GameTrial::fill() {
    const GameState& state = events.story.state;
    Value::Texts rows;
    for (const size_t i : found) {
        const Entry& e = all[part][i];
        const std::string now = part == Switches ? ": " + tell(state.on(e.name) ? "ligada" : "desligada") : part == Variables ? ": " + game.languages.number(state.number(e.name)) : "";
        rows.push_back(shorten(e.label, 120) + now + (e.about.empty() ? "" : " · " + shorten(e.about, 120)));
        if (rows.back().starts_with('@')) rows.back() = "@" + rows.back();
    }
    put(Lists[part], "itens", rows);
    const bool edits = part == Variables && !editing.empty();
    put("numero", "visivel", edits);
    put("fundo", "visivel", edits);
    if (edits) put("numero", "texto", tell("numero", {shorten(editing, 120), game.languages.number(state.number(editing)), typed() + "_"}));
}
std::string GameTrial::typed() const {
    std::string s = number;
    if (const size_t dot = s.find('.'); dot != s.npos) s.replace(dot, 1, game.languages.text("numero.virgula"));
    return s;
}
void GameTrial::turn_to(Part p) {
    GameScreen* s = screens.find(Name);
    part = p, editing.clear(), number.clear();
    s->change("partes", "escolhida", Tabs[p]), s->change(GameScreen::Itself, "comeca", Lists[p]);
    screens.open(Name), find();                             // aberta de novo, o foco vai para a lista
}

// ---- abrir e fechar ----
void GameTrial::watch(Actions& a) {
    const bool asked = has(a.held, K_F9) && !has(before, K_F9);
    before = a.held;
    for (const auto& keys : game.origins) for (const Source& s : keys) if (s.kind == Source::Key && s.input == K_F9) return;  // a pessoa deu o F9 a uma ação do jogo
    if (asked && events.tales.any && a.fingers().empty() && !has(a.held, MOUSE_1)) stage = Open, wanted.clear(), keys.emplace(a, FirstAction, true);  // com um dedo no meio de um gesto, o jogo ficaria sem saber que ele soltou
}
void GameTrial::leave() { stage = Leaving, screens.close(Name), keys->release(), keys.reset(); }
void GameTrial::begin() { gather(), build(), turn_to(part); }
void GameTrial::update(Actions& a, const GameView& v, float seconds) {
    if (!v.brush && stage == Open) leave();
    if (stage == Leaving) {                                 // o que a fechou não é do jogo: ele volta com tudo solto
        before = a.held;
        if (a.held.empty() && a.fingers().empty()) stage = Closed;
        return;
    }
    v.brush->begin(v.width, v.height), fit_screens(screens, *v.brush, v);
    if (!screens.is_open(Name)) begin();
    std::vector<InputEnum> fresh;
    for (const InputEnum k : a.held) if (!has(before, k)) fresh.push_back(k);
    before = a.held;
    for (const InputEnum k : fresh) { write(k); if (stage != Open) return; }
    ScreenInput in = keys->read(screens, seconds, a.cursor);
    kept = kept && (in.confirm || in.back), in.confirm = in.confirm && !kept, in.back = in.back && !kept;
    for (const ScreenEvent& e : screens.update(in)) { chosen(e); if (stage != Open) break; }
}
void GameTrial::paint(Brush& b, const GameView& v) {
    if (stage != Open || !screens.is_open(Name)) return;
    fit_screens(screens, b, v), draw_screens(b, screens);
}

// ---- mudar ----
void GameTrial::write(InputEnum k) {
    static constexpr std::pair<InputEnum, InputEnum> Pad[] = {{K_KP_INS, K_0}, {K_KP_END, K_1}, {K_KP_DOWNARROW, K_2}, {K_KP_PGDN, K_3}, {K_KP_LEFTARROW, K_4}, {K_KP_NUMPAD_5, K_5}, {K_KP_RIGHTARROW, K_6}, {K_KP_HOME, K_7},
                                                              {K_KP_UPARROW, K_8}, {K_KP_PGUP, K_9}, {K_KP_MINUS, K_MINUS}, {K_KP_DEL, K_PERIOD}};  // o teclado numérico: o motor dá a tecla, e não o que o NumLock faz dela
    for (const auto& [pad, same] : Pad) if (k == pad) k = same;
    if (k == K_F9) return leave();
    if (k == K_TAB) return turn_to(Part((part + 1) % 3));
    const char digit = k >= K_0 && k <= K_9 ? char('0' + (k - K_0)) : char(0), letter = k >= K_A && k <= K_Z ? char('a' + (k - K_A)) : k == K_SPACE || k == K_MINUS ? ' ' : digit;
    if (!editing.empty()) {
        if (k == K_ESCAPE || k == GPAD_B || k == GPAD_START) {
            if (changed) return;                            // não há número no meio: fecha a tela, como nas outras abas
            kept = true, editing.clear(), number.clear();
        }
        else if ((k == K_ENTER || k == K_KP_ENTER) && !number.empty()) {
            double n = 0;
            kept = true;
            if (const auto [end, wrong] = std::from_chars(number.data(), number.data() + number.size(), n); wrong != std::errc() || end != number.data() + number.size()) return say(tell("numero_errado", {typed()}));
            return change(n);
        }
        else if (digit && number.size() < 15) number += digit;
        else if (k == K_MINUS) { if (number.starts_with('-')) number.erase(0, 1); else number.insert(0, 1, '-'); }
        else if ((k == K_PERIOD || k == K_COMMA) && number.find('.') == number.npos) number += '.';
        else if (k == K_BACKSPACE && !number.empty()) number.pop_back();
        else return;
        changed = false;
        return fill();
    }
    if (k == K_BACKSPACE && !wanted.empty()) wanted.pop_back();
    else if (letter && wanted.size() < 60) wanted += letter;
    else return;
    find();
}
void GameTrial::change(double value) { events.story.state.set(editing, value), number.clear(), changed = true, fill(), say(tell("mudou", {shorten(editing, 120), game.languages.number(events.story.state.number(editing))})); }
void GameTrial::chosen(const ScreenEvent& e) {
    if (e.control == "sair") return leave();
    if (e.control == "partes") {
        for (int i = 0; i < 3; i++) if (e.value == Value(Tabs[i])) part = Part(i), editing.clear(), number.clear(), find();
        return;
    }
    for (const auto& [id, by] : Steps) if (e.control == id && !editing.empty()) return change(events.story.state.number(editing) + by);
    const auto* row = e.value.as<double>();
    if (e.control != Lists[part] || !row || *row < 1 || *row > double(found.size())) return;
    const Entry& one = all[part][found[size_t(*row) - 1]];
    put(Lists[part], "escolhido", 0);
    GameState& state = events.story.state;
    if (part == Switches) state.turn(one.name, !state.on(one.name)), fill(), say(tell("mudou", {shorten(one.label, 120), tell(state.on(one.name) ? "ligada" : "desligada")}));
    else if (part == Variables) editing = one.name, number.clear(), changed = false, fill(), say(tell("dica_numero"));
    else if (const std::string why = events.begin(one.name); !why.empty()) say(tell(why.c_str()));
    else leave();
}
}  // namespace atelie
