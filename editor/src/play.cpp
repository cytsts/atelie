// SPDX-License-Identifier: MIT
#include "atelie/play.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

#include "atelie/save.h"
#include "atelie/solids.h"

namespace atelie {
constexpr size_t MostSaid = 5, LongestSaid = 300;           // os recados que se guardam, e quantos bytes de cada um
constexpr int MostLaps = 100;                               // quantas vezes seguidas os scripts que começam podem pôr outros para começar
constexpr float Degree = 3.14159265358979f / 180;

std::string add_state(Piece& state, const std::string& what) {
    const size_t cut = what.ends_with(".partida.toml") ? what.npos : what.find('=');
    std::string why;
    if (cut == what.npos) {
        std::ifstream in(what, std::ios::binary);
        std::ostringstream all;
        all << in.rdbuf();
        if (!in) return what + ": não consegui ler o arquivo";
        const auto game = read_game(all.str(), why);
        if (!game) return what + ": " + why;
        for (const auto& [field, v] : game->fields) state.fields.insert_or_assign(field, v);
        return "";
    }
    const std::string field = what.substr(0, cut);
    std::string_view rest = std::string_view(what).substr(cut + 1);
    if (!good_field(field)) return field + ": o campo se escreve parte.campo, como heroi.vida";
    const auto v = Value::read(rest, why);
    if (!v) return field + ": " + why;
    if (!rest.empty()) return field + ": sobrou algo depois do valor";
    state.fields.insert_or_assign(field, *v);
    return "";
}

std::string read_place(std::optional<Vec3>& at, const std::string& what) {
    Vec3 found;
    const char *now = what.data(), *const end = now + what.size();
    bool good = true;
    for (int k = 0; k < 3 && good; k++) {
        const auto [next, problem] = std::from_chars(now, end, found[k]);
        good = problem == std::errc() && std::isfinite(found[k]) && (k < 2 ? next != end && *next == ',' : next == end), now = next + (k < 2);
    }
    if (!good) return "o lugar se escreve x,y,z em metros, como 2,0,1.5, ou camera: " + what;
    at = found;
    return "";
}

// O giro de um corpo nos três números de `lugar.giro`: x, depois y, depois z.
static Vec3 degrees_of(Quat q) {
    const Vec3 x = q.rotate({1, 0, 0}), y = q.rotate({0, 1, 0}), z = q.rotate({0, 0, 1});
    const float up = std::clamp(-x.z, -1.f, 1.f);
    if (std::fabs(up) > .99999f) return Vec3{std::atan2(y.x * up, y.y), std::asin(up), 0} * (1 / Degree);  // de pé no eixo y, x e z giram em torno do mesmo
    return Vec3{std::atan2(y.z, z.z), std::asin(up), std::atan2(x.y, x.x)} * (1 / Degree);
}
// O lugar sem a escala; vazio se os eixos entortaram ou se a peça não tem tamanho.
static std::optional<Rigid> rigid_of(const Affine& a) {
    if (!(std::min({length(a.x), length(a.y), length(a.z)}) > 1e-6f)) return std::nullopt;
    const Vec3 x = normalize(a.x), y = normalize(a.y), z = normalize(a.z);
    if (std::max({std::fabs(dot(x, y)), std::fabs(dot(y, z)), std::fabs(dot(z, x))}) > 1e-3f) return std::nullopt;
    return Rigid{from_axes(x, normalize(y - x * dot(x, y))), a.at};
}
static bool same_size(const Affine& a, const Affine& b) { return std::max({std::fabs(length(a.x) - length(b.x)), std::fabs(length(a.y) - length(b.y)), std::fabs(length(a.z) - length(b.z))}) < 1e-4f; }
static bool same(const Affine& a, const Affine& b) { return !memcmp(&a, &b, sizeof a); }

struct Play::Inner {
    std::string file, wrong;
    Library library;
    std::optional<Editor> editor;                           // a cópia, mudada pelos mesmos comandos; sem desfazer, que num jogo só encheria a memória
    Scene whole;
    Read read;
    std::vector<ScriptFunction> offered;
    ScriptFiles files;                                      // o que `incluir` e `ler_texto` leem, da pasta do projeto, como no jogador
    struct Running { std::string path; std::unique_ptr<Script> script; };
    std::map<std::string, Running> scripts;                 // pela peça que o traz; "cena" é o da cena inteira
    std::deque<std::string> said;
    std::string newest;                                     // o último script que começou, para dizer qual não para de começar
    bool dirty = true;                                      // um script mudou a cena desde a última conferência
    double owed = 0;
    long ticks = 0;

