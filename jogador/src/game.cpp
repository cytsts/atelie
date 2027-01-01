// SPDX-License-Identifier: MIT
#include "atelie/game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

#include "atelie/frames_file.h"
#include "atelie/image.h"

namespace atelie {
// Os campos que o jogo entende, com os limites. `list`: quantos números tem a lista, se for uma. Campo destas partes que não está aqui é engano.
struct Field { Rule rule; size_t list = 0; };
static const std::vector<Field>& fields() {
    static const std::vector<Field> all = {
        {{"imagem.arquivo", "a imagem, a partir da pasta do projeto", Rule::Text, 0, 1000}},
        {{"imagem.pedaco", "o pedaço da folha: [x, y, largura, altura]", Rule::Any, 0, 65536}, 4},
        {{"imagem.tamanho", "[largura, altura] na cena; sem ele, o do pedaço", Rule::Any, 0, 1e6}, 2},
        {{"imagem.apoio", "o ponto da imagem que fica no lugar da peça: [0, 0] é o canto de cima à esquerda, [0.5, 1] o meio do pé", Rule::Any, -100, 100}, 2},
        {{"imagem.camada", "o número da peça que é a camada", Rule::Text, 0, 80}},
        {{"imagem.ordem", "dentro da camada, a maior fica na frente", Rule::Number}},
        {{"imagem.opacidade", "de 0 a 1", Rule::Number, 0, 1}},
        {{"imagem.espelhada", "vira para o outro lado", Rule::Yes}},
        {{"imagem.visivel", "aparece", Rule::Yes}},
        {{"imagem.lisa", "alisada ao crescer; sem isto, é pixel art", Rule::Yes}},
        {{"imagem.repete", "repete-se para os lados, na tela inteira", Rule::Yes}},
        {{"quadros.arquivo", "a folha de quadros, a partir da pasta do projeto", Rule::Text, 0, 1000}},
        {{"quadros.toca", "o nome da animação", Rule::Text, 0, 80}},
        {{"mapa.arquivo", "o mapa de azulejos, a partir da pasta do projeto", Rule::Text, 0, 1000}},
        {{"script.arquivo", "o script da peça, a partir da pasta do projeto", Rule::Text, 0, 1000}},
        {{"camera.segue", "o número da peça que ela segue", Rule::Text, 0, 200}},
        {{"camera.desvio", "[x, y] a mais, a partir de quem ela segue", Rule::Any}, 2},
        {{"camera.altura", "quantos pontos da cena cabem na altura da tela", Rule::Number, 1, 1e6}},
        {{"camera.limite", "o número da peça com o mapa de que ela não sai", Rule::Text, 0, 200}},
        {{"camada.ordem", "a maior fica na frente; a da cena é 0", Rule::Whole, -1e6, 1e6}},
        {{"camada.paralaxe", "quanto da câmera ela acompanha, em [x, y]: 1 é o mundo, 0 fica presa na tela", Rule::Any, -100, 100}, 2},
        {{"camada.opacidade", "de 0 a 1", Rule::Number, 0, 1}},
        {{"camada.visivel", "aparece", Rule::Yes}},
    };
    return all;
}
static bool has_part(const Piece& p, std::string_view part) { const auto i = p.fields.lower_bound(part); return i != p.fields.end() && i->first.starts_with(part); }
static Vec2 flat(Vec3 v) { return {v.x, v.y}; }

Game::Game(std::vector<std::unique_ptr<Module>> m) : parts(std::move(m)) { for (const char* name : Inputs) inputs[name]; }
Game::~Game() = default;

void Game::trouble(const std::string& what) { if (std::find(troubles.begin(), troubles.end(), what) == troubles.end()) troubles.push_back(what); }

// ---- abrir ----
bool Game::open(const std::string& where, std::string& why) {
    folder = where;
    Flaws flaws;
    auto read = Project::load(folder, flaws);
    if (!read) { for (const Flaw& f : flaws) why += (why.empty() ? "projeto.toml: " : "\nprojeto.toml: ") + f.say(); return false; }
    project = std::move(*read);
    if (enter(project.scene)) return true;
    for (const std::string& t : troubles) why += (why.empty() ? "" : "\n") + t;
    return false;
}
bool Game::enter(const std::string& scene) {
    Flaws flaws;
    auto read = Scene::load(path(scene), flaws);
    for (const Flaw& f : flaws) trouble(scene + ": " + f.say());
    if (read && !read->flat) trouble(scene + ": esta cena é 3D, e o jogador só roda as 2D"), read.reset();
    if (!read) return false;
    brains.clear(), bodies.clear(), offered.clear(), live.reset();  // os scripts usam o editor: saem antes dele
    file = scene, library = std::make_unique<Library>(folder), live = std::make_unique<Editor>(std::move(*read), library.get(), file);
    for (const Field& f : fields()) live->teach(f.rule);
    sprites = Sprites(), offered = functions();
    check(look());
    lay_floors(look());
    for (const auto& part : parts) part->open(*this);
    refresh(), animate(0), live->forget();
    return true;
}
// Os enganos que dá para ver sem rodar: campo que não existe, valor fora do limite e arquivo que falta.
void Game::check(const Scene& s) {
    const auto one = [&](const std::string& id, const Piece& p) {
        for (const auto& [name, value] : p.fields) {
            const auto known = std::find_if(fields().begin(), fields().end(), [&](const Field& f) { return f.rule.name == name; });
            const std::string part = name.substr(0, name.find('.') + 1), at = file + ": " + id + ", " + name + ": ";
            if (known == fields().end()) {
                if (std::any_of(fields().begin(), fields().end(), [&](const Field& f) { return f.rule.name.starts_with(part); })) trouble(at + "o jogo não conhece este campo");
                continue;
            }
            if (const std::string wrong = fits(known->rule, value); !wrong.empty()) trouble(at + wrong);
            else if (known->list) numbers(id, p, name, {});
        }
        if (const std::string f = p.text("imagem.arquivo"); !f.empty()) picture(f, p.yes("imagem.lisa") ? Filter::Linear : Filter::Point);
        if (const std::string f = p.text("quadros.arquivo"); !f.empty()) sheet(f);
    };
    one("cena", s.self);
    for (const auto& [id, p] : s.pieces) one(id, p);
}
std::vector<double> Game::numbers(const std::string& id, const Piece& p, std::string_view field, std::vector<double> otherwise) {
    const Value* v = p.find(field);
    if (!v) return otherwise;
    const auto known = std::find_if(fields().begin(), fields().end(), [&](const Field& f) { return f.rule.name == field; });
    if (const auto* list = v->as<Value::Numbers>(); list && list->size() == known->list) return *list;
    trouble(file + ": " + id + ", " + std::string(field) + ": é uma lista de " + std::to_string(known->list) + " números");
    return otherwise;
}
int Game::picture(const std::string& name, Filter filter) {
    for (size_t i = 0; i < pictures.size(); i++) if (pictures[i].file == name && pictures[i].filter == filter) return int(i);
    const auto bytes = load_file(path(name));
    const Pixels size = bytes.empty() ? Pixels{} : image_size(bytes.data(), bytes.size());
    if (!size.width) trouble(name + ": não consegui abrir a imagem");
    pictures.push_back({name, filter, size.width, size.height});
    return int(pictures.size()) - 1;
}
const FrameSheet* Game::sheet(const std::string& name) {
    if (const auto i = sheets.find(name); i != sheets.end()) return i->second.get();
    Flaws flaws;
    auto read = load_frames(path(name), flaws);
    for (const Flaw& f : flaws) trouble(name + ": " + f.say());
    if (read && read->clips.empty()) trouble(name + ": não há nenhuma animação"), read.reset();
    if (read) picture(read->image, Filter::Point);
    return (sheets[name] = read ? std::make_unique<FrameSheet>(std::move(*read)) : nullptr).get();
}
const TileMap* Game::map(const std::string& name) {
    if (const auto i = maps.find(name); i != maps.end()) return i->second.get();
    Flaws flaws;
    auto read = TileMap::load(path(name), flaws);
    for (const Flaw& f : flaws) trouble(name + ": " + f.say());
    if (read) picture(read->tiles.file, Filter::Point);
    return (maps[name] = read ? std::make_unique<TileMap>(std::move(*read)) : nullptr).get();
}

// ---- o que os scripts ganham ----
std::vector<ScriptFunction> Game::functions() {
    std::vector<ScriptFunction> ours;
    const auto word = [](const Arguments& with, const char* name) { return *with.find(name)->second.as<std::string>(); };
    const auto number = [](const Arguments& with, const char* name) { return *with.find(name)->second.as<double>(); };
    const Rule input{"nome", "esquerda, direita, cima, baixo, pular, agir ou voltar", Rule::Text, 0, 40};
    const auto ask = [this, word](auto gives) {
        return [this, word, gives](const Arguments& with) {
            const auto i = inputs.find(word(with, "nome"));
            return i == inputs.end() ? ScriptReply{std::nullopt, "não há a ação " + word(with, "nome")} : ScriptReply{gives(i->second), ""};
        };
    };
    ours.push_back({"acao", "Diz quanto uma ação do jogador está apertada.", {input}, "de 0 a 1", ask([](const Input& i) { return Value(i.value); })});
    ours.push_back({"apertou", "Diz se a ação começou neste passo.", {input}, "sim ou não", ask([](const Input& i) { return Value(i.pressed); })});
    ours.push_back({"pontos", "Converte metros em pontos da cena, pela medida do projeto.", {{"metros", "quantos metros", Rule::Number}}, "os pontos",
                    [this, number](const Arguments& with) { return ScriptReply{Value(number(with, "metros") * double(project.points_per_metre)), ""}; }});
    ours.push_back({"solido", "Diz se há um azulejo sólido num ponto da cena.", {{"x", "em pontos", Rule::Number}, {"y", "em pontos", Rule::Number}}, "sim ou não",
                    [this, number](const Arguments& with) { return ScriptReply{Value(solid({float(number(with, "x")), float(number(with, "y"))})), ""}; }});
    ours.push_back({"abrir", "Troca de cena, no fim deste passo.", {{"cena", "o arquivo, como \"cenas/fim.cena.toml\"", Rule::Text, 1, 1000}}, "",
                    [this, word](const Arguments& with) { next = word(with, "cena"); return ScriptReply{}; }});
    for (const auto& part : parts) part->offer(*this, ours);
    auto all = script_functions(*live, [this](const std::string& line) { if (says) says(line); else printf("%s\n", line.c_str()), fflush(stdout); });
    for (ScriptFunction& f : ours) {
        f.run = [this, name = f.name, rules = f.rules, run = std::move(f.run)](const Arguments& with) {
            std::string wrong = live->check(rules, with);
            ScriptReply r = wrong.empty() ? run(with) : ScriptReply{std::nullopt, std::move(wrong)};
            if (!r.wrong.empty()) r.wrong = name + ": " + r.wrong;
            return r;
        };
        all.push_back(std::move(f));
    }
    return all;
}
bool Game::solid(Vec2 at) const {
    for (const Ground& g : floors) if (g.map->solid(int(std::floor((at.x - g.at.x) / float(g.map->tiles.width))), int(std::floor((at.y - g.at.y) / float(g.map->tiles.height))))) return true;
    return false;
}

// ---- andar ----
const Scene& Game::look() {
    const Scene& s = live->scene();
    if (std::none_of(s.pieces.begin(), s.pieces.end(), [](const auto& p) { return p.second.original(); })) return s;
    Flaws flaws;
    whole = library->whole(s, file, flaws);
    for (const Flaw& f : flaws) trouble(file + ": " + f.say());
    return whole;
}
void Game::hold(std::string_view input, float value) {
    const auto i = inputs.find(input);
    if (i == inputs.end()) return;
    if (value > .5f && i->second.value <= .5f) i->second.pressed = true;  // fica até o próximo passo: batida mais curta que ele também vale
    i->second.value = value;
}
void Game::send(const std::string& piece, std::string_view event, const std::vector<Value>& with) {
    const auto i = brains.find(piece);
    if (i == brains.end() || i->second.script->error()) return;
    if (!i->second.script->send(event, with) && i->second.script->error()) trouble(i->second.script->error()->say());
}
void Game::lay_floors(const Scene& view) {
    floors.clear();
    for (const auto& [id, p] : view.pieces) {
        const std::string m = p.text("mapa.arquivo");
        const TileMap* t = m.empty() ? nullptr : map(m);
        if (!t) continue;
        const Vec2 at = flat(view.place(id).at);
        floors.push_back({id, t, {std::round(at.x), std::round(at.y)}, t->bounds()});  // em ponto inteiro, para não abrir fresta entre azulejos
    }
}
// Põe em dia o que nasceu, sumiu ou mudou de arquivo: os mapas do chão e os scripts das peças.
void Game::refresh() {
    const Scene& view = look();
    std::vector<std::pair<std::string, std::string>> born;  // primeiro se junta, depois se roda: o script pode mexer na cena
    std::map<std::string, std::string, std::less<>> wanted;
    if (const std::string s = view.self.text("script.arquivo"); !s.empty()) wanted["cena"] = s;
    for (const auto& [id, p] : view.pieces) if (const std::string s = p.text("script.arquivo"); !s.empty()) wanted[id] = s;
    lay_floors(view);
    std::erase_if(brains, [&](const auto& b) { const auto w = wanted.find(b.first); return w == wanted.end() || w->second != b.second.file; });
    std::erase_if(bodies, [&](const auto& b) { return !view.pieces.contains(b.first); });
    for (const auto& [id, s] : wanted) if (!brains.contains(id)) born.emplace_back(id, s);
    for (const auto& [id, s] : born) {
        Brain& b = brains[id];
        b.file = s, b.script = lua_script(offered, {}, project_files(folder));
        if (!b.script->open(path(s), s)) trouble(b.script->error()->say());
        send(id, Script::Start, {id});
    }
}
void Game::animate(float seconds) {
    std::vector<std::pair<std::string, std::string>> cues;
    for (const auto& [id, p] : look().pieces) {
        const std::string f = p.text("quadros.arquivo");
        const FrameSheet* s = f.empty() ? nullptr : sheet(f);
        if (!s) { bodies.erase(id); continue; }
        Body& b = bodies[id];
        if (b.file != f) b.file = f, b.player.sheet = s;
        const std::string clip = p.text("quadros.toca", s->clips[0].name);
        if (!b.player.play(clip)) trouble(f + ": não há a animação " + clip + ", que " + id + " pediu");
        b.player.advance(seconds);
        for (const std::string& cue : b.player.cues) cues.emplace_back(id, cue);
    }
    for (const auto& [id, cue] : cues) send(id, "aviso", {cue});
}
void Game::step() {
    refresh();
    std::vector<std::string> ids;
    for (const auto& [id, b] : brains) ids.push_back(id);
    for (const std::string& id : ids) send(id, Script::Step, {Step});
    for (const auto& part : parts) part->step(*this, Step);
    animate(Step);
    for (auto& [name, i] : inputs) i.pressed = false;
    live->forget();
    if (!next.empty()) enter(std::exchange(next, {}));
}
void Game::advance(float seconds) {
    if (std::fabs(seconds - Step) < .002f) seconds = Step;  // numa tela de 60 quadros por segundo, um passo por quadro, sem soluço
    for (left += seconds; left >= Step; left -= Step) step();
}

// ---- mostrar ----
void Game::show(int width, int height) {
    const Scene& view = look();
    sprites.list.clear();
    arrange_layers(view), aim(view, width, height);
    for (const Ground& g : floors) atelie::show(*g.map, sprites, camera, width, height, picture(g.map->tiles.file, Filter::Point), g.at);
    for (const auto& [id, p] : view.pieces) put(view, id, p, width);
}
void Game::arrange_layers(const Scene& view) {
    for (const auto& [id, p] : view.pieces) {
        if (!has_part(p, "camada.")) continue;
        int at = sprites.find_layer(id);
        if (at < 0) at = sprites.add_layer({.name = id});
        Layer& l = sprites.layers[size_t(at)];
        const auto far = numbers(id, p, "camada.paralaxe", {1, 1});
        l.order = int(p.number("camada.ordem")), l.parallax = {float(far[0]), float(far[1])}, l.opacity = float(p.number("camada.opacidade", 1)), l.visible = p.yes("camada.visivel", true);
    }
    for (const Ground& g : floors) for (const auto& [id, layer] : g.map->layers) if (sprites.find_layer(id) < 0) sprites.add_layer({.name = id, .order = layer.order});
}
void Game::aim(const Scene& view, int width, int height) {
    const auto eye = std::find_if(view.pieces.begin(), view.pieces.end(), [](const auto& p) { return has_part(p.second, "camera."); });
    static const Piece None;
    const bool any = eye != view.pieces.end();
    const std::string id = any ? eye->first : "";
    const Piece& p = any ? eye->second : None;
    camera.points_per_metre = project.points_per_metre, camera.zoom = Camera2D::fit(height, float(p.number("camera.altura", 180)));
    const std::string who = p.text("camera.segue"), limit = p.text("camera.limite");
    const bool follows = view.pieces.contains(who);
    if (!who.empty() && !follows) trouble(file + ": " + id + ", camera.segue: não há peça " + who);
    const auto aside = numbers(id, p, "camera.desvio", {0, 0});
    camera.at = flat(view.place(follows ? who : id).at), camera.at.x += float(aside[0]), camera.at.y += float(aside[1]);
    if (limit.empty()) return;
    const auto g = std::find_if(floors.begin(), floors.end(), [&](const Ground& f) { return f.piece == limit; });
    if (g == floors.end()) return trouble(file + ": " + id + ", camera.limite: não há peça " + limit + " com mapa.arquivo");
    if (g->bounds.empty()) return;
    // Num mapa menor que a tela, a câmera fica no meio dele.
    const auto hold = [](float at, float from, float to, float half) { return to - from <= half * 2 ? (from + to) / 2 : std::clamp(at, from + half, to - half); };
    const auto w = float(g->map->tiles.width), h = float(g->map->tiles.height);
    camera.at.x = hold(camera.at.x, g->at.x + float(g->bounds.x0) * w, g->at.x + float(g->bounds.x1 + 1) * w, float(width) / camera.zoom / 2);
    camera.at.y = hold(camera.at.y, g->at.y + float(g->bounds.y0) * h, g->at.y + float(g->bounds.y1 + 1) * h, float(height) / camera.zoom / 2);
}
void Game::put(const Scene& view, const std::string& id, const Piece& p, int width) {
    const auto body = bodies.find(id);
    const bool moves = body != bodies.end();
    const std::string source = moves ? body->second.player.sheet->image : p.text("imagem.arquivo");
    if (source.empty() || !p.yes("imagem.visivel", true)) return;
    Sprite s;
    s.image = picture(source, !moves && p.yes("imagem.lisa") ? Filter::Linear : Filter::Point);
    if (const std::string layer = p.text("imagem.camada"); !layer.empty()) {
        s.layer = sprites.find_layer(layer);
        if (s.layer < 0) return trouble(file + ": " + id + ", imagem.camada: não há a camada " + layer + ": é uma peça com camada.ordem, ou uma camada do mapa");
    }
    const Picture& sheet = pictures[size_t(s.image)];
    const auto cut = numbers(id, p, "imagem.pedaco", {0, 0, 0, 0}), rest = numbers(id, p, "imagem.apoio", {.5, .5});
    s.region = moves ? body->second.player.region() : Region{float(cut[0]), float(cut[1]), float(cut[2]), float(cut[3])};
    if (s.region.w <= 0) s.region = {0, 0, float(sheet.width ? sheet.width : 16), float(sheet.height ? sheet.height : 16)};  // a que não abriu aparece como um quadrado
    const auto size = numbers(id, p, "imagem.tamanho", {double(s.region.w), double(s.region.h)});
    // O lugar com os pais, separado em giro, tamanho e espelho.
    const Affine a = view.place(id);
    const bool mirrored = a.x.x * a.y.y - a.x.y * a.y.x < 0;
    const Vec3 side = mirrored ? -a.x : a.x;
    s.at = flat(a.at), s.size = {float(size[0]) * length(a.x), float(size[1]) * length(a.y)}, s.anchor = {float(rest[0]), float(rest[1])};
    if (side.y != 0 || side.x < 0) s.turn = std::atan2(side.y, side.x) * 180 / 3.14159265f;
    s.flip_x = mirrored != p.yes("imagem.espelhada");
    if (mirrored) s.anchor.x = 1 - s.anchor.x;
    s.color.a = float(p.number("imagem.opacidade", 1)), s.order = float(p.number("imagem.ordem"));
    if (!p.yes("imagem.repete") || s.size.x < 1) return sprites.list.push_back(s);
    const Layer& l = sprites.layers[size_t(s.layer)];
    const float middle = camera.at.x * l.parallax.x - l.offset.x, reach = float(width) / camera.zoom / 2 + s.size.x, first = s.at.x;
    for (float k = std::floor((middle - reach - first) / s.size.x); first + k * s.size.x < middle + reach; k++) s.at.x = first + k * s.size.x, sprites.list.push_back(s);
}
}  // namespace atelie
