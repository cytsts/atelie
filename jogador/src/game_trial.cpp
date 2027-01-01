// SPDX-License-Identifier: MIT
#include "atelie/game_trial.h"

#include <algorithm>
#include <charconv>
#include <set>

#include "atelie/screen_view.h"

namespace atelie {
namespace {
constexpr const char* Tabs[] = {"chaves", "variaveis", "eventos"}, * Lists[] = {"chave", "variavel", "evento"};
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
std::vector<std::string> names(const Value& v) { const auto* t = v.as<std::string>(); const auto* l = v.as<Value::Texts>(); return t ? std::vector<std::string>{*t} : l ? std::vector<std::string>(l->begin(), l->end()) : std::vector<std::string>{}; }
Region safe_of(const GameView& v) { return v.safe.width > 0 ? Region{v.safe.x, v.safe.y, v.safe.width, v.safe.height} : Region{0, 0, float(v.width), float(v.height)}; }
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
        const auto one = [&](const Arguments& with) {
            for (const char* field : {"chave", "sem_chave"}) if (const auto i = with.find(field); i != with.end()) for (const std::string& n : names(i->second))
                if (n.starts_with("eu.")) add(Switches, events.story.home(s.piece) + n.substr(2), s.piece + " · " + n.substr(3), "");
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
    s.add("numero", "texto", "quadro", {{"visivel", false}}), s.add("fundo", "caixa", "quadro", {{"linha", true}, {"moldura", false}});
    for (const auto& [id, by] : Steps) s.add(id, "botao", "fundo", {{"texto", (by > 0 ? "+" : "−") + std::to_string(std::abs(by))}, {"visivel", false}});
    s.add("sair", "botao", "fundo", {{"texto", "@provas.sair"}}), s.add("aviso", "texto", "quadro", {{"tamanho", "pequeno"}});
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
    for (const int row : {0, found.empty() ? 0 : 1, 0}) put(Lists[part], "escolhido", row), screens.arrange();  // a lista vai à linha quando a escolhida muda; no fim, nenhuma fica marcada
    put("procura", "texto", tell("procura", {wanted + "_", game.languages.number(double(found.size())), game.languages.number(double(many))}));
    say(tell(found.empty() ? "nada" : found.size() < many ? "mais" : part == Switches ? "dica_chave" : part == Variables ? "dica_variavel" : "dica_evento"));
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
    for (const auto& [id, by] : Steps) put(id, "visivel", edits);
    if (edits) put("numero", "texto", tell("numero", {shorten(editing, 120), game.languages.number(state.number(editing)), number + "_"}));
}
void GameTrial::turn_to(Part p) {
    GameScreen* s = screens.find(Name);
    part = p, editing.clear(), number.clear();
    s->change("partes", "escolhida", Tabs[p]), s->change(GameScreen::Itself, "comeca", Lists[p]);
    screens.open(Name), find();                             // aberta de novo, o foco vai para a lista
}

// ---- abrir e fechar ----
void GameTrial::watch(const Actions& a) {
    const bool asked = has(a.held, K_F9) && !has(before, K_F9);
    before = a.held;
    for (const auto& keys : game.origins) for (const Source& s : keys) if (s.kind == Source::Key && s.input == K_F9) return;  // a pessoa deu o F9 a uma ação do jogo
    if (asked && events.tales.any && a.fingers().empty() && !has(a.held, MOUSE_1)) stage = Open, wanted.clear();  // com um dedo no meio de um gesto, o jogo ficaria sem saber que ele soltou
}
void GameTrial::begin() { gather(), build(), turn_to(part); }
void GameTrial::update(const Actions& a, const GameView& v, float seconds) {
    if (!v.brush) { stage = Closed; return; }
    if (stage == Leaving) {                                 // o que a fechou não é do jogo: ele volta com tudo solto
        before = a.held;
        if (a.held.empty() && a.fingers().empty()) stage = Closed;
        return;
    }
    v.brush->begin(v.width, v.height), screens.space = screen_space(*v.brush, safe_of(v), v.mm);
    if (!screens.is_open(Name)) begin();
    const auto down = [&](std::initializer_list<InputEnum> keys) { return std::any_of(keys.begin(), keys.end(), [&](InputEnum k) { return has(a.held, k); }); };
    std::vector<InputEnum> fresh;
    for (const InputEnum k : a.held) if (!has(before, k)) fresh.push_back(k);
    before = a.held;
    for (const InputEnum k : fresh) { write(k); if (stage != Open) return; }
    const bool confirm = down({K_ENTER, K_KP_ENTER, GPAD_A}), back = down({K_ESCAPE, GPAD_B});
    kept = kept && (confirm || back);
    const float s = screens.space.scale;
    ScreenInput in{.x = down({K_RIGHTARROW, GPAD_RIGHT}) - down({K_LEFTARROW, GPAD_LEFT}), .y = down({K_DOWNARROW, GPAD_DOWN}) - down({K_UPARROW, GPAD_UP}), .confirm = confirm && !kept, .back = back && !kept,
                   .previous = down({GPAD_L1}), .next = down({GPAD_R1}), .wheel = float(down({MOUSE_WHEEL_DOWN}) - down({MOUSE_WHEEL_UP})), .seconds = seconds, .lost = a.lost};
    if (a.cursor) in.mouse = Vec2{a.cursor->x / s, a.cursor->y / s};
    if (has(a.held, MOUSE_1)) in.finger = in.mouse; else if (const auto fingers = a.fingers(); !fingers.empty()) in.finger = Vec2{fingers[0].x / s, fingers[0].y / s};
    for (const ScreenEvent& e : screens.update(in)) { chosen(e); if (stage != Open) break; }
}
void GameTrial::paint(Brush& b, const GameView& v) {
    if (stage != Open || !screens.is_open(Name)) return;
    screens.space = screen_space(b, safe_of(v), v.mm), draw_screens(b, screens);
}

// ---- mudar ----
void GameTrial::write(InputEnum k) {
    if (k == K_F9) { stage = Leaving, screens.close(Name); return; }
    if (k == K_TAB) return turn_to(Part((part + 1) % 3));
    const char digit = k >= K_0 && k <= K_9 ? char('0' + (k - K_0)) : char(0), letter = k >= K_A && k <= K_Z ? char('a' + (k - K_A)) : k == K_SPACE || k == K_MINUS ? ' ' : digit;
    if (!editing.empty()) {
        if (k == K_ESCAPE) kept = true, editing.clear(), number.clear();
        else if ((k == K_ENTER || k == K_KP_ENTER) && !number.empty()) {
            double n = 0;
            kept = true;
            if (const auto [end, wrong] = std::from_chars(number.data(), number.data() + number.size(), n); wrong != std::errc() || end != number.data() + number.size()) return say(tell("numero_errado", {number}));
            return change(n);
        }
        else if (digit && number.size() < 15) number += digit;
        else if (k == K_MINUS) { if (number.starts_with('-')) number.erase(0, 1); else number.insert(0, 1, '-'); }
        else if ((k == K_PERIOD || k == K_COMMA) && number.find('.') == number.npos) number += '.';
        else if (k == K_BACKSPACE && !number.empty()) number.pop_back();
        else return;
        return fill();
    }
    if (k == K_BACKSPACE && !wanted.empty()) wanted.pop_back();
    else if (letter && wanted.size() < 60) wanted += letter;
    else return;
    find();
}
void GameTrial::change(double value) { events.story.state.set(editing, value), number.clear(), fill(), say(tell("mudou", {shorten(editing, 120), game.languages.number(events.story.state.number(editing))})); }
void GameTrial::chosen(const ScreenEvent& e) {
    if (e.control == "sair") { stage = Leaving, screens.close(Name); return; }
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
    else if (part == Variables) editing = one.name, number.clear(), fill(), say(tell("dica_numero"));
    else if (const std::string why = events.begin(one.name); !why.empty()) say(tell(why.c_str()));
    else stage = Leaving, screens.close(Name);
}
}  // namespace atelie
