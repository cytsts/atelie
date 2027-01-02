// SPDX-License-Identifier: MIT
#include "atelie/event_panel.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <set>

#include "atelie/image.h"
#include "atelie/screen_view.h"
#include "atelie/text_keys.h"

namespace atelie {
using F = EventField;
namespace {
constexpr int FirstFigure = 700000;                         // no pincel, longe dos números das outras figuras
constexpr size_t LongestTyped = 8000;                       // em bytes, como um texto de idioma
constexpr const char* Aside = "O lugar sumiu: o texto está guardado ao lado";
constexpr const char* Nothing = "Nenhum comando está escolhido: clique num, ou use as setas";
const Color Wrong = hex(0xE8836B);
std::string quote(const std::string& s) { return Value(s).write(); }
std::string text_of(const Arguments& with, std::string_view f) { const auto i = with.find(f); const auto* t = i == with.end() ? nullptr : i->second.as<std::string>(); return t ? *t : ""; }
// Sem acento e em minúsculas, para procurar e para fazer um nome de arquivo.
std::string plain(const std::string& s) {
    static const std::map<std::string, char> Same{{"á", 'a'}, {"à", 'a'}, {"â", 'a'}, {"ã", 'a'}, {"ä", 'a'}, {"é", 'e'}, {"ê", 'e'}, {"è", 'e'}, {"í", 'i'}, {"î", 'i'}, {"ó", 'o'}, {"ô", 'o'}, {"õ", 'o'}, {"ö", 'o'}, {"ú", 'u'}, {"ü", 'u'}, {"ç", 'c'}, {"ñ", 'n'},
                                                  {"Á", 'a'}, {"À", 'a'}, {"Â", 'a'}, {"Ã", 'a'}, {"É", 'e'}, {"Ê", 'e'}, {"Í", 'i'}, {"Ó", 'o'}, {"Ô", 'o'}, {"Õ", 'o'}, {"Ú", 'u'}, {"Ü", 'u'}, {"Ç", 'c'}};
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (uint8_t(s[i]) == 0xC3 && i + 1 < s.size()) if (const auto a = Same.find(s.substr(i, 2)); a != Same.end()) { o += a->second, i++; continue; }
        o += s[i] >= 'A' && s[i] <= 'Z' ? char(s[i] - 'A' + 'a') : s[i];
    }
    return o;
}
std::string slug(const std::string& title, char gap = '-') {
    std::string o;
    for (const char c : plain(title)) { if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || (c == '/' && gap == '-')) o += c; else if (!o.empty() && o.back() != gap) o += gap; }
    while (!o.empty() && (o.back() == gap || o.back() == '/')) o.pop_back();
    while (!o.empty() && !(o[0] >= 'a' && o[0] <= 'z')) o.erase(0, 1);
    return o.substr(0, 60);
}
bool found(const std::string& in, const std::string& what) { return what.empty() || plain(in).find(what) != std::string::npos; }
size_t before(const std::string& s, size_t i) { while (i > 0 && (uint8_t(s[--i]) & 0xC0) == 0x80) {} return i; }
size_t after(const std::string& s, size_t i) { if (i < s.size()) i++; while (i < s.size() && (uint8_t(s[i]) & 0xC0) == 0x80) i++; return i; }
std::string plain_about(std::string s) { std::erase(s, '`'); return s; }  // as crases são do guia
std::string trimmed(std::string s) { return s.erase(0, std::min(s.find_first_not_of(' '), s.size())); }
std::vector<std::string> split(const std::string& s) {      // os nomes de um campo que leva vários, separados por vírgula; o último pode estar vazio
    std::vector<std::string> all;
    for (size_t from = 0; from <= s.size();) { const size_t cut = std::min(s.find(',', from), s.size()); all.push_back(trimmed(s.substr(from, cut - from))), from = cut + 1; }
    return all;
}
// Para onde foi a linha `at` da versão de antes: o que há de igual no começo e no fim não mudou, e no meio vale a igual mais perto. Nada: ela mudou, ou saiu.
std::optional<int> moved(const EventLines& was, const EventLines& is, int at) {
    size_t from = 0, tail = 0;
    while (from < was.size() && from < is.size() && was[from] == is[from]) from++;
    while (was.size() - tail > from && is.size() - tail > from && was[was.size() - 1 - tail] == is[is.size() - 1 - tail]) tail++;
    if (at < int(from)) return at;
    if (at >= int(was.size() - tail)) return at + int(is.size()) - int(was.size());
    std::optional<int> best;
    for (int i = int(from); i < int(is.size() - tail); i++) if (is[size_t(i)] == was[size_t(at)] && (!best || std::abs(i - at) < std::abs(*best - at))) best = i;
    return best;
}
bool is_open_part(const EventCommand& c) { return c.order == EventCommand::Part; }
Arguments with_value(const std::string& f, const std::string& v) { Arguments a; a.emplace(f, v); return a; }
}  // namespace

EventPanel::EventPanel(Editor& e, std::string folder, std::string scene_file) : desk(e, std::move(folder), std::move(scene_file), true), editor(e) {
    talk.words = [this](const std::string& written) { return desk.tales().languages.say(written); };
    talk.figure = [this](const std::string& file) -> std::optional<ScreenPicture> {
        const auto [i, fresh] = figures.try_emplace(file, -1);
        if (fresh && file.find("..") == file.npos && !file.starts_with('/')) {
            const auto bytes = load_file(desk.folder + "/" + file);
            if (Pixels p = decode_image(bytes.data(), bytes.size(), 4); p.width) brush->set_picture(i->second = FirstFigure + int(figures.size()), p.width, p.height, std::move(p.data));
        }
        return i->second < 0 ? std::nullopt : std::optional(ScreenPicture{i->second});
    };
}

// ---- onde se está ----
const EventFile* EventPanel::file() const { const auto& all = const_cast<EventPanel*>(this)->desk.tales().events; const auto i = all.find(now); return i == all.end() ? nullptr : &i->second; }
const EventPage* EventPanel::sheet() const { const EventFile* f = file(); return f ? f->find(leaf) : nullptr; }
const EventPage* EventPanel::page_of(const std::string& event, const std::string& page) const { const auto& all = const_cast<EventPanel*>(this)->desk.tales().events; const auto i = all.find(event); return i == all.end() ? nullptr : i->second.find(page); }
bool EventPanel::drafting() const { return draft && on_draft && draft->event == now && draft->page == leaf; }
const EventLine* EventPanel::picked() const {
    if (drafting()) return &draft->lines[0];
    const EventPage* p = sheet();
    return p && row >= 0 && row < int(p->lines.size()) ? &p->lines[size_t(row)] : nullptr;
}
const EventLine* EventPanel::marked() const { return about_event ? nullptr : picked(); }
// De quem são os campos que se veem. O campo aberto guarda isto, e não a cópia do que mostra: quem muda de lugar o leva junto, e quem some o larga.
EventPanel::Place EventPanel::here() const {
    if (tab == Tab::Pieces) return {tab, chosen, "", -1, false};
    if (tab == Tab::Names) return {tab, kind, name, -1, false};
    if (tab != Tab::Events) return {tab, "", "", -1, false};
    return {tab, now, about_event ? "" : leaf, about_event ? Place::Event : menu ? Place::Menu : drafting() ? draft->at : row, drafting()};
}
void EventPanel::select(int r) { row = r, on_draft = menu = about_event = false, rolled["formulario"] = 0, talk_page_at = 0; }
void EventPanel::show(const std::string& event, const std::string& page, int r) {
    if (!commit()) return;
    tab = Tab::Events, now = event, leaf = page;
    if (const EventFile* f = file(); f && !f->find(leaf)) leaf = f->pages.empty() ? "" : f->pages[0].name;
    select(r), to_reveal["comandos"] = size_t(std::max(0, r + 1));
}
void EventPanel::go(const std::string& file, int l, const std::string& piece) {
    if (!commit()) return;                                  // antes de achar a linha: gravar pode mudá-la de número
    const auto& t = desk.tales();
    if (file.starts_with("eventos/") && file.ends_with(EventFile::Ending)) {
        const std::string event = file.substr(8, file.size() - 8 - EventFile::Ending.size());
        const auto i = t.events.find(event);
        if (i == t.events.end()) { refused = true, message = file + " não abre: conserte-o no arquivo. Assim que ele for gravado, entra aqui"; return; }
        std::string page = piece;
        int r = -1;
        for (const EventPage& p : i->second.pages) for (size_t k = 0; k < p.lines.size(); k++) if (p.lines[k].line == l && l) page = p.name, r = int(k);
        show(event, page, r);
    } else if (file == desk.scene && !file.empty()) {
        tab = Tab::Pieces, chosen = piece;
        if (choose_piece) choose_piece(piece);
    } else if (file.ends_with(StateFile::Name)) {
        tab = Tab::Names, name.clear();
        for (const auto& [what, n] : t.state.places) if (n == l && l) { if (what.starts_with("chave ")) kind = "chave", name = what.substr(6); if (what.starts_with("variavel ")) kind = "variavel", name = what.substr(9); }
    } else refused = false, message = "Está em " + file + (l ? ", linha " + std::to_string(l) : "") + (piece.empty() ? "" : ", em " + piece) + ": este arquivo não se muda por aqui";
}
const std::string* EventPanel::wrong(int l) const { const auto i = flaw_at.find({Tales::file_of(now), l}); return l && i != flaw_at.end() ? &i->second : nullptr; }