    // O que a física conhece. O parado entra por `Solids`, e é refeito só quando a forma de alguém muda; o solto tem um corpo daqui.
    struct Stand { std::string form; Affine at; Rigid body; };
    struct Loose { std::string form; Body body; Affine at; };
    std::optional<World> world;
    std::optional<Solids> solids;
    std::map<std::string, Stand> still;
    std::map<std::string, Loose> loose;
    std::map<std::string, Affine> moved_to;                 // onde está agora o parado que um script levou de onde nasceu
    Flaws missing, rough, solid_flaws;

    explicit Inner(Library shelf) : library(std::move(shelf)) {}

    bool stop(std::string why) { if (wrong.empty()) wrong = std::move(why); return false; }
    std::string run(const char* command, const Arguments& with) { const Answer a = editor->run(command, with); return a.ok ? "" : a.said; }

    std::string begin(const PlayFrom& from) {
        const auto hero_name = editor->scene().self.find("jogo.heroi");
        const std::string hero = editor->scene().self.text("jogo.heroi");
        if (hero_name) {
            const auto h = editor->scene().pieces.find(hero);
            if (h == editor->scene().pieces.end() || hero.find('/') != hero.npos) return "jogo.heroi: não há nesta cena a peça " + hero_name->write();
            if (!h->second.parent.empty()) return "jogo.heroi: " + hero + " está dentro de outra peça, e tem de estar solta na cena";
        }
        for (const auto& [field, v] : from.state.fields) {
            std::string why;
            if (!field.starts_with("lugar.")) why = run("mudar", {{"peca", "cena"}, {"campo", field}, {"valor", v}});
            else if (field == "lugar.em" && from.at) continue;  // o lugar pedido vale mais que o da partida
            else if (hero.empty()) continue;                // sem herói, não há quem pôr no lugar
            else why = run("mudar", {{"peca", hero}, {"campo", field}, {"valor", v}});
            if (!why.empty()) return "o estado pedido não serve: " + why;
        }
        if (from.at) {
            const Value at = editor->scene().flat ? Value(Vec2{from.at->x, from.at->y}) : Value(*from.at);
            std::string why = run("mudar", {{"peca", "cena"}, {"campo", "jogo.em"}, {"valor", at}});
            if (why.empty() && !hero.empty()) why = run("mover", {{"peca", hero}, {"em", at}});
            if (!why.empty()) return "o lugar pedido não serve: " + why;
        }
        offered = script_functions(*editor, [this](const std::string& line) {
            std::string kept = line.substr(0, LongestSaid);
            if (line.size() > LongestSaid) while (!kept.empty() && (uint8_t(line[kept.size()]) & 0xC0) == 0x80) kept.pop_back();  // não corta uma letra ao meio
            said.push_back(std::move(kept));
            if (said.size() > MostSaid) said.pop_front();
        });
        files = [inside = project_files(library.path(".")), root = library.path(""), forbids = library.forbids](const std::string& name, std::string& why) -> std::optional<std::string> {
            if (const std::string wrong = forbids ? forbids(root + name) : ""; !wrong.empty()) return why = wrong, std::nullopt;
            return inside(name, why);
        };
        std::set<std::string> commands;
        for (const Command& c : editor->commands()) commands.insert(c.name);
        for (ScriptFunction& f : offered) if (commands.contains(f.name)) f.run = [this, run = std::move(f.run)](const Arguments& with) { return dirty = true, run(with); };
        if (!editor->scene().flat) world.emplace(Vec3{0, 0, -9.81f}, 65536u, 1);
        settle();
        return wrong;
    }

