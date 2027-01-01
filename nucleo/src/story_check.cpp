// SPDX-License-Identifier: MIT
// A pasta dos eventos lida inteira: o que cada um usa, o que não existe, e os testes em texto.
#include <algorithm>
#include <cmath>
#include <deque>
#include <filesystem>
#include <sstream>

#include "atelie/library.h"
#include "atelie/map_tree.h"
#include "atelie/project.h"
#include "atelie/save.h"
#include "atelie/story.h"
#include "event_words.h"
#include "reader.h"

namespace atelie {
namespace fs = std::filesystem;
using F = EventField;
constexpr uintmax_t MostScene = uintmax_t(64) << 20;
static std::string slurp(const fs::path& p) { std::string why; return read_safely(p.string(), why, MostScene).value_or(""); }  // o que não se lê, `check` diz
static std::vector<std::string> files(const std::string& folder, const std::string& under, std::string_view ending) {  // a partir da pasta do projeto, em ordem
    std::vector<std::string> out;
    std::error_code none;
    const fs::path root = under.empty() ? fs::path(folder) : fs::path(folder) / under;
    for (auto i = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, none); !none && i != fs::end(i); i.increment(none)) if (const std::string p = i->path().string(); p.ends_with(ending)) out.push_back(i->path().lexically_relative(folder).generic_string());
    std::sort(out.begin(), out.end());
    return out;
}
// Os textos da pasta: o que está na mão do editor vale no lugar do que está no disco.
static std::string slurp(const Tales& t, const std::string& file) { const auto i = t.at_hand.find(file); return i != t.at_hand.end() ? i->second : t.may && !t.may(file) ? "" : slurp(fs::path(t.folder) / file); }
static std::vector<std::string> files(const Tales& t, const std::string& under, std::string_view ending) {
    std::vector<std::string> out = files(t.folder, under, ending);
    for (const auto& [file, text] : t.at_hand) if (file.ends_with(ending) && (under.empty() || file.starts_with(under + "/")) && std::find(out.begin(), out.end(), file) == out.end()) out.push_back(file);
    return std::sort(out.begin(), out.end()), out;
}
static std::optional<std::string> text_of(const Tales& t, const std::string& file, std::string& why, uintmax_t most) {
    if (const auto i = t.at_hand.find(file); i != t.at_hand.end()) return i->second;
    if (t.may && !t.may(file)) return why = "está fora da pasta do projeto", std::nullopt;
    return read_safely(t.folder + "/" + file, why, most);
}
std::string EventUse::where() const { return file + (line ? ": linha " + std::to_string(line) : "") + (page.empty() ? "" : ", " + page); }

Tales Tales::load(const std::string& folder, Flaws& flaws, const std::function<bool(const std::string&)>& may) {
    Tales t;
    t.folder = folder, flaws.clear();
    std::error_code none;
    if (!(t.any = fs::is_directory(fs::path(folder) / "eventos", none))) return t;
    const auto keep = [&](Flaws& from, const std::string& file) { for (Flaw& f : from) { if (f.file.empty()) f.file = file; flaws.push_back(std::move(f)); } from.clear(); };
    Flaws some;
    if (const std::string file = std::string("eventos/") + StateFile::Name; fs::exists(fs::path(folder) / file, none) && (!may || may(file))) { if (auto read = StateFile::load(folder + "/" + file, some)) t.state = std::move(*read); else keep(some, file); }
    if (fs::is_directory(fs::path(folder) / "fichas", none)) { if (auto read = Cards::load(folder + "/fichas", some)) t.cards = std::move(*read); else keep(some, "fichas"); }
    if (const auto project = Project::load(folder, some)) if (const auto b = project->fields.find("idioma.base"); b != project->fields.end()) if (const auto* code = b->second.as<std::string>()) t.languages.base = *code;
    t.languages.load(folder, may), t.languages.use("");
    for (const std::string& file : files(folder, "eventos", EventFile::Ending)) {
        if (may && !may(file)) continue;
        if (auto read = EventFile::load(folder + "/" + file, some)) t.events.emplace(file.substr(8, file.size() - 8 - EventFile::Ending.size()), std::move(*read)); else keep(some, file);
    }
    t.compile();
    return t;
}