// ---- o que se faz ----
std::string EventPanel::say(const Answer& a) {
    refused = !a.ok, message = a.ok ? "" : a.said, idle = 0;
    if (!desk.news.empty()) { const std::string news = std::exchange(desk.news, {}); if (a.ok) message = news, refused = !desk.unsaved().empty(); }
    return a.ok ? "" : a.said;
}
// De que uso se trata, mesmo depois de o evento aberto trocar de nome, que muda a ordem da lista.
std::string EventPanel::same_use(const EventUse& u) const { return (u.file == Tales::file_of(now) ? "este" : u.file) + "|" + u.page + "|" + std::to_string(u.line) + "|" + u.command; }
std::string EventPanel::head() const { return "evento nome=" + quote(now); }
bool EventPanel::run(const std::vector<std::string>& lines) { std::vector<std::string> all{head()}; all.insert(all.end(), lines.begin(), lines.end()); return say(desk.run(all)).empty(); }
Answer EventPanel::on_scene(const std::vector<std::string>& lines) { return run_scene ? run_scene(lines) : editor.run(lines); }
static std::string written(const EventLines& lines) { std::string o; for (const EventLine& l : lines) o += (o.empty() ? "" : "\n") + l.write(); return o; }
// Um comando mudou, ou nasce: se já serve, entra; se não, fica pela metade, à vista, com o que falta.
void EventPanel::put_line(EventLine l) {
    Draft d = drafting() ? *draft : Draft{now, leaf, row, false, {}, ""};
    if (d.lines.empty()) d.lines.push_back(l); else d.lines[0] = std::move(l);
    const Answer a = desk.run({head(), d.fresh ? "por pagina=" + quote(leaf) + " linha=" + std::to_string(d.at + 1) + " texto=" + quote(written(d.lines)) : "trocar pagina=" + quote(leaf) + " linha=" + std::to_string(d.at + 1) + " texto=" + quote(d.lines[0].write())});
    say(a);
    if (a.ok) { put_at = d.fresh ? d.at : -1, draft.reset(), on_draft = false, row = d.at; to_reveal["comandos"] = size_t(row + 1); return; }
    d.why = a.said, draft = std::move(d), on_draft = true;
}
void EventPanel::start(const EventCommand& c) {
    const EventPage* p = sheet();
    if (!p) return;
    if (draft) { refused = true, message = "Há um comando pela metade: complete, ou desista dele com Esc", now = draft->event, leaf = draft->page, on_draft = true, menu = false; return; }
    int where = row + 1;                                    // embaixo do escolhido; de uma escolha, depois dela inteira, pois dentro só vão as respostas
    if (const EventLine* l = picked()) if (l->name == "escolha" || l->name == "batalha") where = int(event_end(p->lines, size_t(row)));
    draft = Draft{now, leaf, where, true, first_lines(c), ""}, on_draft = true, menu = false, about_event = false, rolled["formulario"] = 0;
    put_line(draft->lines[0]);
    if (!draft) { if (c.rules.empty() && !c.conditions) return; }
    else refused = false, message = "Falta completar: " + draft->why, to_reveal["comandos"] = size_t(where + 1);
    for (const F& f : c.rules) if (f.needed || draft) { wanted = "campo-" + f.name; break; }
}
void EventPanel::insert(EventLines lines) {
    const EventPage* p = sheet();
    if (!p || lines.empty()) return;
    const int where = row < 0 || !marked() ? 0 : int(event_end(p->lines, size_t(row)));
    if (run({"por pagina=" + quote(leaf) + " linha=" + std::to_string(where + 1) + " texto=" + quote(written(lines))})) select(where), to_reveal["comandos"] = size_t(where + 1);
}
void EventPanel::put_part(const std::string& part) {        // uma resposta a mais, ou o senão: no fim do bloco
    const EventPage* p = sheet();
    if (!p || row < 0) return;
    const int where = int(event_end(p->lines, size_t(row))) - 1;
    EventLine l;
    l.name = part;
    if (part == "opcao") l.with = with_value("texto", "Outra resposta");
    if (run({"por pagina=" + quote(leaf) + " linha=" + std::to_string(where + 1) + " texto=" + quote(l.write())})) { select(where), to_reveal["comandos"] = size_t(where + 1); if (part == "opcao") wanted = "campo-texto"; }
}
void EventPanel::copy() {
    const EventPage* p = sheet();
    if (!p || drafting()) return;
    if (!marked()) { refused = true, message = Nothing; return; }
    board.assign(p->lines.begin() + row, p->lines.begin() + long(event_end(p->lines, size_t(row))));
    refused = false, message = std::to_string(board.size()) + (board.size() == 1 ? " linha copiada" : " linhas copiadas") + ": Ctrl+V põe embaixo do comando escolhido, também noutra página ou noutro evento";
}
void EventPanel::cut() { look_outside(), copy(); if (marked() && !drafting()) erase(); }
void EventPanel::paste_lines() { look_outside(); if (board.empty()) refused = true, message = "Não há comando copiado: escolha um e aperte Ctrl+C"; else insert(board); }
void EventPanel::twice() {
    look_outside();
    const EventPage* p = sheet();
    if (!p || drafting()) return;
    if (!marked()) { refused = true, message = Nothing; return; }
    insert(EventLines(p->lines.begin() + row, p->lines.begin() + long(event_end(p->lines, size_t(row)))));
}
void EventPanel::erase() {
    if (drafting()) { draft.reset(), on_draft = false, message = "O comando pela metade saiu", refused = false; return; }
    const EventPage* p = sheet();
    if (!p) return;
    if (!marked()) { refused = true, message = Nothing; return; }
    if (p->lines[size_t(row)].name == "fim") { refused = true, message = "O fim sai com o bloco dele: escolha a linha que o abre"; return; }
    const int r = row;
    if (run({"tirar pagina=" + quote(leaf) + " linha=" + std::to_string(row + 1)})) select(sheet() ? std::min(r, int(sheet()->lines.size()) - 1) : -1);
}
// Um lugar para cima, ou para baixo: o primeiro em que o evento continua certo, entrando e saindo dos blocos.
void EventPanel::move(bool up) {
    const EventPage* p = sheet();
    if (!p || !marked() || drafting()) return;
    const EventLines lines = p->lines;
    const int count = int(lines.size()), end = int(event_end(lines, size_t(row)));
    std::string why = up ? "já é o primeiro" : "já é o último";
    for (int to = up ? row - 1 : end + 1; up ? to >= 0 : to <= count; to += up ? -1 : 1) {
        const Answer a = desk.run({head(), "mover pagina=" + quote(leaf) + " linha=" + std::to_string(row + 1) + " para=" + std::to_string(to + 1)});
        if (a.ok) { say(a), select(up ? to : to - (end - row)), to_reveal["comandos"] = size_t(row + 1); return; }
        why = a.said;
    }
    refused = true, message = "Não dá para mover: " + why;
}
void EventPanel::new_event(const std::string& title, const std::string& piece) {
    const auto owner = editor.scene().pieces.find(piece);
    const std::string asked = owner == editor.scene().pieces.end() ? "" : owner->second.text("evento.nome");  // o que já se escreveu na peça vale mais que o nome dela
    const std::string like = good_event(asked) ? asked : slug(title), id = desk.free_name("evento", like.empty() ? "evento" : like);
    const bool links = !piece.empty() && asked != id;
    const std::string fresh = "evento nome=" + quote(id) + " titulo=" + quote(title);
    if (links) {                                            // com a peça, num passo só: a peça primeiro, e o evento no mesmo passo
        if (!say(desk.run({fresh}, true)).empty() || !say(on_scene({"mudar peca=" + quote(piece) + " campo=\"evento.nome\" valor=" + quote(id)})).empty()) return;
    }
    if (!say(desk.run({fresh}, false, links)).empty()) return;
    show(id), message = "O evento está em " + Tales::file_of(id), refused = false;
}
void EventPanel::new_page() {
    const std::string id = desk.free_name("pagina", "pagina", now);
    if (run({"pagina nome=" + quote(id)})) show(now, id), first_tab = size_t(-1), message = "A página nova vale quando as condições dela servem. De várias que servem, vale a última", wanted = "pagina-chave";
}
void EventPanel::link(const std::string& piece, const std::string& event) { say(on_scene({event.empty() ? "tirar peca=" + quote(piece) + " campo=\"evento.nome\"" : "mudar peca=" + quote(piece) + " campo=\"evento.nome\" valor=" + quote(event)})); }
std::string EventPanel::new_item(const std::string& title, std::string& id) {
    const std::string type = desk.tales().item_types()[0];
    if (!editor.cards().types.contains(type)) if (const Answer a = desk.begin(); !a.ok) return a.said;
    const auto t = editor.cards().types.find(type);
    if (t == editor.cards().types.end()) return "não há o tipo de ficha " + type;
    id = desk.free_name("item", slug(title).empty() ? "item" : slug(title));
    std::vector<std::string> lines{"criar_ficha tipo=" + quote(type) + " nome=" + quote(id)};
    if (t->second.find("nome")) lines.push_back("mudar_ficha tipo=" + quote(type) + " nome=" + quote(id) + " campo=\"nome\" valor=" + quote(title));
    const Answer a = on_scene(lines);
    if (a.ok) card_changes++;
    return a.ok ? "" : a.said;
}
std::string EventPanel::rename(const std::string& what, const std::string& from, const std::string& to) {
    const Answer a = desk.rename(what, from, to);
    say(a);
    if (!a.ok) return a.said;
    size_t places = 0;
    for (size_t i = 0; (i = a.said.find("\n+ ", i)) != a.said.npos; i++) places++;
    message = from + " agora é " + to + (places ? ", em " + std::to_string(places) + (places == 1 ? " linha" : " linhas") : "");
    refused = false;
    for (const auto& [part, bad] : {std::pair{"AINDA SÓ AQUI", true}, {"ainda usam", true}, {"não abre, e pode", true}, {"Grave a cena", false}}) if (const size_t at = a.said.find(part); at != a.said.npos) {
        const size_t start = a.said.rfind('\n', at) + 1;
        message = a.said.substr(start, a.said.find('\n', at) - start) + ". " + message, refused |= bad;
    }
    (what == "evento" ? now : name) = to;
    return "";
}
void EventPanel::test(const std::string& event) {
    report.clear();
    const EventReport r = desk.test(event, report);
    refused = r.fell > 0;
    message = !r.ran ? "Nenhum caso de teste" + (event.empty() ? "" : " faz o evento " + event) : std::to_string(r.ran) + (r.ran == 1 ? " caso, " : " casos, ") + (r.fell ? std::to_string(r.fell) + (r.fell == 1 ? " caiu" : " caíram") : "todos passaram");
}

// ---- as escolhas prontas ----
std::vector<EventPanel::Choice> EventPanel::choices(const F& f) {
    std::vector<Choice> all;
    const Tales& t = desk.tales();
    const auto cards = [&](const std::string& type) { if (const auto i = t.cards.cards.find(type); i != t.cards.cards.end()) for (const auto& [id, c] : i->second) all.push_back({id, t.languages.say(t.card_name(id)), type}); };
    const auto pieces = [&] { for (const auto& [id, p] : editor.scene().pieces) all.push_back({id, p.name.empty() ? id : p.name, "nesta cena"}); };
    const auto files = [&](const std::vector<std::string>& ends, const std::string& under = "") { for (const std::string& n : desk.files(ends, under)) all.push_back({n, n, ""}); };
    for (const std::string& o : f.options) all.push_back({o, f.name == "gatilho" ? trigger_title(o) : o, ""});
    const auto owns = [&] {                                 // os valores que as peças dão a este evento
        if (!own_here || own_value(f, Value("eu.x")).empty()) return;
        std::set<std::string> own;
        for (const auto& [id, p] : editor.scene().pieces) if (p.text("evento.nome") == now) for (const auto& [n, v] : p.fields) if (n.starts_with(OwnPart)) own.insert(n.substr(OwnPart.size()));
        for (const std::string& n : own) all.push_back({"eu." + n, "o valor " + n + " da peça", "cada peça diz o seu"});
    };
    if (f.points != F::Words) owns();                       // num texto, primeiro as chaves
    switch (f.points) {
    case F::Cell: case F::Nothing: break;
    case F::Switch: {
        std::set<std::string> own{"eu.aberto"};
        if (const EventFile* e = file()) for (const EventPage& p : e->pages) { for (const EventLine& l : p.lines) for (const auto& [n, v] : l.with) if (const auto* s = v.as<std::string>(); s && s->starts_with("eu.") && (n == "chave" || n == "sem_chave")) own.insert(*s); }
        for (const std::string& n : own) all.push_back({n, n, "só desta peça"});
        for (const auto& [n, about] : t.state.switches) all.push_back({n, n, about});
        break;
    }
    case F::Amount: case F::Variable: for (const auto& [n, about] : t.state.variables) all.push_back({n, n, about}); break;
    case F::Item: for (const std::string& type : t.item_types()) cards(type); break;
    case F::Hero: cards(t.hero_type()); break;
    case F::Battle: cards(t.state.text("batalhas", "grupo")); break;
    case F::Event: for (const auto& [n, e] : t.events) all.push_back({n, n, text_of(e.fields, "nome")}); break;
    case F::SceneFile: files({".cena.toml"}, "cenas"); break;
    case F::MapFile: files({".mapa.toml"}, "mapas"); break;
    case F::OfPiece: case F::Spot: all.push_back({"eu", "esta peça", "a do evento"}), all.push_back({"quem_joga", "quem joga", ""}), pieces(); break;
    case F::ScreenName: for (const std::string& n : desk.files({".tela.toml"}, "telas")) { const std::string s = n.substr(6, n.size() - 16); all.push_back({s, s, ""}); } all.push_back({"opcoes", "opcoes", "a das opções do jogo"}); break;
    case F::Sound: files({".ogg", ".wav", ".mp3", ".flac"}); break;
    case F::Picture: files({".png", ".jpg", ".webp"}); break;
    case F::Words: for (const Language& l : t.languages.all) if (l.code == t.languages.base) for (const auto& [k, s] : l.texts) all.push_back({"@" + k, s, k}); owns(); break;
    }
    return all;
}
std::function<EventPanel::Choice(const std::string&)> EventPanel::maker(const F& f) {
    if (f.points == F::Switch || f.points == F::Variable || f.points == F::Amount) return [this, points = f.points](const std::string& typed) -> Choice {
        const std::string id = slug(typed);
        const auto& s = desk.tales().state;
        const bool is_switch = points == F::Switch;
        if (id.empty() || typed.starts_with("eu.") || (is_switch ? s.switches.contains(id) : s.variables.contains(id)) || (points == F::Amount && !(plain(typed)[0] >= 'a' && plain(typed)[0] <= 'z'))) return {};
        return {id, std::string(is_switch ? "+ Nova chave: " : "+ Nova variável: ") + id, "", [this, id, typed, is_switch] { const Answer a = desk.run({std::string(is_switch ? "chave" : "variavel") + " nome=" + quote(id) + " sobre=" + quote(typed == id ? "" : typed)}); return a.ok ? "" : a.said; }};
    };
    if (f.points == F::Item) return [this](const std::string& typed) -> Choice {
        const std::string id = slug(typed);
        if (id.empty() || !desk.tales().item_type(id).empty()) return {};
        return {id, "+ Novo item: " + typed, "", [this, typed] { std::string made; return new_item(typed, made); }};
    };
    return {};
}