    // Depois que os scripts mexeram: a cena inteira de novo, os scripts de quem entrou ou saiu, e os corpos no lugar.
    bool settle() {
        for (int lap = 0; dirty && wrong.empty(); lap++) {
            if (lap == MostLaps) return stop(newest + ": não para de começar. Em " + std::to_string(MostLaps) + " voltas seguidas, o comeco de um script sempre pôs outro para começar");
            dirty = false, missing.clear();
            whole = library.whole(editor->scene(), file, missing);
            if (!enlist()) return false;                    // o `comeco` de um script novo pode mudar a cena outra vez
            if (world && !dirty) place_bodies();
        }
        return wrong.empty();
    }
    // Outro script, neste mesmo passo, pode ter apagado a peça: a cena inteira só se refaz no fim dele.
    bool gone(const std::string& id) {
        if (!dirty || id == "cena") return false;
        return id.find('/') == id.npos ? !editor->scene().pieces.contains(id) : !library.original(editor->scene(), id);
    }
    bool enlist() {
        std::erase_if(scripts, [&](const auto& s) {         // a peça saiu, ou o script dela agora é outro
            const auto p = whole.pieces.find(s.first);
            return s.first == "cena" ? whole.self.text("script.arquivo") != s.second.path : p == whole.pieces.end() || p->second.text("script.arquivo") != s.second.path;
        });
        std::vector<std::pair<std::string, std::string>> fresh;
        const auto look = [&](const std::string& id, const Piece& p) { if (std::string path = p.text("script.arquivo"); !path.empty() && !scripts.contains(id)) fresh.emplace_back(id, std::move(path)); };
        look("cena", whole.self);
        for (const auto& [id, p] : whole.pieces) look(id, p);
        if (scripts.size() + fresh.size() > MostScripts) return stop("passou de " + std::to_string(MostScripts) + " peças com script");
        for (const auto& [id, path] : fresh) {
            if (path.starts_with('/') || path.find("..") != path.npos) return stop(id + ", script.arquivo: é o caminho a partir da pasta do projeto, sem .. nem barra no começo");
            auto& s = (scripts[id] = {path, lua_script(offered, {}, files)}).script;
            newest = path;
            if (const std::string wrong = library.forbids ? library.forbids(library.path(path)) : ""; !wrong.empty()) return stop(id + ", script.arquivo: " + path + ": " + wrong);
            if (!s->open(library.path(path))) return stop(s->error()->say());
        }
        for (const auto& [id, path] : fresh) {
            if (gone(id)) { scripts.erase(id); continue; }
            if (auto& s = scripts.at(id).script; !s->send(Script::Start, {Value(id)})) return stop(s->error()->say());
        }
        return true;
    }
    bool tell(const std::string& event, const std::vector<Value>& with) {
        for (auto& [id, s] : scripts) if (!gone(id) && !s.script->send(event, with)) return stop(s.script->error()->say());
        return settle();
    }