// ---- o que há em volta, nos testes ----
static std::map<std::string, Scene> whole_scenes(const Tales&, Flaws& out);
// A cena a que um `ir` leva: a que ele diz, ou a do mapa, se ela existe. Vazia é a de quem o chamou.
static std::string scene_for(const std::string& asked, const std::map<std::string, Scene>& scenes) {
    if (!asked.ends_with(".mapa.toml")) return asked;
    const std::string own = scene_of_map(asked);
    return scenes.contains(own) ? own : "";
}
namespace {
struct Notes : StoryWorld {                                 // o que há em volta: só anota, e responde com a fila
    Story* story = nullptr;
    std::deque<Value> queue;
    std::vector<std::string> said, played, opened, troubles;
    std::string scene, wrong;
    std::map<int, std::string> saved;
    std::optional<StoryAsk> open;
    void ask(const StoryAsk& a) override { if (a.kind == StoryAsk::Say || a.kind == StoryAsk::Number) said.push_back(a.text); open = a; }
    void walk(const StoryRoute&) override {}
    bool walking(const std::string&) override { return false; }
    std::string go(const StoryTrip& t) override { if (const std::string to = scene_for(t.scene.empty() ? t.map : t.scene, scenes); !to.empty()) scene = to; return ""; }
    std::string call(const std::string& f, const Arguments& with) override { if (f == "tocar" || f == "musica") played.push_back(only(with, "arquivo")); if (f == "abrir_tela") opened.push_back(only(with, "tela")); return ""; }
    void tell(const std::string&, const std::vector<Value>&) override {}
    std::string save(int slot) override { std::string why; saved[slot] = story->state.write(why); return why; }
    std::string load(int slot, bool& found) override { const auto i = saved.find(slot); found = i != saved.end(); return found ? story->state.read(i->second) : ""; }
    bool kept() override { return saved.contains(0); }
    void trouble(const std::string& t) override { troubles.push_back(t); }
    std::map<std::string, Scene> scenes;                    // de onde vêm os valores das peças
    Arguments mine;                                         // os da última que agiu
    Arguments own(const std::string& piece) override {
        for (const auto& [file, s] : scenes) if (const auto p = s.pieces.find(piece); p != s.pieces.end()) if (Arguments all = own_values(p->second); !all.empty()) return all;
        return {};
    }

    std::string reply() {                                   // responde ao que está aberto; por que não deu, ou nada
        const StoryAsk a = *open;
        const auto fail = [&](const std::string& why) { return story->at() == "eventos" ? why : story->at() + ": " + why; };
        if (a.kind == StoryAsk::Say) return open.reset(), story->answer(true), "";
        const char* what = a.kind == StoryAsk::Choose ? "a escolha" : a.kind == StoryAsk::Number ? "o número" : a.kind == StoryAsk::Shop ? "a loja" : "a batalha";
        if (queue.empty()) return fail("falta a resposta para " + std::string(what) + ": ponha em responde");
        const Value v = queue.front();
        const auto* t = v.as<std::string>();
        const auto* n = v.as<double>();
        queue.pop_front();
        const auto bad = [&](const std::string& why) { return fail("a resposta " + v.write() + " não serve para " + what + ": " + why); };
        if (a.kind == StoryAsk::Choose) {
            double at = n ? *n : 0;
            if (t) for (size_t i = 0; i < a.options.size(); i++) if (a.options[i] == story->words(*t, mine)) at = double(i + 1);
            if (at < 1 || at > double(a.options.size()) || at != std::floor(at)) return bad("é de 1 a " + std::to_string(a.options.size()));
            return open.reset(), story->answer(at), "";
        }
        if (a.kind == StoryAsk::Number) return !n || *n < a.least || *n > a.most ? bad("é de " + Value(a.least).write() + " a " + Value(a.most).write()) : (open.reset(), story->answer(*n), "");
        if (a.kind == StoryAsk::Battle) return !t || (*t != "vitoria" && *t != "derrota" && *t != "fuga") ? bad("é vitoria, derrota ou fuga") : (open.reset(), story->answer(*t), "");
        if (!t) return bad("é o nome de um item, \"vende ITEM\" ou \"sair\"");
        if (*t == "sair") return open.reset(), story->answer(true), "";
        if (t->starts_with("vende ")) return !a.sells ? bad("esta loja não compra nada") : !story->sell(t->substr(6)) ? bad("o grupo não tem esse item") : "";
        if (std::find(a.options.begin(), a.options.end(), *t) == a.options.end()) return bad("ela não vende isto");
        return story->buy(*t) ? "" : bad("o dinheiro não dá, ou não cabe mais um");
    }
    std::string finish() {                                  // até o que prende o jogo acabar
        for (int i = 0; story->busy(); i++) {
            if (i > 100'000) return story->at() + ": não acaba";
            story->step(3600);
            if (!troubles.empty()) return std::exchange(troubles, {})[0];
            if (open) if (const std::string why = reply(); !why.empty()) return why;
        }
        return "";
    }
};
}  // namespace

Arguments own_values(const Piece& p) {
    Arguments all;
    for (auto i = p.fields.lower_bound(OwnPart); i != p.fields.end() && i->first.starts_with(OwnPart); ++i) all.emplace(i->first.substr(OwnPart.size()), i->second);
    return all;
}

std::string story_words(const Tales& tales, const std::string& written, const Arguments& own, const Languages* languages) {
    Notes nobody;
    Match match(1);
    Story story(tales, match, nobody);
    nobody.story = &story, story.languages = languages;
    return story.restart(), story.words(written, own);
}

// ---- o que cada um usa ----
static std::vector<std::string> places(const std::string& text) {  // o que há entre chaves
    std::vector<std::string> out;
    for (size_t i = text.find('{'); i != text.npos; i = text.find('{', i + 1)) if (const size_t end = text.find('}', i); end != text.npos) out.push_back(text.substr(i + 1, end - i - 1));
    return out;
}
static std::map<std::string, Scene> whole_scenes(const Tales& tales, Flaws& out) {  // as cenas do projeto com as peças prontas dentro, e por que as outras não abrem
    std::map<std::string, Scene> scenes;
    Library library(tales.folder);
    library.allows = tales.may;
    for (const std::string& file : files(tales, "cenas", ".cena.toml")) {
        Flaws bad;
        std::string why;
        const auto text = text_of(tales, file, why, MostScene);
        if (!text) { out.push_back({"", "", why, 0, file}); continue; }
        if (auto s = Scene::read(*text, bad)) scenes.emplace(file, library.whole(*s, file, bad)); else for (Flaw& f : bad) f.file = file, out.push_back(std::move(f));
    }
    return scenes;
}
std::vector<EventUse> Tales::uses() const { Flaws none; return uses(whole_scenes(*this, none), none); }
// Um valor de peça que um evento pede: o nome, o campo em que entra, e onde. `named`: dele se mostra o nome da ficha.
// `through`: os valores em que ele estava escrito; se ele mesmo está ali, os textos dão a volta.
namespace {
struct Need { std::string name; F field; std::string scene, from; bool named = false; std::set<std::string> through = {}; };
struct Reading {                                            // o que os eventos usam. A conferência lê todos; quem vai começar um, só ele e os que ele chama
    const Tales& tales;
    const std::map<std::string, Scene>& scenes;             // para saber em qual está a peça que eles apontam
    std::vector<EventUse> out = {};
    std::map<std::string, std::vector<Need>> needs = {};    // de cada evento, sem os que ele chama
    std::map<std::string, std::set<std::string>> calls = {};
    struct Own { std::string how, from, value = {}; };      // `value`: o valor que pede, se não é chave nem a própria peça
    std::map<std::string, std::vector<Own>> own = {};       // de cada um, onde fala da peça dele
    std::set<std::string> through = {};
    std::vector<Need>* into = nullptr;                      // de quem são os que aparecem agora; nos testes e no estado, de ninguém
    const std::string* reading = nullptr;                   // o evento que se lê agora