// ---- o pincel ----
void EventPanel::label(const std::string& text, Color ink, Rect r, float size, Face face) {
    if (r.w <= 12) return;
    if (!size) size = letter;
    const std::string* whole = &text;
    std::string start;                                      // de um texto enorme só o começo cabe, e encurtá-lo inteiro, letra por letra, a cada quadro, custava caro
    if (const size_t most = size_t(r.w / (size * .15f)) + 8; text.size() > most) start = text.substr(0, before(text, most)), whole = &start;
    const std::string fits = brush->shorten(*whole, size, r.w - 12, face);
    brush->text(fits, ink, r.x + 6, r.y + (r.h - brush->measure(fits, size, face).y) / 2, size, face);
}
std::vector<std::pair<size_t, size_t>> EventPanel::wrap(const std::string& s, float width, float size) {
    std::vector<std::pair<size_t, size_t>> lines;
    for (size_t from = 0; from <= s.size();) {
        const size_t stop = std::min(s.find('\n', from), s.size());
        size_t last = from, end = from;                     // até onde coube, e a última pausa
        while (end < stop) {
            size_t next = std::min(s.find(' ', end + 1), stop);
            if (brush->measure(s.substr(from, next - from), size).x > width) break;
            last = end = next;
        }
        if (end == stop) { lines.push_back({from, stop}), from = stop + 1; continue; }
        if (last == from) { last = from; while (last < stop && brush->measure(s.substr(from, after(s, last) - from), size).x <= width) last = after(s, last); if (last == from) last = after(s, from); }
        lines.push_back({from, last}), from = last + (last < s.size() && s[last] == ' ');
    }
    return lines;
}
float EventPanel::paragraph(const std::string& s, Color ink, Rect r, float size) {
    if (!size) size = letter;
    float y = r.y;
    for (const auto& [a, b] : wrap(s, r.w - 12, size)) brush->text(s.substr(a, b - a), ink, r.x + 6, y, size), y += size * 1.35f;
    return y - r.y;
}
void EventPanel::spot(const std::string& id, Rect r, const std::string& text, Look look, bool lit, std::function<void()> act, int indent, bool keeps) {
    const Style& s = brush->style;
    const bool can = bool(act);
    Color ink = with(s.text, look == Look::Quiet ? .5f : can || look == Look::Title ? .92f : .6f);
    if (look == Look::Button) brush->box(mix(s.background, s.accent, lit ? .7f : can ? .36f : .12f), r.x, r.y + 2, r.w, r.h - 4, 5, true);
    else if (lit) brush->rect(with(s.accent, .3f), r.x, r.y, r.w, r.h);
    if (look == Look::Tab) { brush->outline(with(s.text, lit ? .45f : .15f), r.x, r.y, r.w, r.h); if (!lit) ink = with(s.text, .7f); }
    if (look == Look::Bad) ink = Wrong;
    const float in = float(indent) * 24;
    for (int i = 0; i < indent; i++) brush->vline(with(s.text, .14f), r.x + 12 + float(i) * 24, r.y, r.h);
    label(text, ink, {r.x + in, r.y, r.w - in, r.h}, 0, look == Look::Title ? Face::Strong : Face::Body);
    shown.push_back({id, r, text, lit, std::move(act), keeps});
}
void EventPanel::clip(size_t quads, size_t spots, Rect r) {
    brush->cut(quads, r.x, r.y, r.w, r.h);
    for (size_t i = spots; i < shown.size();) {
        Rect& b = shown[i].box;
        const float top = std::max(b.y, r.y), bottom = std::min(b.y + b.h, r.y + r.h);
        if (bottom - top < 4) { shown.erase(shown.begin() + long(i)); continue; }
        b.y = top, b.h = bottom - top, i++;
    }
}
void EventPanel::list(const std::string& id, Rect r, size_t count, const std::function<void(size_t, Rect)>& one) {
    if (r.h < line || r.w < 20) return;
    float& off = rolled[id];
    const float all = float(count) * line;
    if (const auto to = to_reveal.find(id); to != to_reveal.end()) {
        const float y = float(to->second) * line;
        if (y < off) off = y; else if (y + line > off + r.h) off = y + line - r.h;
        to_reveal.erase(to);
    }
    off = std::clamp(off, 0.f, std::max(0.f, all - r.h)), tall[id] = all, wheels.push_back({id, r});
    const size_t quads = brush->quads.size(), spots = shown.size();
    const float bar = all > r.h ? 8 : 0;
    for (size_t i = size_t(off / line); i < count && float(i) * line < off + r.h; i++) one(i, {r.x, r.y + float(i) * line - off, r.w - bar, line});
    clip(quads, spots, r);
    if (bar > 0) brush->rect(with(brush->style.text, .25f), r.x + r.w - 5, r.y + r.h * off / all, 4, std::max(12.f, r.h * r.h / all));
}

// ---- o formulário ----
void EventPanel::form(const std::string& id, Rect r, const std::function<void()>& inside) {
    float& off = rolled[id];
    off = std::clamp(off, 0.f, std::max(0.f, tall[id] - r.h)), wheels.push_back({id, r});
    const size_t quads = brush->quads.size(), spots = shown.size();
    const float bar = tall[id] > r.h ? 8 : 0;
    column = {r.x + 8, r.y + 6 - off, r.w - 16 - bar, r.h};
    const float top = column.y;
    inside();
    tall[id] = column.y - top + 12;
    clip(quads, spots, r);
    if (bar > 0) brush->rect(with(brush->style.text, .25f), r.x + r.w - 5, r.y + r.h * off / tall[id], 4, std::max(12.f, r.h * r.h / tall[id]));
}
void EventPanel::words(const std::string& s, bool quiet) { column.y += paragraph(s, quiet ? with(brush->style.text, .6f) : Wrong, column, 16) + 6; }
void EventPanel::heading(const std::string& s) { label(s, brush->style.text, {column.x, column.y, column.w, line}, 20, Face::Strong), column.y += line + 2; }
void EventPanel::button(const std::string& id, const std::string& text, std::function<void()> act, bool keeps) { spot(id, {column.x, column.y, column.w, line + 2}, text, Look::Button, false, std::move(act), 0, keeps), column.y += line + 6; }
void EventPanel::field(const std::string& id, const std::string& title, const std::string& about, const std::string& text, Give give, std::vector<Choice> list, bool many, std::function<Choice(const std::string&)> create) {
    order.push_back(id);
    if (wanted == id) wanted.clear(), open_field(id, text, give, list, many, create);
    const Style& s = brush->style;
    label(title, with(s.text, .7f), {column.x, column.y, column.w, 22}, 16), column.y += 22;
    const bool mine = open && open->id == id && (open->live || open->at == here());
    if (mine) drawn = true, meet(text, give);
    const std::string& now_text = mine ? open->text : text;
    std::string seen = now_text;                            // o nome, e não só o número fixo
    if (!mine) for (const Choice& c : list) if (c.value == text && c.title != text && !c.title.empty()) seen = c.title + "  (" + text + ")";
    const auto lines = wrap(seen, column.w - 16, letter);
    const float high = std::max(line, float(lines.size()) * letter * 1.35f + 8);
    const Rect box{column.x, column.y, column.w, high};
    brush->rect(mine ? mix(s.background, s.accent, .3f) : mix(s.background, s.text, .07f), box.x, box.y, box.w, box.h), brush->outline(mine ? s.accent : with(s.text, .2f), box.x, box.y, box.w, box.h);
    for (size_t i = 0; i < lines.size(); i++) {
        const float y = box.y + 4 + float(i) * letter * 1.35f;
        if (mine && open->marked) brush->rect(with(s.accent, .55f), box.x + 8, y, brush->measure(seen.substr(lines[i].first, lines[i].second - lines[i].first), letter).x, letter * 1.35f);
        brush->text(seen.substr(lines[i].first, lines[i].second - lines[i].first), s.text, box.x + 8, y, letter);
        if (mine && open->caret >= lines[i].first && open->caret <= lines[i].second && (i + 1 == lines.size() || open->caret < lines[i + 1].first)) brush->rect(s.accent, box.x + 8 + brush->measure(seen.substr(lines[i].first, open->caret - lines[i].first), letter).x, y + 2, 2, letter * 1.2f);
    }
    if (mine) open->box = box, open->lines = lines;
    shown.push_back({id, box, now_text, mine, mine ? std::function<void()>([] {}) : std::function<void()>([this, id] { wanted = id; }), false});
    column.y += high + 2;
    if (mine) popup();
    if (!about.empty()) column.y += paragraph(plain_about(about), with(s.text, .5f), column, 15);
    column.y += 6;
}
// O campo aberto, outra vez diante do que ele muda. O valor de baixo pode ter mudado: sem nada escrito, mostra o novo; com algo escrito, guarda-o, e a
// primeira gravação avisa antes de passar por cima do que outro programa pôs ali.
void EventPanel::meet(const std::string& text, const Give& give) {
    Open& o = *open;
    o.give = give;
    if (o.live) return;
    const EventLine* l = about_event || menu || tab != Tab::Events ? nullptr : picked();
    if (from_outside && text != o.all) o.changed = true, o.theirs = text.empty() ? "nada" : text;
    else if (from_outside && l && o.seen && !(*l == *o.seen)) o.changed = true, o.theirs = say_line(*l, desk.tales());  // este campo não mudou, mas o comando dele, sim
    if (l) o.seen = *l; else o.seen.reset();
    if (text == o.all) return;
    if (o.text == o.all) o.text = text, o.caret = text.size();
    o.all = text;
}
// Um campo de procurar: vale enquanto se escreve, e não muda nada.
std::string EventPanel::search(const std::string& what, const std::string& title) {
    const std::string id = "procura-" + what;
    field(id, title, "", searches[what], [](const std::string&) { return std::string(); });
    if (open && open->id == id) open->live = true, searches[what] = open->text;
    return plain(searches[what]);
}
void EventPanel::field(const std::string& id, const F& f, const Value* v, Give give) {
    if (f.kind == Rule::Yes) {                              // sim ou não: um toque troca
        const bool on = v && *v == Value(true);
        order.push_back(id);
        spot(id, {column.x, column.y, column.w, line}, std::string(on ? "[x] " : "[  ] ") + event_label(f.name), Look::Row, false, [give, on] { give(on ? "" : "sim"); }), column.y += line + 4;
        return;
    }
    field(id, event_label(f.name) + (f.needed ? "" : "  (se quiser)"), f.about, v ? show_value(*v) : "", std::move(give), choices(f), takes_many(f), maker(f));
}
// As escolhas do campo aberto, logo embaixo dele.
void EventPanel::popup() {
    const auto all = matching();
    std::vector<Choice> fresh;
    const std::vector<std::string> has = open->many ? split(open->text) : std::vector<std::string>{};
    const std::string typed = open->many ? has.back() : open->text;
    if (open->create && !open->fresh && !typed.empty()) if (Choice c = open->create(typed); c.make) fresh.push_back(std::move(c));
    if (all.empty() && fresh.empty()) return;
    const size_t count = all.size() + fresh.size();
    const Rect r{column.x, column.y, column.w, line * float(std::min<size_t>(count, 8))};
    brush->rect(mix(brush->style.background, brush->style.text, .12f), r.x, r.y, r.w, r.h);
    open->pick = std::clamp(open->pick, -1, int(count) - 1);
    if (open->pick >= 0) to_reveal["escolhas"] = size_t(open->pick);
    list("escolhas", r, count, [&](size_t i, Rect box) {
        const Choice& c = i < all.size() ? *all[i] : fresh[i - all.size()];
        const bool on = open->many ? std::find(has.begin(), has.end(), c.value) != has.end() : c.value == open->text;
        const std::string title = (open->many ? on ? "[x] " : "[  ] " : "") + (c.title.empty() ? c.value : c.title) + (c.make || c.about.empty() ? "" : "  – " + c.about);
        spot(c.make ? "cria" : "escolha-" + c.value, box, title, Look::Row, int(i) == open->pick || (on && !open->many), [this, c] { pick(c); }, 0, true);
    });
    brush->outline(with(brush->style.accent, .6f), r.x, r.y, r.w, r.h), column.y += r.h + 4;
}
std::vector<const EventPanel::Choice*> EventPanel::matching() const {
    std::vector<const Choice*> all;
    std::string typed = open->fresh ? "" : open->text;
    typed = plain(open->many ? split(typed).back() : trimmed(typed));
    const bool words_field = !open->choices.empty() && open->choices[0].value.starts_with('@');  // num texto, as chaves só aparecem depois de @
    if (words_field && !open->text.starts_with('@') && !open->text.starts_with("eu.")) return all;
    if (words_field && typed.starts_with('@')) typed.erase(0, 1);
    for (const Choice& c : open->choices) if (found(c.value + " " + c.title + " " + c.about, typed)) all.push_back(&c);
    return all;
}
void EventPanel::open_field(const std::string& id, const std::string& text, Give give, std::vector<Choice> list, bool many, std::function<Choice(const std::string&)> create) {
    if (open && open->id == id && open->at == here()) return;
    if (open && !open->live && open->text != open->all) return;  // só se chega aqui desenhando, e desenhar não grava: o que se escreve continua aberto
    Open o;
    o.id = id, o.text = o.all = text, o.caret = text.size(), o.many = many, o.give = std::move(give), o.choices = std::move(list), o.create = std::move(create), o.at = here();
    open = std::move(o), rolled["escolhas"] = 0;
}
// O lugar do campo aberto é o que se vê, e ainda existe.
bool EventPanel::still_there() const {
    const Place& at = open->at;
    if (!(at == here())) return false;
    if (at.tab == Tab::Pieces) return editor.scene().pieces.contains(at.of);
    if (at.tab == Tab::Names) return at.of == "chave" ? desk.as_is().state.switches.contains(at.in) : desk.as_is().state.variables.contains(at.in);
    return file() && (at.row == Place::Event || (sheet() && (at.row < 0 || picked())));
}
bool EventPanel::commit() {                                 // recusado, o campo fica aberto, com o motivo embaixo
    if (!open) return true;
    if (open->live || open->text == open->all) return open.reset(), true;
    const std::string said_before = message;
    look_outside();                                         // o que outro programa acabou de gravar pode ter levado o lugar do campo
    const std::string news = message == said_before ? "" : message;
    if (!open) return true;
    if (open->text == open->all) return open.reset(), true;
    if (!still_there()) return set_aside(), true;
    if (std::exchange(open->changed, false)) {
        refused = true, message = "Outro programa mudou isto: Enter põe o seu, Esc deixa o dele. Agora: " + open->theirs;
        open->why = message;
        return false;
    }
    const Open was = *open;
    open.reset(), refused = false;
    const std::string why = was.give(was.text);
    if (why.empty()) { used_up(was); if (message.empty()) message = news; return true; }
    open = was, open->why = why, refused = true, message = why;
    return false;
}
// O lugar do campo aberto sumiu: o que se escrevia fica guardado no rodapé, até a pessoa o pôr noutro campo ou o esquecer.
void EventPanel::set_aside() {
    if (open && !open->live && open->text != open->all) used_up(*open), set_aside(open->text);
    open.reset();
}
void EventPanel::set_aside(const std::string& text) {
    lost.push_back(text), lost_at = lost.size() - 1;
    refused = true, message = Aside;
}
// Os textos guardados que se puseram neste campo, e que ele ainda tem, saem da lista: agora estão com ele.
void EventPanel::used_up(const Open& o) {
    for (const std::string& text : o.kept) if (o.text.find(text) != o.text.npos) if (const auto i = std::find(lost.begin(), lost.end(), text); i != lost.end()) lost.erase(i);
    lost_at = lost.empty() ? 0 : std::min(lost_at, lost.size() - 1);
}
// Põe no campo aberto o texto guardado que se vê no rodapé; de novo, o seguinte no lugar dele. O que já se escreveu no campo fica, separado por um espaço.
void EventPanel::put_back() {
    if (lost.empty()) return;
    if (!open) { refused = false, message = "Abra um campo, e clique de novo para pôr o texto nele"; return; }
    Open& o = *open;
    if (!o.kept.empty() && o.text == o.base + o.kept.back()) lost_at = (lost_at + 1) % lost.size(), o.kept.pop_back();
    else o.base = o.text == o.all || o.text.empty() ? "" : o.text + (o.text.ends_with(' ') ? "" : " ");
    const std::string& text = lost[lost_at];
    if (o.base.size() + text.size() > LongestTyped) { refused = true, message = "o campo está cheio: cabem " + std::to_string(LongestTyped) + " bytes"; return; }
    o.text = o.base + text, o.caret = o.text.size(), o.kept.push_back(text), o.fresh = o.marked = false, o.pick = -1;
}
// Depois de uma mudança que não veio daqui, do disco ou do desfazer: o comando escolhido, o que está pela metade e o campo aberto vão para onde a linha deles foi.
void EventPanel::follow(bool outside) {
    if (draft) {
        const EventPage* p = page_of(draft->event, draft->page);
        const bool mine = open && open->at == here();
        const auto to = p ? moved(last.drafted, p->lines, draft->at) : std::nullopt;
        if (p && (to || draft->fresh)) { draft->at = to.value_or(std::min(draft->at, int(p->lines.size()))); if (mine) open->at = here(); }
        else { if (mine) set_aside(); set_aside(written(draft->lines)), draft.reset(), on_draft = false; }
    }
    if (now == last.event && leaf == last.page && row >= 0) {
        const EventPage* p = sheet();
        const bool mine = open && !drafting() && !open->live && open->at == here() && open->at.row == row;
        const auto to = p ? moved(last.lines, p->lines, row) : std::nullopt;
        const bool same = p && p->lines.size() == last.lines.size() && row < int(p->lines.size()) && p->lines[size_t(row)].name == last.lines[size_t(row)].name;
        row = to ? *to : p ? std::min(row, int(p->lines.size()) - 1) : -1;
        if (mine) { if (to || same) open->at = here(); else set_aside(); }
    }
    again(outside);
}
// Monta o painel de novo, sem esperar o quadro: o que se vê, e o que cada toque faz, já é do que há agora.
void EventPanel::again(bool outside) {
    if (!brush || area.w <= 0) return;
    const size_t quads = brush->quads.size();
    from_outside = outside;
    paint(*brush, area), from_outside = false;
    brush->quads.erase(brush->quads.begin() + long(quads), brush->quads.end());
}
void EventPanel::remember() {
    const size_t version = desk.changes();
    if (last.version == version && last.event == now && last.page == leaf && last.draft_at == (draft ? draft->event + "|" + draft->page : "")) return;
    const auto lines = [&](const std::string& event, const std::string& page) { const EventPage* p = page_of(event, page); return p ? p->lines : EventLines{}; };
    last = {version, now, leaf, draft ? draft->event + "|" + draft->page : "", lines(now, leaf), draft ? lines(draft->event, draft->page) : EventLines{}};
}
std::string EventPanel::keep(bool closing) {
    desk.closing = closing, look_outside();
    std::string left = commit() ? "" : message;             // recusado, o que já esperava vai do mesmo jeito
    desk.closing = false;
    if (const Answer a = desk.save(); !a.ok) left += (left.empty() ? "" : ". ") + a.said;
    if (!left.empty()) refused = true, message = left;
    return left;
}
std::string EventPanel::leftover() {
    std::string o;
    if (open && !open->live && open->text != open->all) o += "==== o campo aberto, " + open->id + (open->all.empty() ? "" : ", que era " + open->all) + (open->why.empty() ? "" : ". " + open->why) + "\n" + open->text + "\n";
    for (const std::string& text : lost) o += "==== guardado\n" + text + "\n";
    if (draft) o += "==== um comando pela metade em " + Tales::file_of(draft->event) + ", página " + draft->page + "\n" + written(draft->lines) + "\n";
    if (const auto& late = desk.behind(); !late.empty()) {
        o += "==== " + desk.scene + " não foi gravada depois de uma troca de nome, e no disco o nome é outro\n";
        for (const std::string& l : late) o += l + "\n";
    }
    return o + desk.leftover();
}
void EventPanel::pick(const Choice& c) {
    if (!open) return;
    if (c.make) if (const std::string why = c.make(); !why.empty()) { refused = true, message = why; return; }
    if (!open->many) { open->text = c.value; if (open->text == open->all) open->all += "\n"; commit(); return; }
    std::vector<std::string> has = split(open->text);
    std::erase(has, "");
    if (!open->fresh && !has.empty() && !open->text.ends_with(", ") && std::none_of(open->choices.begin(), open->choices.end(), [&](const Choice& o) { return o.value == has.back(); })) has.pop_back();  // o que se escrevia era só a procura
    if (const auto i = std::find(has.begin(), has.end(), c.value); i != has.end()) has.erase(i); else has.push_back(c.value);
    if (c.make) open->choices.push_back({c.value, c.value, ""});
    open->text.clear();
    for (const std::string& h : has) open->text += (open->text.empty() ? "" : ", ") + h;
    open->caret = open->text.size(), open->fresh = true;
}