    // ---- a física ----
    void place_bodies() {
        rough.clear();
        std::map<std::string, Stand> now;
        std::set<std::string> falling;
        Scene stands = whole;                               // o que fica parado: sem os soltos, e sem o que eles carregam
        for (const auto& [id, p] : whole.pieces) {
            if (!p.yes("corpo.solto")) continue;
            if (!p.parent.empty() || !p.find("colisao.medida")) rough.push_back({id, "corpo.solto", "só cai a peça solta na cena e com colisao.medida"});
            else falling.insert(id);
        }
        for (const auto& [id, p] : whole.pieces) {
            const std::string model = p.text("malha.arquivo"), form = p.text("colisao.forma");
            if (model.empty() && form.empty() && !p.find("colisao.medida")) continue;
            bool carried = false;
            size_t left = whole.pieces.size();
            for (auto i = whole.pieces.find(id); i != whole.pieces.end() && left-- && !carried; i = whole.pieces.find(i->second.parent)) carried = falling.contains(i->first);
            if (carried) { stands.pieces.at(id).fields.insert_or_assign("colisao.forma", "nenhuma"); continue; }
            const Value* size = p.find("colisao.medida");
            now[id] = {model + "|" + form + "|" + (size ? size->write() : ""), whole.place(id), {}};
        }
        // Quem só andou ou girou é levado; se entrou, saiu ou mudou de forma alguém, os parados se fazem de novo.
        bool rebuild = !solids || now.size() != still.size();
        for (auto i = now.begin(), j = still.begin(); i != now.end() && !rebuild; ++i, ++j) {
            rebuild = i->first != j->first || i->second.form != j->second.form;
            if (!rebuild && !same(i->second.at, j->second.at)) rebuild = !same_size(i->second.at, j->second.at) || !rigid_of(i->second.at) || !rigid_of(j->second.at);
        }
        if (rebuild) {
            if (solids) for (const auto& [id, b] : solids->bodies) world->remove(b);
            Flaws wrong_solids;
            solids.emplace(*world, stands, read ? read : Read([](const std::string&, std::string& why) { return why = "ninguém disse como abrir modelo", std::nullopt; }), wrong_solids);
            solid_flaws = std::move(wrong_solids);
            for (auto& [id, s] : now) if (const auto b = solids->bodies.find(id); b != solids->bodies.end()) s.body = world->place(b->second);
            still = std::move(now);
        } else for (auto& [id, s] : now) {
            Stand& was = still.at(id);
            const auto b = solids->bodies.find(id);
            if (same(s.at, was_at(id, was)) || b == solids->bodies.end()) continue;
            moved_to[id] = s.at;
            Rigid to = *rigid_of(s.at) * inverse(*rigid_of(was.at)) * was.body;  // sempre a partir de onde nasceu: o erro de arredondar não se soma
            to.r = normalize(to.r), world->place(b->second, to);
        }
        if (rebuild) moved_to.clear();
        drop(falling);
        rough.insert(rough.end(), solid_flaws.begin(), solid_flaws.end());
    }
    const Affine& was_at(const std::string& id, const Stand& was) const { const auto i = moved_to.find(id); return i == moved_to.end() ? was.at : i->second; }

    void drop(const std::set<std::string>& falling) {
        std::erase_if(loose, [&](const auto& l) { return !falling.contains(l.first) && (world->remove(l.second.body), true); });
        for (const std::string& id : falling) {
            const Piece& p = whole.pieces.at(id);
            const Affine at = whole.place(id);
            const Value* mass = p.find("corpo.massa");
            const std::string form = p.find("colisao.medida")->write() + "|" + (mass ? mass->write() : "");
            const auto known = loose.find(id);
            const auto where = rigid_of(at);
            if (known != loose.end() && known->second.form == form && same_size(known->second.at, at)) {
                if (where && !same(known->second.at, at)) world->place(known->second.body, *where), known->second.at = at;  // um script a pôs noutro lugar
                continue;
            }
            if (known != loose.end()) world->remove(known->second.body), loose.erase(known);
            const auto* n = p.find("colisao.medida")->as<Value::Numbers>();
            try {
                if (!n || n->size() != 3 || !where) throw std::invalid_argument("a medida são três números maiores que zero, e a escala não pode ser zero");
                const Shape box = Shape::box({float((*n)[0]) * length(at.x), float((*n)[1]) * length(at.y), float((*n)[2]) * length(at.z)});
                loose[id] = {form, world->add(box, {.at = *where, .motion = Motion::Free, .mass = std::max(0.f, float(p.number("corpo.massa")))}), at};
            } catch (const std::exception& e) { rough.push_back({id, "corpo.solto", e.what()}); }
        }
    }
    void fall() {
        world->step(float(Tick));
        for (auto& [id, l] : loose) {
            if (!l.body || world->resting(l.body)) continue;
            const Rigid at = world->place(l.body);
            const std::string why = run("mover", {{"peca", id}, {"em", Value(at.t)}});
            if (!why.empty() || !run("girar", {{"peca", id}, {"giro", Value(degrees_of(at.r))}}).empty()) { world->remove(l.body), l.body = {}; continue; }  // caiu para além do que uma cena alcança
            whole.pieces.at(id) = editor->scene().pieces.at(id), l.at = whole.place(id);
        }
    }