    void reach(const std::string& event, std::vector<Need>& all, std::set<std::string>& seen) const {  // com os que ele chama
        if (!seen.insert(event).second) return;
        if (const auto n = needs.find(event); n != needs.end()) all.insert(all.end(), n->second.begin(), n->second.end());
        if (const auto c = calls.find(event); c != calls.end()) for (const std::string& other : c->second) reach(other, all, seen);
    }
    const Own* speaks(const std::string& event, std::set<std::string>& seen, std::string_view given = {}) {  // onde ele, ou um que ele chama, fala da peça dele; nulo se não fala. `given`: o valor que o jogo lhe dá, sem peça
        const auto e = tales.events.find(event);
        if (e == tales.events.end() || !seen.insert(event).second) return nullptr;
        read(event, e->second);
        for (const Own& o : own[event]) if (given.empty() || o.value != given) return &o;
        for (const std::string& other : calls[event]) if (const Own* o = speaks(other, seen, given)) return o;
        return nullptr;
    }
    void mine(const EventUse& at, const std::string& how, const std::string& value = {}) { if (reading) own[*reading].push_back({how, at.where(), value}); }
    void add(const EventUse& at, const char* kind, const std::string& name) { EventUse u = at; u.kind = kind, u.name = name; out.push_back(std::move(u)); }
    // Os lugares de um texto, como {v.limoes}. Os de número, como {1}, são do idioma.
    void inside(const EventUse& at, const std::string& text) {
        const auto each = places(text);
        for (const std::string& p : std::set<std::string>(each.begin(), each.end())) {  // o que se repete se confere uma vez
            const std::string name = p.substr(p.find('.') + 1);
            if (const bool whole = p.starts_with("eu."), item = p.starts_with("item.eu."), named = p.starts_with("nome.eu."); whole || item || named) {
                F f;
                f.kind = item || named ? Rule::Text : Rule::Any, f.least = item || named ? 1 : -1e300, f.most = item || named ? 200 : 1e300, f.points = item ? F::Item : named ? F::Nothing : F::Words;
                const std::string own = whole ? name : name.substr(3);
                add(at, "valor", own), mine(at, "eu." + own, own);
                if (into) into->push_back({own, f, "", at.where(), named, through});
            } else if (p.starts_with("v.")) add(at, "variavel", name); else if (p.starts_with("item.")) add(at, "item", name); else if (p.starts_with("nome.")) add(at, "nome", name);
            else if (p != "dinheiro" && !p.starts_with("heroi.") && p.find_first_not_of("0123456789") != p.npos) add(at, "lugar", p);
        }
    }
    void point(const EventUse& at, const F& f, const Value& v, const std::string& scene) {
        static const std::map<F::Points, const char*> Kinds{{F::Switch, "chave"}, {F::Variable, "variavel"}, {F::Item, "item"}, {F::Hero, "heroi"}, {F::Battle, "batalha"}, {F::Event, "evento"}, {F::SceneFile, "cena"}, {F::MapFile, "mapa"}, {F::OfPiece, "peca"}, {F::Spot, "peca"}, {F::ScreenName, "tela"}, {F::Sound, "som"}, {F::Picture, "imagem"}};
        if (f.points == F::Amount) { if (const auto* t = v.as<std::string>()) add(at, "variavel", *t); return; }
        if (f.points == F::Words) {
            const auto* t = v.as<std::string>();
            if (!t) return;
            inside(at, *t);
            if (!t->starts_with('@') || t->starts_with("@@")) return;
            const std::string key = t->substr(1, t->find('|') - 1);
            add(at, "texto", key);
            for (const Language& l : tales.languages.all) if (const auto text = l.texts.find(key); text != l.texts.end()) {
                EventUse u = at;
                u.file = "idiomas/" + l.code + std::string(Language::Ending), u.page = key, u.line = 0, u.what = text->second;
                inside(u, text->second);
            }
            return;
        }
        if (const auto kind = Kinds.find(f.points); kind != Kinds.end()) for (const std::string& n : names(v)) {
            if (n == Story::Me ? f.points == F::OfPiece || f.points == F::Spot : f.points == F::Switch && n.starts_with("eu.")) mine(at, n);
            if (!n.empty() && n != Story::Me && n != Story::Player) { add(at, kind->second, n); out.back().scene = f.points == F::Spot ? scene_for(scene, scenes) : ""; }
        }
    }
    void field(const EventUse& at, const F& f, const Value& v, const std::string& scene, bool test) {  // um valor escrito: o da peça, ou o que ele aponta
        const std::string own = test ? "" : own_value(f, v);
        if (own.empty()) return point(at, f, v, scene);
        add(at, "valor", own), mine(at, "eu." + own, own);
        if (into) into->push_back({own, f, scene, at.where()});
    }
    void lines(const EventLines& all, EventUse at) {
        for (const EventLine& l : all) {
            const EventCommand* c = event_command(l.name);
            if (!c) continue;
            at.line = l.line, at.command = l.name, at.what = l.write();
            for (const auto* rules : {&c->rules, c->conditions ? &event_conditions() : nullptr}) if (rules) for (const F& f : *rules) if (const auto v = l.with.find(f.name); v != l.with.end()) field(at, f, v->second, l.with.contains("cena") ? only(l.with, "cena") : only(l.with, "mapa"), c->test);
        }
    }
    void read(const std::string& name, const EventFile& e) {  // uma vez só
        if (!needs.try_emplace(name).second) return;
        EventUse at{"", "", Tales::file_of(name), "", "", 0, ""};
        into = &needs[name], reading = &name;
        for (const F& f : event_head()) if (const auto v = e.fields.find(f.name); v != e.fields.end()) {
            const auto place = e.places.find(f.name);
            at.line = place == e.places.end() ? 0 : place->second, at.what = f.name + " = " + v->second.write(), at.command = f.name;
            field(at, f, v->second, "", false);
        }
        for (const EventPage& p : e.pages) {
            at.page = p.name;
            for (const auto& [f, v] : p.fields) {
                const auto place = p.places.find(f);
                at.line = place == p.places.end() ? p.line : place->second, at.what = f + " = " + v.write(), at.command = f;
                for (const F& c : event_conditions()) if (c.name == f) point(at, c, v, "");
                if (f == "imagem.arquivo" || f == "quadros.arquivo") add(at, "imagem", only(p.fields, f));
            }
            lines(p.lines, at);
            for (const EventLine& l : p.lines) if (l.name == "chamar") calls[name].insert(only(l.with, "evento"));
        }
        into = nullptr, reading = nullptr;
    }
};
}  // namespace
bool Tales::needs_piece(const std::string& event) const {
    const std::map<std::string, Scene> none;
    Reading r{*this, none};
    std::set<std::string> seen;
    return r.speaks(event, seen) != nullptr;
}
std::vector<EventUse> Tales::uses(const std::map<std::string, Scene>& scenes, Flaws& wrong) const {
    Reading r{*this, scenes};
    std::vector<EventUse>& out = r.out;
    const auto at_state = [&](const std::string& key) { const auto i = state.places.find(key); return i == state.places.end() ? 0 : i->second; };
    const std::string home = std::string("eventos/") + StateFile::Name;
    for (const F& f : StateFile::rules()) if (const auto v = state.fields.find(f.name); v != state.fields.end()) {
        const EventUse at{"", "", home, "", f.name + " = " + v->second.write(), at_state(f.name), f.name};
        if (f.name == "regras" || f.name == "batalha") r.add(at, "script", state.text(f.name)); else r.point(at, f, v->second, "");
    }
    for (const auto& [name, e] : events) r.read(name, e);
    for (const std::string& file : files(*this, "cenas", ".cena.toml")) {
        const auto s = scenes.find(file);
        if (s == scenes.end()) continue;                    // a que não abre, `check` diz
        std::map<std::string, std::pair<int, std::string>> at;  // onde está cada campo de cada peça. O que vem de uma peça pronta não tem linha aqui
        std::istringstream text(slurp(*this, file));
        std::string line, piece;
        for (int n = 1; std::getline(text, line); n++) {
            line.erase(0, std::min(line.find_first_not_of(" \t"), line.size()));
            if (line.starts_with("[")) piece = line.substr(1, line.find(']') - 1); else if (line.starts_with("evento.nome") || line.starts_with(OwnPart)) at.try_emplace(piece + "|" + line.substr(0, line.find_first_of(" \t=")), n, line);
        }
        const auto one = [&](const std::string& id, const Piece& p) {
            const std::string name = p.text("evento.nome");
            if (name.empty()) return;
            const auto [line_of_it, what] = at[id + "|evento.nome"];
            out.push_back({"evento", name, file, id, what, line_of_it, "evento.nome", file});
            std::vector<Need> all;
            std::set<std::string> seen, lacks;
            int nested = 0;
            r.reach(name, all, seen), r.into = &all;        // um valor que é um texto, ou um evento, pode pedir outros
            for (size_t i = 0; i < all.size(); i++) {
                const Need need = all[i];
                const std::string field = std::string(OwnPart) + need.name;
                if (need.through.contains(need.name)) { wrong.push_back({id, field, "o texto dela dá a volta: " + need.from + " usa {eu." + need.name + "} de novo", at[id + "|" + field].first, file}); continue; }
                if (!need.through.empty() && ++nested > Story::MostPlaces) { wrong.push_back({id, field, "há valores demais um dentro do outro: cabem " + std::to_string(Story::MostPlaces), at[id + "|" + field].first, file}); break; }
                r.through = need.through, r.through.insert(need.name);
                const Value* v = p.find(field);
                if (!v) { if (lacks.insert(need.name).second) wrong.push_back({id, field, "falta, e quem o usa é " + need.from, line_of_it, file}); continue; }
                const auto& [n, written] = at[id + "|" + field];
                if (const std::string bad = event_misfit(need.field, *v); !bad.empty()) { wrong.push_back({id, field, bad + " (em " + need.from + ")", n, file}); continue; }
                const EventUse place{"", "", file, id, written, n, field, ""};
                const std::string there = need.scene.starts_with("eu.") ? p.text(std::string(OwnPart) + need.scene.substr(3)) : need.scene;
                r.point(place, need.field, *v, scene_for(there, scenes).empty() ? file : there);
                if (need.named) r.add(place, "nome", *v->as<std::string>());
                if (need.field.points == F::Event) r.reach(*v->as<std::string>(), all, seen);
            }
            r.into = nullptr, r.through.clear();
        };
        one("cena", s->second.self);
        for (const auto& [id, p] : s->second.pieces) one(id, p);
    }
    if (const std::string event = state.text("encontro"); !event.empty()) for (const std::string& file : files(*this, "", ".mapa.toml")) {  // no evento do encontro, eu.encontro é cada nome das regiões
        Flaws none;
        const auto map = TileMap::load((fs::path(folder) / file).string(), none);
        if (!map) continue;
        std::vector<Need> all;
        std::set<std::string> seen;
        r.reach(event, all, seen);
        for (const auto& [number, zone] : map->zones) for (const std::string& name : zone.encounters) for (const Need& need : all) if (need.name == "encontro") {
            const EventUse place{"", "", file, "regiao " + std::to_string(number), "encontros = " + Value(zone.encounters).write(), 0, "encontros", ""};
            if (const std::string bad = event_misfit(need.field, Value(name)); !bad.empty()) { wrong.push_back({place.page, "encontros", name + ": " + bad + " (em " + need.from + ")", 0, file}); continue; }
            r.point(place, need.field, Value(name), "");
            if (need.named) r.add(place, "nome", name);
        }
    }
    std::set<std::string> owned;                            // os que uma peça tem, na cena ou porque um script lho deu: o script começa por ela
    for (const EventUse& u : out) if (u.command == "evento.nome") owned.insert(u.name);
    Notes nobody;                                           // só para perguntar que funções há
    Match match(1);
    Story story(*this, match, nobody);
    const auto functions = story_functions(story, *this, {});
    for (const std::string& file : files(*this, "", ".lua")) {
        std::istringstream text(slurp(*this, file));
        std::string line;
        for (int n = 1; std::getline(text, line); n++) {
            if (line.find("evento.nome") < line.find("--")) for (const auto& [name, e] : events) for (const char* mark : {"\"", "'"}) if (line.find(mark + name + mark) != line.npos) owned.insert(name);
            for (const auto& [function, kind] : functions) if (const std::string& call = function.name; !kind.empty()) for (size_t i = line.find(call); i != line.npos; i = line.find(call, i + 1)) {
                size_t k = i + call.size();
                if ((i && (std::isalnum(uint8_t(line[i - 1])) || line[i - 1] == '_' || line[i - 1] == '.')) || line.find("--") < i) continue;
                while (k < line.size() && (line[k] == ' ' || line[k] == '(' || line[k] == '{')) k++;
                if (k >= line.size() || k == i + call.size() || (line[k] != '"' && line[k] != '\'')) continue;
                if (const size_t end = line.find(line[k], k + 1); end != line.npos && line.find("..", end) != end + 1 && line.find("..", end) != end + 2) out.push_back({kind, line.substr(k + 1, end - k - 1), file, "", line.substr(line.find_first_not_of(" \t")), n, call});
            }
        }
    }
    for (const std::string& file : files(*this, "testes", EventTests::Ending)) {
        Flaws none;
        const auto tests = EventTests::read(slurp(*this, file), none);
        if (tests) for (const auto& c : tests->cases) r.lines(c.lines, {"", "", file, c.name, "", 0, ""});
    }
    // Estes o começam sem peça. No `encontro`, o jogo lhe dá o valor de mesmo nome.
    for (const EventUse& u : out) if (u.kind == "evento" && (u.file == home || (u.file.ends_with(".lua") && !owned.contains(u.name)))) {
        std::set<std::string> seen;
        if (const auto* own = r.speaks(u.name, seen, u.command == "encontro" ? "encontro" : "")) wrong.push_back({u.page, u.command, "o evento " + u.name + " usa " + own->how + ", que é de uma peça, e aqui não há uma: " + own->from, u.line, u.file});
    }
    return std::move(out);
}

// ---- a conferência ----
Flaws Tales::check() const {
    Flaws out;
    const auto scenes = whole_scenes(*this, out);
    std::map<std::string, std::set<std::string>> with;      // em que cenas está cada evento
    std::set<std::string> called;
    std::string scripts;
    for (const std::string& file : files(*this, "", ".lua")) {
        std::string why;
        if (const auto text = text_of(*this, file, why, MostScript)) scripts += *text; else out.push_back({"", "", why, 0, file});
    }
    const auto all = uses(scenes, out);
    for (const EventUse& u : all) if (u.kind == "evento") { if (u.scene.empty()) called.insert(u.name); else with[u.name].insert(u.scene); }
    const auto wrong = [&](const EventUse& u, const std::string& what) { out.push_back({u.page, u.command, what, u.line, u.file}); };
    const auto some = [](auto list) { std::string o; size_t n = 0; for (const auto& s : list) { if (n++ == 8) { o += " e mais"; break; } o += (o.empty() ? "" : ", ") + s; } return o.empty() ? std::string() : "; há " + o; };
    const auto keys = [](const auto& map) { std::vector<std::string> o; for (const auto& [k, v] : map) o.push_back(k); return o; };
    const auto cards_of = [&](const std::string& type) { const auto t = cards.cards.find(type); return t == cards.cards.end() ? std::vector<std::string>{} : keys(t->second); };
    const auto there = [&](const std::string& file) { std::error_code none; return toml::inside(file) && (at_hand.contains(file) || fs::is_regular_file(fs::path(folder) / file, none)); };
    std::vector<std::string> items;
    for (const std::string& t : item_types()) for (const std::string& i : cards_of(t)) if (std::find(items.begin(), items.end(), i) == items.end()) items.push_back(i); else out.push_back({i, "", "há dois itens com este nome, em tipos diferentes", 0, "fichas/" + t + Cards::CardsFile});
    for (const EventUse& u : all) {
        const std::string& n = u.name;
        if (u.kind == "chave") { if (!n.starts_with("eu.") && !state.switches.contains(n)) wrong(u, "a chave " + n + " não está em eventos/estado.toml"); else if (n.starts_with("eu.") && !toml::good_id(n.substr(3))) wrong(u, "depois de eu. vem um nome de minúsculas sem acento, números, - e _"); }
        else if (u.kind == "variavel") { if (!state.variables.contains(n)) wrong(u, "a variável " + n + " não está em eventos/estado.toml"); }
        else if (u.kind == "item") {
            if (item_type(n).empty()) wrong(u, "não há o item " + n + some(items));
            else if ((u.command == "loja" || u.command == "comprar") && price(n) < 0 && u.what.find("preco=") == u.what.npos) wrong(u, n + " não tem preco na ficha");
        } else if (u.kind == "nome") { if (item_type(n).empty() && !cards.find(hero_type(), n)) wrong(u, "não há item nem herói chamado " + n); }
        else if (u.kind == "heroi") { if (!cards.find(hero_type(), n)) wrong(u, "não há o herói " + n + some(cards_of(hero_type()))); }
        else if (u.kind == "batalha") {
            const std::string type = state.text("batalhas", "grupo");
            if (!cards.find(type, n)) wrong(u, "não há a ficha " + n + " do tipo " + type + some(cards_of(type)));
            if (state.text("batalha").empty()) wrong(u, "não há quem faça a batalha: falta batalha = \"scripts/batalha.lua\" em eventos/estado.toml");
        } else if (u.kind == "evento") { if (std::error_code none; !events.contains(n) && !fs::exists(fs::path(folder) / file_of(n), none)) wrong(u, "não há o evento " + n + some(keys(events))); }
        else if (u.kind == "cena") { if (!there(n)) wrong(u, "não há a cena " + n + some(keys(scenes))); }
        else if (u.kind == "mapa") { if (!there(n)) wrong(u, "não há o mapa " + n + some(files(*this, "", ".mapa.toml"))); }
        else if (u.kind == "tela") { if (n != "opcoes" && !there("telas/" + n + ".tela.toml") && scripts.find("criar_tela(\"" + n + "\"") == scripts.npos && scripts.find("criar_tela \"" + n + "\"") == scripts.npos) wrong(u, "não há a tela " + n); }
        else if (u.kind == "som" || u.kind == "imagem" || u.kind == "script") { if (!there(n)) wrong(u, "não há o arquivo " + n); }
        else if (u.kind == "texto") { if (!languages.has(n)) wrong(u, "não há o texto " + n); }
        else if (u.kind == "lugar") wrong(u, "no texto, não há {" + n + "}: é dinheiro, v.NOME, item.NOME, nome.NOME, eu.NOME ou heroi.1");
        else if (u.kind == "peca") {                        // na cena dita; senão, nas do evento; e o que outro chama pode estar em qualquer uma
            std::set<std::string> where;
            const std::string event = u.file.starts_with("eventos/") ? u.file.substr(8, u.file.size() - 8 - EventFile::Ending.size()) : "";
            if (!u.scene.empty()) where = {u.scene}; else if (const auto w = with.find(event); w != with.end() && !called.contains(event)) where = w->second; else for (const auto& [file, s] : scenes) where.insert(file);
            std::string lacks;
            bool found = false;
            for (const std::string& file : where) { const auto s = scenes.find(file); if (s == scenes.end()) continue; if (s->second.pieces.contains(n)) found = true; else lacks = file; }
            if (!lacks.empty() && !(found && u.scene.empty())) wrong(u, "não há a peça " + n + " em " + lacks);
        }
    }
    // O lugar a que `ir` leva, se é parede no mapa, ou na cena, que a linha diz. Só com o lugar não se sabe: um `ir` de antes pode ter trocado o mapa.
    std::map<std::string, std::optional<TileMap>> maps;
    const auto map_of = [&](const std::string& scene) -> std::string {  // o que responde no jogo: o de camera.limite ou, sem ele, o da primeira peça
        const auto s = scenes.find(scene);
        std::string limit, first;
        if (s == scenes.end()) return first;
        for (const auto& [id, p] : s->second.pieces) { if (limit.empty()) limit = p.text("camera.limite"); if (first.empty()) first = p.text("mapa.arquivo"); }
        const auto p = s->second.pieces.find(limit);
        const std::string own = p == s->second.pieces.end() ? "" : p->second.text("mapa.arquivo");
        return own.empty() ? first : own;
    };
    for (const auto& [name, e] : events) for (const EventPage& p : e.pages) for (const EventLine& l : p.lines) {
        const auto cell = l.with.find("lugar");
        const auto* at = l.name != "ir" || cell == l.with.end() ? nullptr : cell->second.as<Value::Numbers>();
        if (!at || at->size() != 2) continue;
        const std::string map = only(l.with, "mapa"), to = only(l.with, "cena"), file = map.empty() ? map_of(to) : map;
        const auto [read, fresh] = maps.try_emplace(file);
        if (Flaws none; fresh && there(file) && (!may || may(file))) if (auto one = TileMap::load((fs::path(folder) / file).string(), none)) read->second = std::move(*one);
        if (read->second && read->second->solid(int((*at)[0]), int((*at)[1]))) out.push_back({p.name, "ir", "lugar: " + cell->second.write() + " é fechado dos quatro lados em " + file, l.line, file_of(name)});
    }
    for (const auto& [name, e] : events) for (size_t i = 0; i < e.pages.size(); i++) {
        const EventPage& p = e.pages[i];
        if (p.trigger() == "sozinho" && !p.lines.empty() && std::none_of(p.lines.begin(), p.lines.end(), [](const EventLine& l) { const EventCommand* c = event_command(l.name); return c && c->changes; })) out.push_back({p.name, "gatilho", "nada aqui muda o jogo, e a página recomeça sem parar: no fim, ligue uma chave que a tire", p.line, file_of(name)});
        if (i && std::none_of(event_conditions().begin(), event_conditions().end(), [&](const F& f) { return p.fields.contains(f.name); })) out.push_back({p.name, "", "serve sempre, e por isso as páginas de cima nunca valem: ponha uma condição, ou passe-a para o começo", p.line, file_of(name)});
    }
    std::stable_sort(out.begin(), out.end(), [](const Flaw& a, const Flaw& b) { return std::tie(a.file, a.line) < std::tie(b.file, b.line); });
    out.erase(std::unique(out.begin(), out.end(), [](const Flaw& a, const Flaw& b) { return a.say() == b.say(); }), out.end());
    return out;
}

// ---- os testes em texto ----
namespace {
bool own_key(const EventLine& l) {                          // se ela usa uma chave própria
    const EventCommand* c = event_command(l.name);
    for (const auto* rules : {c ? &c->rules : nullptr, c && c->conditions ? &event_conditions() : nullptr}) if (rules) for (const F& f : *rules) if (const auto v = l.with.find(f.name); f.points == F::Switch && v != l.with.end()) for (const std::string& n : names(v->second)) if (n.starts_with("eu.")) return true;
    return false;
}
std::string told(const std::vector<std::string>& all) { std::string o; for (const std::string& s : all) o += (o.empty() ? "" : ", ") + Value(s).write(); return o.empty() ? "nada" : o; }
}  // namespace

EventReport run_event_tests(const Tales& tales, const std::string& file, const std::string& text, const std::string& only_these, const std::function<void(const std::string&)>& said) {
    return run_event_tests(tales, file, text, [&](const EventTests::Case& c) { return c.name.find(only_these) != c.name.npos; }, said);
}
EventReport run_event_tests(const Tales& tales, const std::string& file, const std::string& text, const std::function<bool(const EventTests::Case&)>& wanted, const std::function<void(const std::string&)>& said) {
    EventReport report;
    Flaws flaws;
    const auto tests = EventTests::read(text, flaws);
    if (!tests) { for (const Flaw& f : flaws) said("  CAIU  " + f.say()); return {0, 1}; }
    Flaws none;
    const auto scenes = whole_scenes(tales, none);
    for (const EventTests::Case& c : tests->cases) {
        if (!wanted(c)) continue;
        report.ran++;
        Notes notes;
        notes.scenes = scenes;
        Editor editor({}, nullptr, {}, tales.cards);        // de onde as regras de herói leem as fichas
        Match match(1);
        Story story(tales, match, notes);
        std::string wrong, last;                            // a última peça que agiu: são dela o eu. das chaves e os valores
        int line = 0;
        notes.story = &story, story.automatic = false;
        if (const std::string rules = tales.state.text("regras"); !rules.empty()) {
            story.heroes = HeroRules(rules, script_functions(editor), project_files(tales.folder), wrong);
        }
        story.restart(), story.arrive("", {});
        if (!notes.troubles.empty()) wrong = notes.troubles[0];
        std::deque<EventLines> chunks;
        std::deque<Tales::Code> codes;
        for (size_t i = 0; i < c.lines.size() && wrong.empty(); i++) {
            const EventLine& l = c.lines[i];
            line = l.line;
            if (l.name.empty()) continue;
            if (last.empty() && own_key(l)) { wrong = l.name + ": a chave eu. é de uma peça, e nenhuma agiu ainda"; break; }
            if (l.name == "responde") {
                const Value& v = l.with.find("respostas")->second;
                if (const auto* n = v.as<Value::Numbers>()) notes.queue.insert(notes.queue.end(), n->begin(), n->end()); else if (const auto* t = v.as<Value::Texts>()) notes.queue.insert(notes.queue.end(), t->begin(), t->end()); else notes.queue.push_back(v);
            } else if (l.name == "agir") {
                const std::string event = only(l.with, "evento"), piece = l.with.contains("peca") ? only(l.with, "peca") : event;
                if (!tales.events.contains(event)) { wrong = "agir: não há o evento " + event; break; }
                last = piece, notes.mine = notes.own(piece), story.place({{piece, event}}), story.start(piece), wrong = notes.finish();
            } else if (l.name == "espera") {
                Arguments asked = l.with;
                const auto seen = [&](const char* f, const std::vector<std::string>& all, const std::string& wanted) { if (wrong.empty() && l.with.contains(f) && std::find(all.begin(), all.end(), wanted) == all.end()) wrong = "espera: " + std::string(f) + ": não veio " + Value(wanted).write() + "; veio " + told(all); asked.erase(f); };
                seen("fala", notes.said, story.words(only(l.with, "fala"), notes.mine)), seen("tocou", notes.played, only(l.with, "tocou")), seen("tela", notes.opened, only(l.with, "tela")), seen("cena", {notes.scene}, only(l.with, "cena"));
                if (std::string why; wrong.empty() && !story.serves(asked, story.home(last), &why)) wrong = "espera: " + why;
                notes.said.clear(), notes.played.clear(), notes.opened.clear();
            } else {                                        // um comando comum, com o bloco dele
                size_t end = i, deep = 0;
                for (; end < c.lines.size(); end++) { if (const EventCommand* e = event_command(c.lines[end].name); e && e->opens) deep++; else if (c.lines[end].name == "fim") deep--; if (!deep) break; }
                chunks.emplace_back(c.lines.begin() + long(i), c.lines.begin() + long(std::min(end + 1, c.lines.size()))), codes.push_back(Tales::code(file, c.name, chunks.back()));
                if (last.empty() && std::any_of(chunks.back().begin(), chunks.back().end(), own_key)) { wrong = l.name + ": a chave eu. é de uma peça, e nenhuma agiu ainda"; break; }
                story.call(codes.back(), last), wrong = notes.finish(), i = end;
            }
        }
        if (wrong.empty() && !notes.queue.empty()) wrong = "sobrou a resposta " + notes.queue.front().write();
        said((wrong.empty() ? "  ok    " : "  CAIU  ") + c.name);
        if (!wrong.empty()) report.fell++, said("        linha " + std::to_string(line) + ": " + wrong);
    }
    return report;
}
}  // namespace atelie