// ---- o quadro ----
void EventPanel::paint(Brush& b, Rect body) {
    brush = &b, area = body, shown.clear(), wheels.clear(), last_order = std::exchange(order, {}), drawn = false;
    desk.tales();
    const Style& s = b.style;
    const size_t quads = b.quads.size();
    const std::string count = flaws.empty() ? "" : " (" + std::to_string(flaws.size()) + ")";
    float x = body.x + 6;
    const auto turn = [&](Tab t, const char* id, const std::string& title) {
        const float w = b.measure(title, letter).x + 24;
        spot(id, {x, body.y + 4, w, line}, title, Look::Tab, tab == t, [this, t] { tab = t, menu = false; }), x += w + 4;
    };
    turn(Tab::Events, "ir-eventos", "Eventos"), turn(Tab::Pieces, "ir-pecas", "Peças"), turn(Tab::Names, "ir-nomes", "Chaves e variáveis"), turn(Tab::Flaws, "ir-defeitos", "Defeitos" + count), turn(Tab::Tests, "ir-testes", "Testes");
    const Rect in{body.x, body.y + line + 10, body.w, body.h - line - 10 - line}, foot{body.x, body.y + body.h - line, body.w, line};
    b.hline(with(s.text, .25f), in.x, in.y - 2, in.w);
    if (in.h > 3 * line && in.w > 400) {
        if (!desk.begun() && desk.tales().events.empty()) form("comeco", {in.x, in.y, std::min(in.w, 760.f), in.h}, [&] {
            heading("Este projeto ainda não tem eventos");
            words("Um evento é o que acontece quando quem joga age, encosta ou chega: um baú que se abre, uma conversa, uma porta trancada. Começar cria eventos/estado.toml, onde ficam as chaves e as variáveis, e, se não há nenhum item, o tipo de ficha deles.");
            button("comecar", "Começar", [this] { const Answer a = desk.begin(); say(a); if (a.ok) message = "Pronto. Crie o primeiro evento, ou uma peça com um"; });
        });
        else switch (tab) { case Tab::Events: paint_events(in); break; case Tab::Pieces: paint_pieces(in); break; case Tab::Names: paint_names(in); break; case Tab::Flaws: paint_flaws(in); break; case Tab::Tests: paint_tests(in); break; }
        if (open && !drawn) set_aside();                    // o campo aberto não está mais na tela: o que ele mudava sumiu
        wanted.clear();
    }
    b.rect(mix(s.background, s.text, .05f), foot.x, foot.y, foot.w, foot.h);
    const float aside = lost.empty() ? 0 : std::min(foot.w * .4f, 420.f), scene_part = desk.behind().empty() ? 0 : std::min(foot.w * .35f, 400.f);
    label(message, refused ? Wrong : with(s.text, .8f), {foot.x, foot.y, foot.w - aside - scene_part, foot.h});
    if (scene_part > 0) spot("grava-cena", {foot.x + foot.w - aside - scene_part, foot.y, scene_part - 4, foot.h}, "Falta gravar a cena: no disco, o nome é outro", Look::Bad, false, [this] { if (save_scene) save_scene(); });
    if (aside > 0) {
        const std::string which = lost.size() > 1 ? " " + std::to_string(lost_at + 1) + " de " + std::to_string(lost.size()) : "";
        const Rect box{foot.x + foot.w - aside, foot.y, aside - 100, foot.h};
        spot("guardado", box, "Guardado" + which + ": " + lost[lost_at], Look::Button, false, [this] { put_back(); }, 0, true);
        spot("esquece", {foot.x + foot.w - 96, foot.y, 92, foot.h}, "Esquecer", Look::Button, false, [this] {
            if (!lost.empty()) lost.erase(lost.begin() + long(lost_at));
            lost_at = lost_at < lost.size() ? lost_at : 0, message.clear(), refused = false;
        }, 0, true);
    }
    remember();
    b.cut(quads, body.x, body.y, body.w, body.h);
}
void EventPanel::paint_events(Rect r) {
    const Tales& t = desk.tales();
    const float left = std::clamp(r.w * .2f, 190.f, 290.f), right = std::clamp(r.w * .32f, 300.f, 460.f);
    // a lista dos eventos
    const Rect side{r.x, r.y, left, r.h};
    column = {side.x + 6, side.y + 4, side.w - 12, 0};
    const std::string what = search("evento", "Procurar evento");
    std::vector<const std::string*> all;
    for (const auto& [n, e] : t.events) if (found(n + " " + text_of(e.fields, "nome"), what)) all.push_back(&n);
    button("novo-evento", "+ Novo evento", [this] { new_event("Evento novo", ""), about_event = true, wanted = "evento-titulo"; });
    const std::string bound = editor.scene().pieces.contains(chosen) ? editor.scene().pieces.at(chosen).text("evento.nome") : "";
    list("eventos", {side.x, column.y, side.w, side.y + side.h - column.y}, all.size(), [&](size_t i, Rect box) {
        const std::string n = *all[i], title = text_of(t.events.find(n)->second.fields, "nome");
        spot("evento-" + n, box, (title.empty() ? n : title) + (n == bound ? "  ·  da peça" : ""), Look::Row, n == now, [this, n] { show(n); });
    });
    brush->vline(with(brush->style.text, .2f), r.x + left, r.y, r.h);
    const Rect rest{r.x + left + 1, r.y, r.w - left - 1, r.h};
    if (!file()) return form("vazio", rest, [&] { words(t.events.empty() ? "Crie o primeiro evento, aqui ao lado." : "Escolha um evento na lista."); });
    if (!sheet()) leaf = file()->pages.empty() ? "" : file()->pages[0].name, row = -1;
    const float speech = talks() ? std::min(rest.h * .36f, 250.f) : 0;
    const Rect mid{rest.x, rest.y, rest.w - right, rest.h - speech}, form_at{mid.x + mid.w, rest.y, right, rest.h - speech};
    paint_commands(mid);
    brush->vline(with(brush->style.text, .2f), form_at.x, form_at.y, form_at.h);
    form("formulario", form_at, [&] { if (menu) paint_menu(); else if (about_event) paint_event(); else if (picked()) paint_line(); else paint_page(); });
    if (speech > 0) paint_talk({rest.x, rest.y + rest.h - speech, rest.w, speech});
}
void EventPanel::paint_commands(Rect r) {
    const Tales& t = desk.tales();
    const EventFile& f = *file();
    const std::string title = text_of(f.fields, "nome");
    spot("do-evento", {r.x + 4, r.y + 4, r.w - 8, line}, (title.empty() ? now : title) + "   ·   " + now, Look::Title, about_event, [this] { about_event = true, menu = on_draft = false, rolled["formulario"] = 0; });
    const EventPage* p = sheet();
    const float y = r.y + line + 6, tools = r.y + r.h - line - 4;
    paint_tabs({r.x + 4, y, r.w - 8, line});
    if (!p) return;
    paint_tools({r.x + 4, tools, r.w - 8, line});
    // a página, e os comandos dela
    const std::vector<int> deep = event_depths(p->lines);
    const bool ghost = draft && draft->event == now && draft->page == leaf;
    const size_t lines = p->lines.size(), extra = ghost && draft->fresh, at_ghost = ghost ? size_t(draft->at) : size_t(-1);
    list("comandos", {r.x + 4, y + line + 4, r.w - 8, tools - y - line - 8}, lines + extra + 2, [&](size_t i, Rect box) {
        if (i == 0) return spot("linha-0", box, say_page(*p, t), wrong(p->line) ? Look::Bad : Look::Quiet, row < 0 && !drafting() && !about_event && !menu, [this] { select(-1); });
        size_t k = i - 1;
        if (ghost && k == at_ghost) {
            const int in = draft->fresh ? (k < lines ? deep[k] : 0) : deep[k];
            return spot("metade", box, say_line(draft->lines[0], t) + "  …  falta completar", Look::Bad, drafting(), [this] { on_draft = true, menu = about_event = false; }, in);
        }
        if (extra && k > at_ghost) k--;
        if (k >= lines) return spot("linha-fim", box, "+ Pôr um comando no fim", Look::Quiet, false, [this, lines] { select(int(lines) - 1), menu = true, wanted = "procura-comando"; });
        const EventLine& l = p->lines[k];
        const bool bad = wrong(l.line) != nullptr;
        const Look look = bad ? Look::Bad : l.name == "fim" || l.name.empty() ? Look::Quiet : Look::Row;
        const bool lit = int(k) == row && !drafting() && !about_event;
        spot("linha-" + std::to_string(k + 1), box, say_line(l, t) + (bad ? "   !" : ""), look, lit, [this, k] { select(int(k)); }, deep[k]);
        shown.back().line = int(k);
    });
}
void EventPanel::paint_tabs(Rect r) {                       // as páginas em abas
    const EventFile& f = *file();
    float x = r.x;
    const float y = r.y, end = r.x + r.w - 2 * 30 - 96;
    const size_t many = f.pages.size();
    size_t mine = 0;
    for (size_t i = 0; i < many; i++) if (f.pages[i].name == leaf) mine = i;
    if (first_tab == size_t(-1) || first_tab >= many) first_tab = mine > 3 ? mine - 3 : 0;
    size_t last = first_tab;
    for (; last < many; last++) {
        const std::string n = f.pages[last].name;
        const float w = std::min(brush->measure(n, letter).x + 22, 170.f);
        if (x + w > end && last > first_tab) break;
        spot("pagina-" + n, {x, y, w, line}, n, Look::Tab, n == leaf && !about_event, [this, n] { show(now, n); }), x += w + 3;
    }
    if (first_tab > 0) spot("paginas-antes", {end, y, 28, line}, "‹", Look::Button, false, [this] { first_tab = first_tab > 3 ? first_tab - 3 : 0; }, 0, true);
    if (last < many) spot("paginas-depois", {end + 30, y, 28, line}, "›", Look::Button, false, [this, last] { first_tab = last; }, 0, true);
    spot("nova-pagina", {end + 62, y, 96, line}, "+ Página", Look::Button, false, [this] { new_page(); });
}
void EventPanel::paint_tools(Rect r) {                      // os botões do comando escolhido
    float x = r.x;
    const bool can = marked() && !drafting() && picked()->name != "fim";
    const auto tool = [&](const char* id, const char* name, bool on, std::function<void()> act) { const float w = brush->measure(name, letter).x + 13; spot(id, {x, r.y, w, line}, name, Look::Button, false, on ? act : nullptr), x += w + 3; };
    tool("por", "+ Comando", true, [this] { menu = true, about_event = false, rolled["formulario"] = 0, wanted = "procura-comando"; });
    tool("sobe", "Subir", can, [this] { move(true); }), tool("desce", "Descer", can, [this] { move(false); }), tool("duplica", "Duplicar", can, [this] { twice(); });
    tool("copia", "Copiar", can, [this] { copy(); }), tool("cola", "Colar", !board.empty(), [this] { paste_lines(); }), tool("tira", "Tirar", can || drafting(), [this] { erase(); });
}
void EventPanel::paint_menu() {
    heading("Pôr um comando");
    const std::string what = search("comando", "Procurar: Enter põe o primeiro");
    std::string group;
    first_found = nullptr;
    std::vector<const EventCommand*> fits;
    for (const EventCommand& c : event_commands()) {
        if (c.test || is_open_part(c) || c.order == EventCommand::Fim) continue;
        if (found(event_title(c) + " " + c.name + " " + event_group(c.group), what)) fits.push_back(&c);
    }
    const auto rank = [&](const EventCommand* c) {          // primeiro o que tem este nome; depois, o que começa pelo que se escreveu
        return what.empty() || c->name == what ? 0 : plain(event_title(*c)).starts_with(what) || c->name.starts_with(what) ? 1 : 2;
    };
    std::stable_sort(fits.begin(), fits.end(), [&](const EventCommand* a, const EventCommand* b) { return rank(a) < rank(b); });
    for (const EventCommand* one : fits) {
        const EventCommand& c = *one;
        if (!first_found) first_found = one;
        if (c.group != group) group = c.group, label(event_group(group), with(brush->style.text, .55f), {column.x, column.y, column.w, 26}, 16), column.y += 26;
        spot("por-" + c.name, {column.x, column.y, column.w, line}, event_title(c), Look::Row, false, [this, &c] { open.reset(), searches["comando"].clear(), start(c); }), column.y += line;
    }
}
void EventPanel::paint_line() {
    own_here = true;
    const EventLine l = *picked();
    const EventCommand* c = event_command(l.name);
    const bool half = drafting();
    if (!c) {
        heading("Nota");
        return field("campo-nota", "O que está escrito", "Uma nota não faz nada no jogo.", l.comment, [this](const std::string& s) { if (!picked()) return std::string(Nothing); EventLine n = *picked(); n.comment = s; return put_line(n), std::string(); });
    }
    heading(event_title(*c));
    words(plain_about(c->about));
    if (half) words(draft->why.substr(0, 300), false); else if (const std::string* bad = wrong(l.line)) words(*bad, false);
    if (half) button("desiste", "Desistir deste comando", [this] { open.reset(), erase(); }, true);
    const auto give = [this](const F& f) -> Give { return [this, f](const std::string& s) -> std::string {  // muda só este campo, no comando como ele está agora
        if (!picked()) return Nothing;
        EventLine n = *picked();
        if (s.empty() && !(f.main && f.needed && f.kind == Rule::Text && f.least == 0)) n.with.erase(f.name);
        else {
            const Value v = read_value(f, s);
            if (own_value(f, v).empty()) if (const std::string bad = event_misfit(f, v); !bad.empty()) return event_label(f.name) + ": " + bad;
            n.with.insert_or_assign(f.name, v);
        }
        return put_line(n), std::string();
    }; };
    const auto fields = [&](const std::vector<F>& all) {
        for (const F& f : all) {
            const auto v = l.with.find(f.name);
            if (f.points == F::Words) paint_words("campo-" + f.name, f, text_of(l.with, f.name), give(f));
            else field("campo-" + f.name, f, v == l.with.end() ? nullptr : &v->second, give(f));
        }
    };
    fields(c->rules);
    if (c->conditions) fields(event_conditions());
    if (!half) for (const std::string& part : c->parts) {
        const EventPage* p = sheet();
        bool has = false;
        const size_t end = event_end(p->lines, size_t(row));
        const auto deep = event_depths(p->lines);
        for (size_t i = size_t(row) + 1; i < end; i++) has |= p->lines[i].name == part && deep[i] == deep[size_t(row)];
        if (part == "opcao" || !has) button("parte-" + part, part == "opcao" ? "+ Mais uma resposta" : "+ " + event_title(*event_command(part)), [this, part] { put_part(part); });
    }
    if (c->order != EventCommand::Fim) field("campo-nota", "Nota", "Só para quem monta o jogo.", l.comment, [this](const std::string& s) { if (!picked()) return std::string(Nothing); EventLine n = *picked(); n.comment = s.empty() || s.starts_with(' ') ? s : " " + s; return put_line(n), std::string(); });
}
// Um texto: escrito ali mesmo, ou guardado por uma chave nos idiomas do projeto.
void EventPanel::paint_words(const std::string& id, const F& f, const std::string& text, Give give) {
    const Tales& t = desk.tales();
    const bool keyed = text.starts_with('@') && !text.starts_with("@@");
    const std::string key = keyed ? text.substr(1, text.find('|') - 1) : "", help = f.about + ". Com @ no começo, escolhe-se um texto que já há";
    if (!keyed) {
        field(id, event_label(f.name) + (f.needed ? "" : "  (se quiser)"), help, text, give, choices(f));
        if (text.empty() || drafting() || (open && open->id == id)) return;
        const std::string what = f.name;
        button(id + "-chave", "Guardar nos idiomas, por chave", [this, text, give, what] {
            const std::string family = slug(now.substr(now.rfind('/') + 1), '_');
            const std::string k = desk.free_name("texto", (family.empty() ? "fala" : family) + "." + slug(what, '_'));
            const EventLine* l = picked();                  // a chave e quem a usa num passo só
            std::vector<std::string> lines{head(), "texto chave=" + quote(k) + " valor=" + quote(text)};
            if (l && !about_event) { EventLine fresh = *l; fresh.with.insert_or_assign(what, Value("@" + k)); lines.push_back("trocar pagina=" + quote(leaf) + " linha=" + std::to_string(row + 1) + " texto=" + quote(fresh.write())); }
            else lines.push_back("mudar campo=" + quote(what) + " valor=" + quote("@" + k));
            say(desk.run(lines));
        });
        return;
    }
    label(event_label(f.name) + ": chave " + key, with(brush->style.text, .9f), {column.x, column.y, column.w, 24}, 16, Face::Strong), column.y += 24;
    for (const Language& l : t.languages.all) {
        const auto i = l.texts.find(key);
        const std::string code = l.code;
        field(id + "-" + code, l.name + (i == l.texts.end() ? ": falta" : ""), "", i == l.texts.end() ? "" : i->second, [this, key, code](const std::string& s) { return s.empty() ? std::string("o texto não pode ficar vazio") : say(desk.run("texto chave=" + quote(key) + " valor=" + quote(s) + " idioma=" + quote(code))); });
    }
    field(id, "Chave", "Apague para escrever o texto direto aqui.", text, give, choices(f));
}
static F head_field(const char* f) { return *std::find_if(event_page_head().begin(), event_page_head().end(), [&](const F& o) { return o.name == f; }); }
void EventPanel::paint_look(const EventPage& p, const std::function<Give(const std::string&, const F&)>& give) {
    heading("A peça, enquanto a página vale");
    const F pass = head_field("passa");
    const auto value = [&](const std::string& f) -> const Value* { const auto i = p.fields.find(f); return i == p.fields.end() ? nullptr : &i->second; };
    field("pagina-passa", pass, value("passa"), give("passa", pass));
    F any, picture;
    any.kind = Rule::Any, any.needed = false, picture.kind = Rule::Text, picture.points = F::Picture;
    std::set<std::string> fields{"imagem.arquivo", "imagem.visivel", "imagem.pedaco"};
    for (const auto& [f, v] : p.fields) if (f.find('.') != f.npos) fields.insert(f);
    for (const std::string& f : fields) {
        const Value* v = value(f);
        const bool file_name = f.ends_with(".arquivo");
        any.name = f == "imagem.pedaco" ? "cor" : f;        // números, e quantos forem
        field("pagina-" + f, f == "imagem.arquivo" ? "Figura" : f == "imagem.visivel" ? "Aparece: sim ou não" : f == "imagem.pedaco" ? "Pedaço da figura: x, y, largura, altura" : f, "", v ? show_value(*v) : "", give(f, file_name ? picture : any), file_name ? choices(picture) : std::vector<Choice>{});
    }
}
void EventPanel::paint_page() {
    own_here = false;
    const EventPage& p = *sheet();
    heading("Página " + p.name);
    words("De várias páginas que servem, vale a última. Sem condição, ela vale sempre.");
    const std::string id = p.name;
    if (const std::string* bad = wrong(p.line)) words(*bad, false);
    const auto give = [this, id](const std::string& f, const F& rule) -> Give { return [this, id, f, rule](const std::string& s) -> std::string {
        if (s.empty()) return say(desk.set_page(now, id, f, std::nullopt));
        const Value v = read_value(rule, s);
        if (const std::string bad = f.find('.') == f.npos ? event_misfit(rule, v) : ""; !bad.empty()) return event_label(f) + ": " + bad;
        return say(desk.set_page(now, id, f, v));
    }; };
    const auto value = [&](const std::string& f) -> const Value* { const auto i = p.fields.find(f); return i == p.fields.end() ? nullptr : &i->second; };
    const F trigger = head_field("gatilho");
    field("pagina-gatilho", event_label("gatilho"), "", p.trigger(), give("gatilho", trigger), choices(trigger));
    for (const F& f : event_conditions()) field("pagina-" + f.name, f, value(f.name), give(f.name, f));
    paint_look(p, give);
    heading("A própria página");
    field("pagina-nome", "Nome", "", p.name, [this, id](const std::string& s) { const std::string to = slug(s), why = to.empty() ? "a página precisa de um nome" : say(desk.run({head(), "pagina nome=" + quote(id) + " novo=" + quote(to)})); if (why.empty()) leaf = to; return why; });
    size_t at = 0;
    for (size_t i = 0; i < file()->pages.size(); i++) if (file()->pages[i].name == id) at = i;
    const auto place = [this, id](size_t to) { return [this, id, to] { if (run({"pagina nome=" + quote(id) + " posicao=" + std::to_string(to + 1)})) first_tab = size_t(-1); }; };
    if (at > 0) button("pagina-antes", "Pôr antes da página da esquerda", place(at - 1));
    if (at + 1 < file()->pages.size()) button("pagina-depois", "Pôr depois da página da direita", place(at + 1));
    if (file()->pages.size() > 1) button("tira-pagina", "Tirar a página", [this, id] { if (run({"tirar_pagina nome=" + quote(id)})) show(now); });
}
void EventPanel::paint_event() {
    own_here = true;
    const EventFile& f = *file();
    heading("O evento inteiro");
    const auto give = [this](const std::string& name) -> Give { return [this, name](const std::string& s) { return s.empty() && file() && !file()->fields.contains(name) ? std::string() : say(desk.run({head(), "mudar campo=" + quote(name) + (s.empty() ? "" : " valor=" + quote(s))})); }; };
    const bool untouched = text_of(f.fields, "nome") == "Evento novo" && now.starts_with("evento-novo");
    field("evento-titulo", "Nome, como aparece na lista", "", text_of(f.fields, "nome"), [this, give, untouched](const std::string& s) {
        const std::string why = give("nome")(s), to = slug(s);
        if (!why.empty() || !untouched || to.empty() || desk.tales().events.contains(to)) return why;
        const std::string bad = rename("evento", now, to);  // recém-criado: o arquivo ganha o nome que se deu
        return desk.closing ? bad : "";                     // no uso, o título vale assim mesmo, e o rodapé diz por que o arquivo ficou com o nome que tinha
    });
    for (const F& h : event_head()) {
        if (h.name == "nome") continue;
        if (const auto at = f.places.find(h.name); at != f.places.end()) if (const std::string* bad = wrong(at->second)) words(*bad, false);
        if (h.points == F::Words) paint_words("evento-" + h.name, h, text_of(f.fields, h.name), give(h.name)); else field("evento-" + h.name, h, f.fields.contains(h.name) ? &f.fields.at(h.name) : nullptr, give(h.name));
    }
    const auto pieces = desk.uses("evento", now);
    heading(pieces.empty() ? "Ninguém usa este evento ainda" : "Onde ele é usado");
    size_t n = 0;
    for (const EventUse& u : pieces) {
        if (n++ == 12) break;
        spot("uso-" + std::to_string(n), {column.x, column.y, column.w, line}, u.where(), Look::Row, false, [this, u] { go(u.file, u.line, u.page); });
        shown.back().same = same_use(u), column.y += line;
    }
    if (!chosen.empty() && editor.scene().pieces.contains(chosen) && editor.scene().pieces.at(chosen).text("evento.nome") != now) { const std::string label_of = editor.scene().pieces.at(chosen).name; button("liga", "Ligar à peça " + (label_of.empty() ? chosen : label_of), [this] { link(chosen, now); }); }
    heading("O arquivo");
    field("evento-arquivo", "Nome do arquivo", "Quem usa o evento muda junto.", now, [this](const std::string& s) { const std::string to = slug(s); if (to.empty()) return std::string("o arquivo precisa de um nome"); return to == now ? std::string() : rename("evento", now, to); });
    button("testa-evento", "Rodar os testes dele", [this] { tab = Tab::Tests, test(now); });
    button("apaga-evento", "Apagar o evento", [this] { const std::string was = now; if (say(desk.run("apagar_evento nome=" + quote(now))).empty()) now.clear(), about_event = false, message = "O evento " + was + " saiu. Ctrl+Z o traz de volta"; });
}