    bool tick() {
        ticks++;
        if (!tell(Script::Step, {Value(Tick)})) return false;
        if (world) fall();
        return true;
    }
};

Play::Play() = default;
Play::~Play() = default;

std::unique_ptr<Play> Play::start(const Scene& scene, const std::string& folder, const std::string& file, const PlayFrom& from, std::string& why, Read read) {
    return start(Editor(scene), folder, file, from, why, std::move(read));
}
std::unique_ptr<Play> Play::start(const Editor& editor, const std::string& folder, const std::string& file, const PlayFrom& from, std::string& why, Read read) {
    why.clear();
    const Scene& scene = editor.scene();
    std::unique_ptr<Play> play(new Play);
    play->inner = std::make_unique<Inner>(editor.shelf() ? *editor.shelf() : Library(folder));
    Inner& in = *play->inner;
    in.read = std::move(read), in.file = from.scene.empty() ? file : from.scene;
    if (!file.empty()) in.library.put(file, scene);         // vale a que está aberta, com o que ainda não se gravou
    const Scene* first = from.scene.empty() ? &scene : in.library.find(from.scene, why);
    if (!first) return nullptr;
    in.editor.emplace(editor.twin(*first, &in.library, in.file)), in.editor->keep = 0, in.editor->counted = 0;
    Guard guard = in.editor->watch({});
    guard.after = [theirs = std::move(guard.after)](const Change& c) {  // parar joga a cópia fora, e um arquivo posto na pasta ficaria
        std::string wrong = theirs ? theirs(c) : "";
        return wrong.empty() && c.went_outside() ? std::string("durante o jogo não se põe arquivo na pasta do projeto") : wrong;
    };
    in.editor->watch(std::move(guard));
    try { why = in.begin(from); } catch (const std::exception& e) { why = e.what(); }
    return why.empty() ? std::move(play) : nullptr;
}
bool Play::update(float seconds) {
    Inner& in = *inner;
    in.owed = std::min(in.owed + std::max(0., double(seconds)), MostTicks * Tick);
    try { while (in.wrong.empty() && in.owed >= Tick - 1e-9) in.owed -= Tick, in.tick(); } catch (const std::exception& e) { in.stop(e.what()); }
    return in.wrong.empty();
}
bool Play::send(const std::string& event, const std::vector<Value>& with) {
    if (!inner->wrong.empty()) return false;
    try { return inner->tell(event, with); } catch (const std::exception& e) { return inner->stop(e.what()); }
}
const std::string& Play::error() const { return inner->wrong; }
const Scene& Play::scene() const { return inner->editor->scene(); }
const Cards& Play::cards() const { return inner->editor->cards(); }
const Scene& Play::shown() const { return inner->whole; }
Flaws Play::flaws() const { Flaws all = inner->missing; all.insert(all.end(), inner->rough.begin(), inner->rough.end()); return all; }
std::string Play::hero() const { const std::string id = scene().self.text("jogo.heroi"); return scene().pieces.contains(id) ? id : ""; }
const std::deque<std::string>& Play::said() const { return inner->said; }
long Play::ticks() const { return inner->ticks; }
}  // namespace atelie