// ---- a conversa, vista como no jogo ----
bool EventPanel::talks() const { const EventLine* l = about_event || menu ? nullptr : picked(); return l && (l->name == "fala" || l->name == "numero" || l->name == "escolha" || l->name == "opcao"); }
// A linha de conversa que ainda está na caixa quando `at` começa: antes dela só há o que não espera nem troca de caixa. Nenhuma: −1.
static int talk_before(const EventLines& lines, int at) {
    static const std::set<std::string, std::less<>> Quick{"", "ligar", "desligar", "variavel", "dar", "tirar", "dinheiro"};
    while (--at >= 0 && Quick.contains(lines[size_t(at)].name)) {}
    return at >= 0 && (lines[size_t(at)].name == "fala" || lines[size_t(at)].name == "numero") ? at : -1;
}
// O que a caixa do jogo mostra no comando escolhido, com os valores da peça no lugar: o que ela já tinha, e o que ele põe. `story_talk` é o do jogo.
EventPanel::Said EventPanel::said(const Arguments& own, const std::function<std::string(const std::string&)>& words) const {
    EventLines lines = sheet()->lines;
    const int here = drafting() ? draft->at : row;
    if (drafting() && draft->fresh) lines.insert(lines.begin() + here, draft->lines.begin(), draft->lines.end());  // como se ele já tivesse entrado
    else if (drafting()) lines[size_t(here)] = draft->lines[0];
    const auto deep = event_depths(lines);
    int at = here;
    if (lines[size_t(at)].name == "opcao") for (int i = at; i-- > 0;) if (lines[size_t(i)].name == "escolha" && deep[size_t(i)] == deep[size_t(at)]) { at = i; break; }
    const auto talk_at = [&](int i) {
        EventLine l = lines[size_t(i)];
        if (EventLine full = l; fill_own(full, own).empty()) l = std::move(full);  // sem o valor, o jogo pula a linha: aqui se vê o que falta
        EventLines parts;
        if (l.name == "escolha") for (size_t k = size_t(i) + 1, end = event_end(lines, size_t(i)); k < end; k++) if (lines[k].name == "opcao" && deep[k] == deep[size_t(i)]) parts.push_back(lines[k]);
        return story_talk(desk.as_is(), now, l, parts, own, words, [](const std::string&) {});
    };
    const StoryAsk own_ask = talk_at(at);
    Said o{own_ask.text, own_ask.who, own_ask.face, own_ask.options, own_ask.kind == StoryAsk::Number};
    for (int i = at; own_ask.kind != StoryAsk::Say && (i = talk_before(lines, i)) >= 0;) {  // a escolha e o número entram na caixa da fala de antes
        const StoryAsk was = talk_at(i);
        if (o.text.empty()) o.text = was.text;
        if (was.kind == StoryAsk::Say) { o.who = was.who, o.face = was.face; break; }
    }
    if (own_ask.kind != StoryAsk::Say) return o;
    size_t next = size_t(at) + 1;                           // e a fala já mostra a escolha que vem logo depois
    while (next < lines.size() && lines[next].name.empty()) next++;
    if (next < lines.size() && lines[next].name == "escolha") o.options = talk_at(int(next)).options;
    return o;
}
void EventPanel::paint_talk(Rect r) {
    const Tales& t = desk.tales();
    if (language.empty() || std::none_of(t.languages.all.begin(), t.languages.all.end(), [&](const Language& o) { return o.code == language; })) language = t.languages.base;
    Languages tongue = t.languages;
    tongue.use(language);
    Arguments own;                                          // da peça escolhida, ou da primeira que tem este evento
    const auto& pieces = editor.scene().pieces;
    if (const auto i = pieces.find(chosen); i != pieces.end() && i->second.text("evento.nome") == now) own = own_values(i->second);
    for (const auto& [id, piece] : pieces) if (own.empty() && piece.text("evento.nome") == now) own = own_values(piece);
    std::string key = language + "|" + now + "|" + leaf + "|" + std::to_string(drafting() ? draft->at : row) + "|" + (drafting() ? picked()->write() : "");
    key += "|" + std::to_string(desk.changes()) + "|" + std::to_string(int(r.w));
    for (const auto& [field, value] : own) key += "|" + field + "=" + value.write();
    const float keep = brush->scale, wide = brush->width, high = brush->height, k = std::min((r.w - 20) / 1440, 1.f);
    brush->scale = keep * k, brush->width = 1920, brush->height = 1080;  // a mesma tela do jogo, menor: as contas e as quebras são as dele
    talk.space = screen_space(*brush, {0, 0, 1920 * brush->scale, 1080 * brush->scale}, 3.78f * brush->scale);
    if (key != talk_of) {
        talk_of = key, talk.clear(), talk_page_at = 0;
        Flaws none;
        const std::string mine = desk.folder + "/telas/conversa.tela.toml";
        std::optional<GameScreen> own_screen;
        if (std::error_code no; std::filesystem::exists(mine, no)) own_screen = GameScreen::load(mine, none);
        talk.put(TalkScreen, own_screen ? std::move(*own_screen) : talk_screen()), talk.open(TalkScreen);
        GameScreen& s = *talk.find(TalkScreen);
        talk_said = said(own, [&](const std::string& written) { return story_words(t, written, own, &tongue); });
        const auto& [text, who, face, options, number] = talk_said;
        s.change("quem", "texto", talk_plain(who)), s.change("quem", "visivel", !who.empty());
        if (!face.empty()) s.change("rosto", "figura", face);
        s.change("rosto", "visivel", !face.empty());
        talk_split = talk_pages(talk, text);
        Value::Texts all;
        for (const std::string& o : options) all.push_back(talk_plain(o));
        s.change("opcoes", "quebra", true), s.change("opcoes", "itens", all);
    }
    const bool options = !talk_said.options.empty(), number = talk_said.number;
    talk_page_at = std::clamp(talk_page_at, 0, std::max(0, int(talk_split.size()) - 1));
    const bool final_page = talk_page_at + 1 >= int(talk_split.size());
    GameScreen& s = *talk.find(TalkScreen);
    std::string page_text;
    if (!talk_split.empty()) for (size_t i = 0; i < size_t(TalkLines); i++) {
        const auto& said_lines = talk_split[size_t(talk_page_at)].lines;
        if (i >= said_lines.size() && final_page && (options || number)) break;
        page_text += (i ? "\n" : "") + (i < said_lines.size() ? said_lines[i] : "");
    }
    s.change("texto", "texto", talk_plain(page_text)), s.change("opcoes", "visivel", final_page && options);
    s.change("numero", "visivel", final_page && number), s.change("certo", "visivel", final_page && number);
    talk.arrange();
    const size_t quads = brush->quads.size();
    draw_screens(*brush, talk);
    Region box{240, 800, 1440, 280};
    for (const auto& one : talk.shown()) if (const auto* spot_of = one.find("quadro")) box = spot_of->all;
    const float scale = brush->scale;
    brush->scale = keep, brush->width = wide, brush->height = high;
    const Rect stage{r.x + 4, r.y + line + 4, r.w - 8, r.h - line - 8};
    const float dx = std::round(stage.x * keep + (stage.w * keep - 1440 * scale) / 2 - 240 * scale), dy = std::round((stage.y + stage.h - 4) * keep - (box.y + box.h) * scale);
    for (size_t i = quads; i < brush->quads.size(); i++) brush->quads[i].center[0] += dx, brush->quads[i].center[1] += dy;
    brush->cut(quads, stage.x, stage.y, stage.w, stage.h);
    paint_talk_bar({r.x, r.y, r.w, line}, final_page, stage.h * keep < box.h * scale);
}
// A barra de cima: em que página está, e em que idioma.
void EventPanel::paint_talk_bar(Rect r, bool last_page, bool short_of) {
    const Tales& t = desk.tales();
    brush->hline(with(brush->style.text, .25f), r.x, r.y, r.w);
    float x = r.x + 6;
    const auto put = [&](const std::string& id, const std::string& name, Look look, bool lit, std::function<void()> act) { const float w = brush->measure(name, letter).x + 22; spot(id, {x, r.y + 3, w, line}, name, look, lit, std::move(act), 0, true), x += w + 4; };
    put("conversa", "Como aparece no jogo", Look::Plain, false, nullptr);
    if (talk_split.size() > 1) {
        put("fala-antes", "‹", Look::Button, false, talk_page_at > 0 ? std::function<void()>([this] { talk_page_at--; }) : nullptr);
        put("fala-pagina", "Página " + std::to_string(talk_page_at + 1) + " de " + std::to_string(talk_split.size()), Look::Plain, false, nullptr);
        put("fala-depois", "›", Look::Button, false, !last_page ? std::function<void()>([this] { talk_page_at++; }) : nullptr);
    }
    if (t.languages.all.size() > 1) for (const Language& o : t.languages.all) { const std::string code = o.code; put("idioma-" + code, code, Look::Tab, code == language, [this, code] { language = code; }); }
    if (short_of) put("fala-alta", "a caixa passa deste espaço: aumente o painel", Look::Bad, false, nullptr);
}

// ---- as peças da cena ----
void EventPanel::new_piece() {
    const bool flat = editor.scene().flat;
    Vec3 near{};
    const auto hero = editor.scene().pieces.find(desk.tales().state.text("quem_joga", "heroi"));
    const Value* place = hero == editor.scene().pieces.end() ? nullptr : hero->second.find("lugar.em");
    const auto* n = place ? place->as<Value::Numbers>() : nullptr;
    if (n && n->size() >= 2) near = {float((*n)[0]), float((*n)[1]), 0};
    const Answer a = on_scene({"criar nome=\"Peça nova\" em=" + (flat ? Value(Value::Numbers{near.x + 32, near.y}) : Value(near)).write()});
    say(a);
    if (!a.ok) return;
    for (const auto& [id, p] : editor.scene().pieces) if (p.name == "Peça nova") chosen = id;
    if (!a.said.empty() && editor.scene().pieces.contains(a.said)) chosen = a.said;
    if (choose_piece) choose_piece(chosen);
    wanted = "peca-nome", message = "A peça nasceu ao lado de quem joga. Ctrl+S grava a cena";
}
void EventPanel::paint_pieces(Rect r) {
    own_here = false;
    const auto& all = editor.scene().pieces;
    const float left = std::clamp(r.w * .34f, 240.f, 460.f);
    column = {r.x + 6, r.y + 4, left - 12, 0};
    const std::string what = search("peca", "Procurar peça");
    button("nova-peca", "+ Nova peça", [this] { new_piece(); });
    std::vector<const std::string*> seen;
    for (const auto& [id, p] : all) if (found(id + " " + p.name + " " + p.text("evento.nome"), what)) seen.push_back(&id);
    list("pecas", {r.x, column.y, left, r.y + r.h - column.y}, seen.size(), [&](size_t i, Rect box) {
        const std::string id = *seen[i], event = all.at(id).text("evento.nome"), label_of = all.at(id).name;
        spot("peca-" + id, box, (label_of.empty() ? id : label_of) + (event.empty() ? "" : "   ·   " + event), Look::Row, id == chosen, [this, id] { chosen = id; if (choose_piece) choose_piece(id); });
    });
    brush->vline(with(brush->style.text, .2f), r.x + left, r.y, r.h);
    form("peca", {r.x + left + 1, r.y, std::min(r.w - left - 1, 620.f), r.h}, [this] { paint_piece(); });
}
void EventPanel::paint_piece() {
    const Tales& t = desk.tales();
    const auto& all = editor.scene().pieces;
    const auto i = all.find(chosen);
    if (i == all.end()) return words("Escolha uma peça para ver o evento dela, ou crie uma.");
    const Piece& p = i->second;
    const std::string id = chosen, event = p.text("evento.nome");
    heading(p.name.empty() ? id : p.name);
    for (const Flaw& f : flaws) if (f.file == desk.scene && f.piece == id) words(f.field + ": " + f.what, false);
    const auto change = [this, id](const std::string& f, const Value& v) { return say(on_scene({"mudar peca=" + quote(id) + " campo=" + quote(f) + " valor=" + v.write()})); };
    const auto give = [this, id, change](const std::string& f, const F& rule) -> Give { return [this, id, change, f, rule](const std::string& s) -> std::string {
        if (s.empty()) return editor.scene().pieces.contains(id) && !editor.scene().pieces.at(id).find(f) ? "" : say(on_scene({"tirar peca=" + quote(id) + " campo=" + quote(f)}));
        return change(f, read_value(rule, s));
    }; };
    const auto value = [&](const std::string& f) { const Value* v = p.find(f); return v ? show_value(*v) : std::string(); };
    field("peca-nome", "Nome", "", p.name, [this, id](const std::string& s) { return say(on_scene({"nomear peca=" + quote(id) + " nome=" + quote(s)})); });
    F points, picture, number, numbers;
    points.kind = Rule::Text, points.points = F::Event, picture.kind = Rule::Text, picture.points = F::Picture, number.kind = Rule::Number, numbers.kind = Rule::Any, numbers.name = "cor";
    std::vector<Choice> events;
    for (const auto& [n, e] : t.events) events.push_back({n, text_of(e.fields, "nome").empty() ? n : text_of(e.fields, "nome"), ""});
    field("peca-evento", "Evento", "O que acontece com ela. Vazio, nada.", event, give("evento.nome", points), events);
    if (t.events.contains(event)) button("abre-evento", "Abrir o evento", [this, event] { show(event); });
    else button("cria-evento", "Criar um evento para ela", [this, id] { new_event(editor.scene().pieces.at(id).name.empty() ? id : editor.scene().pieces.at(id).name, id); });
    field("peca-lugar", editor.scene().flat ? "Lugar: x, y em pontos" : "Lugar: x, y, z em metros", "", value("lugar.em"), give("lugar.em", numbers));
    if (editor.scene().flat) {
        field("peca-imagem", "Figura", "Sem figura, a peça não aparece, e o tamanho dela é o de baixo.", value("imagem.arquivo"), give("imagem.arquivo", picture), choices(picture));
        field("peca-pedaco", "Pedaço da figura: x, y, largura, altura", "Em pontos, numa folha com várias. Vazio, a figura inteira.", value("imagem.pedaco"), give("imagem.pedaco", numbers));
        field("peca-tamanho", "Tamanho: largura, altura em pontos", "De uma peça sem figura, como a entrada de uma casa.", value("evento.tamanho"), give("evento.tamanho", numbers));
    }
    field("peca-alcance", "De quantos metros se age", "Sem isto, 1.", value("evento.alcance"), give("evento.alcance", number));
    // os valores que o evento pede à peça, cada um com as escolhas do campo em que entra
    std::map<std::string, F> asked;
    if (const auto e = t.events.find(event); e != t.events.end()) for (const EventPage& page : e->second.pages) for (const EventLine& l : page.lines) if (const EventCommand* c = event_command(l.name)) for (const auto* rules : {&c->rules, c->conditions ? &event_conditions() : nullptr}) if (rules) for (const F& f : *rules) if (const auto v = l.with.find(f.name); v != l.with.end()) if (const std::string n = own_value(f, v->second); !n.empty()) asked.try_emplace(n, f);
    for (const auto& [f, v] : p.fields) if (f.starts_with(OwnPart)) { F any; any.kind = Rule::Any, any.name = "valor", asked.try_emplace(f.substr(OwnPart.size()), any); }
    if (!asked.empty()) heading("O que esta peça diz ao evento");
    for (const auto& [n, f] : asked) {
        const std::string full = std::string(OwnPart) + n;
        field("peca-valor-" + n, n + (p.find(full) ? "" : ": falta"), f.about, value(full), [give, full, f = f](const std::string& s) { const std::string bad = s.empty() || f.name == "valor" ? "" : event_misfit(f, read_value(f, s)); return bad.empty() ? give(full, f)(s) : bad; }, choices(f), takes_many(f), maker(f));
    }
}

// ---- as chaves e as variáveis ----
void EventPanel::paint_names(Rect r) {
    const StateFile& s = desk.tales().state;
    const float left = std::clamp(r.w * .4f, 260.f, 560.f);
    column = {r.x + 6, r.y + 4, left - 12, 0};
    const std::string what = search("nome", "Procurar");
    const auto fresh = [this](const char* what, const char* like) { return [this, what, like] {
        const std::string id = desk.free_name(what, like);
        if (say(desk.run(std::string(what) + " nome=" + quote(id) + " sobre=\"\"")).empty()) kind = what, name = id, searches["nome"].clear(), wanted = "nome-nome";
    }; };
    const float half = (left - 18) / 2;
    spot("nova-chave", {r.x + 6, column.y, half, line}, "+ Nova chave", Look::Button, false, fresh("chave", "chave-nova")), spot("nova-variavel", {r.x + 12 + half, column.y, half, line}, "+ Nova variável", Look::Button, false, fresh("variavel", "variavel-nova"));
    column.y += line + 4;
    std::vector<std::pair<bool, const std::pair<const std::string, std::string>*>> all;
    for (const auto& one : s.switches) if (found(one.first + " " + one.second, what)) all.push_back({true, &one});
    for (const auto& one : s.variables) if (found(one.first + " " + one.second, what)) all.push_back({false, &one});
    list("nomes", {r.x, column.y, left, r.y + r.h - column.y}, all.size(), [&](size_t i, Rect box) {
        const auto& [key, one] = all[i];
        const std::string id = one->first, of = key ? "chave" : "variavel";
        spot(of + "-" + id, box, std::string(key ? "chave" : "número") + "   " + id + (one->second.empty() ? "" : "   –   " + one->second), Look::Row, id == name && of == kind, [this, id, of] { name = id, kind = of, rolled["nome"] = 0; });
    });
    brush->vline(with(brush->style.text, .2f), r.x + left, r.y, r.h);
    form("nome", {r.x + left + 1, r.y, r.w - left - 1, r.h}, [&] {
        const auto& table = kind == "chave" ? s.switches : s.variables;
        const auto i = table.find(name);
        if (i == table.end()) { heading(std::to_string(s.switches.size()) + " chaves, " + std::to_string(s.variables.size()) + " variáveis"); words("Uma chave é ligada ou desligada, como \"a porta já abriu\". Uma variável é um número, como quantos limões se colheram. As que começam por eu. são só de uma peça, e não entram nesta lista."); return words("Com o jogo rodando pelo F5, os eventos ainda não correm: por isso os valores de agora não aparecem aqui."); }
        heading((kind == "chave" ? "Chave " : "Variável ") + name);
        const std::string of = kind, id = name;
        field("nome-nome", "Nome", "Quem a usa muda junto: eventos, textos, testes, scripts e cenas.", id, [this, of, id](const std::string& text) { const std::string to = slug(text); if (to.empty()) return std::string("ela precisa de um nome"); return to == id ? std::string() : rename(of, id, to); });
        field("nome-sobre", "O que ela é", "Só para quem monta o jogo.", i->second, [this, of, id](const std::string& text) { return say(desk.run(of + " nome=" + quote(id) + " sobre=" + quote(text))); });
        const auto uses = desk.uses(kind, name);
        heading(uses.empty() ? "Ninguém a usa" : "Onde é usada");
        size_t n = 0;
        for (const EventUse& u : uses) {
            if (n++ == 200) { words("e mais " + std::to_string(uses.size() - 200)); break; }
            std::string told = u.what;
            std::string why;
            if (u.file.starts_with("eventos/")) if (const auto l = EventLine::read(u.what, why)) told = say_line(*l, desk.tales());
            spot("uso-" + std::to_string(n), {column.x, column.y, column.w, line}, told, Look::Row, false, [this, u] { go(u.file, u.line, u.page); });
            shown.back().same = same_use(u), column.y += line - 6;
            label(u.where(), with(brush->style.text, .5f), {column.x + 10, column.y, column.w - 10, 22}, 15), column.y += 26;
        }
        if (uses.empty()) button("tira-nome", "Tirar da lista", [this, of, id] { if (say(desk.run("tirar_" + of + " nome=" + quote(id))).empty()) name.clear(); });
    });
}

// ---- os defeitos e os testes ----
void EventPanel::paint_flaws(Rect r) {
    if (flaws.empty()) return form("defeitos", r, [&] { words(checked ? "Nenhum defeito: tudo o que os eventos apontam existe." : "Conferindo…"); });
    list("defeitos", r, flaws.size(), [&](size_t i, Rect box) {
        const Flaw f = flaws[i];
        spot("defeito-" + std::to_string(i + 1), box, f.say(), Look::Bad, false, [this, f] { go_to(f); });
    });
}
void EventPanel::paint_tests(Rect r) {
    form("testes", r, [&] {
        const float half = std::min((column.w - 8) / 2, 360.f);
        spot("testa-todos", {column.x, column.y, half, line + 2}, "Rodar todos os testes", Look::Button, false, [this] { test(""); });
        spot("testa-um", {column.x + half + 8, column.y, half, line + 2}, now.empty() ? "Rodar os de um evento" : "Rodar os de " + now, Look::Button, false, now.empty() ? nullptr : std::function<void()>([this] { test(now); }));
        column.y += line + 10;
        std::string one;
        for (const char c : report + "\n") if (c != '\n') one += c; else if (!one.empty()) { const bool bad = one.find("CAIU") != one.npos; column.y += paragraph(one, bad ? Wrong : with(brush->style.text, .85f), column), one.clear(); }
        if (!report.empty()) column.y += 10;
        const auto all = desk.tests("");
        heading(all.empty() ? "Ainda não há testes" : "Os casos que há");
        for (const std::string& c : all) column.y += paragraph(c, with(brush->style.text, .7f), column);
        words("Cada caso é uma história curta em testes/NOME.eventos.toml: agir faz o evento, responde dá as respostas, e espera confere. O guia é docs/eventos.md.");
    });
}

// ---- o mouse e o teclado ----
// Todo toque passa por aqui: antes de mudar de lugar, o que se escrevia vale. Recusado, o campo fica, e o toque não faz nada. Se valeu, o que se tocou é
// procurado de novo, pois a linha e o texto dele podem ser outros.
void EventPanel::touch(Spot s) {
    if (!s.act) return;
    if (s.keeps || (open && s.id == open->id)) return s.act();
    const auto lines = [&] { const EventPage* p = sheet(); return p ? p->lines : EventLines{}; };
    const size_t version = desk.changes(), left = lost.size();
    EventLines was = lines();
    std::optional<int> to = s.line;
    look_outside(), put_at = -1;
    if (s.line >= 0) { EventLines is = lines(); to = line_now(was, is, s.line), was = std::move(is); }
    if (!commit()) return;
    desk.tales();                                           // o campo de uma peça vai para a cena, e só aqui a mesa vê a mudança
    if (version == desk.changes() && left == lost.size()) return s.act();
    const std::string told = message;
    const bool bad = refused;
    if (s.line >= 0) {                                      // uma linha do evento: a mesma, no número que ela tem agora
        if (to) to = line_now(was, lines(), *to);
        if (!to) { refused = true, message = "A linha em que você clicou não está mais lá"; return; }
        select(*to), message = told, refused = bad;
        return;
    }
    again(false);
    const Spot* best = nullptr;                             // com o mesmo nome, o mais perto de onde se tocou; e um uso, o do mesmo lugar
    const auto far = [&](const Spot& o) { return std::abs(o.box.x - s.box.x) + std::abs(o.box.y - s.box.y); };
    for (const Spot& o : shown) if ((s.same.empty() ? o.id == s.id : o.same == s.same) && (!best || far(o) < far(*best))) best = &o;
    if (!best || !best->act) return;
    const auto act = best->act;
    act();
    if (message.empty()) message = told, refused = bad;
}
// Onde está agora a linha `at` de antes. O que o painel pôs se sabe ao certo; o que veio de fora, `moved` acha.
std::optional<int> EventPanel::line_now(const EventLines& was, const EventLines& is, int at) const {
    EventLines before = is;
    const int many = put_at < 0 ? 0 : int(is.size()) - int(was.size());
    if (many > 0 && put_at <= int(was.size())) before.erase(before.begin() + put_at, before.begin() + put_at + many);
    if (many > 0 && before == was) return at < put_at ? at : at + many;
    if (const auto to = moved(was, is, at)) return to;
    return was.size() == is.size() && was[size_t(at)].name == is[size_t(at)].name ? std::optional(at) : std::nullopt;  // ela mesma mudou, no lugar
}
bool EventPanel::tap(float x, float y) {
    if (!area.has(x, y)) return false;
    for (size_t i = shown.size(); i-- > 0;) {
        if (!shown[i].box.has(x, y)) continue;
        if (open && shown[i].id == open->id) {              // dentro do campo aberto: o cursor vai para onde se clicou
            const size_t l = std::min(size_t(std::max(0.f, (y - open->box.y - 4) / (letter * 1.35f))), open->lines.size() - 1);
            size_t c = open->lines[l].first;
            while (c < open->lines[l].second && brush->measure(open->text.substr(open->lines[l].first, after(open->text, c) - open->lines[l].first), letter).x < x - open->box.x - 4) c = after(open->text, c);
            return open->caret = c, true;
        }
        return touch(shown[i]), true;
    }
    return commit(), true;
}
bool EventPanel::tap(std::string_view id) {
    for (const Spot& s : shown) if (s.id == id) { const bool can = bool(s.act); return touch(s), can; }
    return false;
}
void EventPanel::scroll(float x, float y, int lines) {
    for (size_t i = wheels.size(); i-- > 0;) if (wheels[i].box.has(x, y)) { rolled[wheels[i].id] += float(lines) * line; return; }
}
void EventPanel::mark_all() { if (open) open->marked = true; }
void EventPanel::write(const std::vector<char32_t>& typed) {
    if (!open) return;
    for (const char32_t c : typed) {
        if (c == 8 && std::exchange(open->marked, false)) { open->text.clear(), open->caret = 0, open->fresh = false; continue; }
        if (c == 8) { const size_t from = before(open->text, open->caret); open->text.erase(from, open->caret - from), open->caret = from, open->fresh = false; }
        else if (c >= 32 && c != 127) { std::string s; put_letter(s, c), paste(s); }
    }
}
void EventPanel::paste(const std::string& s) {
    if (!open) return;
    if (open->text.size() + s.size() > LongestTyped) { refused = true, message = "o campo está cheio: cabem " + std::to_string(LongestTyped) + " bytes"; return; }
    if (open->fresh && !open->choices.empty() && !open->many && open->caret == open->text.size() && open->text == open->all && !open->choices[0].value.starts_with('@')) open->text.clear(), open->caret = 0;  // num campo de escolher, escrever começa outra procura
    if (std::exchange(open->marked, false)) open->text.clear(), open->caret = 0;
    open->text.insert(open->caret, s), open->caret += s.size(), open->fresh = false, open->pick = -1;
}
void EventPanel::press(Key key, Held held) {
    if (open) {
        Open& o = *open;
        const auto count = [&] { return int(matching().size()); };
        if (const bool all_of_it = std::exchange(o.marked, false); all_of_it && key == Key::Delete) { o.text.clear(), o.caret = 0, o.fresh = false; return; }
        switch (key) {
        case Key::Enter: {
            if (held.shift) return paste("\n");
            if (o.id == "procura-comando" && first_found && !trimmed(o.text).empty()) { const EventCommand& c = *first_found; open.reset(), searches["comando"].clear(), start(c); return; }
            const auto all = matching();
            if (o.pick >= 0 && o.pick < int(all.size())) { const Choice c = *all[size_t(o.pick)]; return pick(c); }
            if (o.create && !o.fresh && !o.many && all.empty()) if (const Choice c = o.create(o.text); c.make) return pick(c);  // só há uma coisa a fazer com um nome novo: criá-lo
            commit();
            return;
        }
        case Key::Escape: if (o.id == "procura-comando") menu = false; open.reset(), refused = false, message.clear(); return;
        case Key::Tab: {
            const auto i = std::find(last_order.begin(), last_order.end(), o.id);
            const size_t at = size_t(i - last_order.begin()), n = last_order.size();
            if (!commit() || i == last_order.end()) return;
            wanted = last_order[(at + (held.shift ? n - 1 : 1)) % n];
            return;
        }
        case Key::Left: o.caret = before(o.text, o.caret); return;
        case Key::Right: o.caret = after(o.text, o.caret); return;
        case Key::Home: o.caret = 0; return;
        case Key::End: o.caret = o.text.size(); return;
        case Key::Delete: o.text.erase(o.caret, after(o.text, o.caret) - o.caret), o.fresh = false; return;
        case Key::Up: o.pick = std::max(-1, o.pick - 1); return;
        case Key::Down: o.pick = std::min(count() - 1, o.pick + 1); return;
        case Key::PageUp: o.pick = std::max(-1, o.pick - 8); return;
        case Key::PageDown: o.pick = std::min(count() - 1, o.pick + 8); return;
        }
        return;
    }
    if (key == Key::Escape) {
        if (menu) menu = false; else if (drafting()) erase(); else refused = false, message.clear();
        return;
    }
    if (tab != Tab::Events) return;
    look_outside();                                         // a tecla fala da linha que se vê, e ela pode ter mudado de número agora mesmo
    if (!sheet()) return;
    const int count = int(sheet()->lines.size());
    const auto to = [&](int r) { if (!draft || !drafting()) select(std::clamp(r, -1, count - 1)), to_reveal["comandos"] = size_t(row + 1); };
    switch (key) {
    case Key::Up: if (held.alt) move(true); else to(row - 1); break;
    case Key::Down: if (held.alt) move(false); else to(row + 1); break;
    case Key::PageUp: to(row - 10); break;
    case Key::PageDown: to(row + 10); break;
    case Key::Home: to(-1); break;
    case Key::End: to(count - 1); break;
    case Key::Delete: erase(); break;
    case Key::Enter: case Key::Tab: for (const std::string& id : order) if (id.starts_with(marked() ? "campo-" : about_event ? "evento-" : "pagina-")) { wanted = id; break; } break;
    case Key::Left: case Key::Right: case Key::Escape: break;
    }
}
void EventPanel::leave() { commit(), menu = false; }        // recusado, o campo espera aberto, com o que se escreveu e o motivo
void EventPanel::followed(const std::string& what, bool back) {
    idle = 0;
    if (what.empty()) { refused = true, message = back ? "não há o que desfazer" : "não há o que refazer"; return; }
    const size_t was = lost.size();
    menu = false, refused = false, message.clear();
    follow(false);
    refused = !desk.unsaved().empty(), message = (lost.size() == was ? "" : std::string(Aside) + ". ") + (back ? "desfeito: " : "refeito: ") + what;
    if (!desk.news.empty()) message = std::exchange(desk.news, {});
}
void EventPanel::look_outside() {
    since = 0, remember();
    const size_t was = lost.size();
    if (desk.refresh()) follow(true), idle = 0;
    if (!desk.news.empty()) refused = lost.size() != was || !desk.unsaved().empty(), message = (lost.size() == was ? "" : std::string(Aside) + ". ") + std::exchange(desk.news, {});
}
void EventPanel::update(float seconds) {
    idle += seconds, since += seconds;
    if (since >= 1) look_outside();
    desk.tales();
    if (idle >= .3f) recheck();
}
// O defeito que se clicou pode ser de antes da última mudança: confere de novo, e acha o mesmo, o mais perto da linha em que ele estava.
void EventPanel::go_to(const Flaw& f) {
    recheck();
    const Flaw* best = nullptr;
    for (const Flaw& o : flaws) if (o.file == f.file && o.piece == f.piece && o.what == f.what && (!best || std::abs(o.line - f.line) < std::abs(best->line - f.line))) best = &o;
    if (!best) { refused = false, message = "Esse defeito já não há"; return; }
    const Flaw now_at = *best;
    go(now_at.file, now_at.line, now_at.piece);
}
void EventPanel::recheck() {
    if (checked == desk.changes()) return;
    flaws = desk.check(), checked = desk.changes(), flaw_at.clear();
    for (const Flaw& f : flaws) flaw_at.emplace(std::pair{f.file, f.line}, f.what);
}
}  // namespace atelie
