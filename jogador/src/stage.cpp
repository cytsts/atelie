// SPDX-License-Identifier: MIT
#include "atelie/stage.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include <tuple>
#include <utility>

#include "atelie/frames_file.h"
#include "atelie/sprite_renderer.h"
#include "atelie/map_tree.h"

namespace atelie {
// Os campos que o jogo entende, com os limites. `list`: quantos números tem a lista, se for uma. Campo destas partes que não está aqui é engano.
const std::vector<SceneField>& scene_fields() {
    static const std::vector<SceneField> all = {
        {{"imagem.arquivo", "a imagem, a partir da pasta do projeto", Rule::Text, 0, 1000}},
        {{"imagem.pedaco", "o pedaço da folha: [x, y, largura, altura]", Rule::Any, 0, 65536}, 4},
        {{"imagem.tamanho", "[largura, altura] na cena; sem ele, o do pedaço", Rule::Any, 0, 1e6}, 2},
        {{"imagem.apoio", "o ponto da imagem que fica no lugar da peça: [0, 0] é o canto de cima à esquerda, [0.5, 1] o meio do pé", Rule::Any, -100, 100}, 2},
        {{"imagem.camada", "o número da peça que é a camada", Rule::Text, 0, 80}},
        {{"imagem.ordem", "dentro da camada, a maior fica na frente", Rule::Number}},
        {{"imagem.cor", "[vermelho, verde, azul], de 0 a 1: multiplica a cor da imagem", Rule::Any, 0, 1}, 3},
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
        {{"camera.largura", "quantos pontos da cena têm de caber na largura da tela", Rule::Number, 1, 1e6}},
        {{"camera.livre", "o zoom não precisa ser inteiro: para arte alisada", Rule::Yes}},
        {{"camera.limite", "o número da peça com o mapa de que ela não sai", Rule::Text, 0, 200}},
        {{"camada.ordem", "a maior fica na frente; a da cena é 0", Rule::Whole, -1e6, 1e6}},
        {{"camada.paralaxe", "quanto da câmera ela acompanha, em [x, y]: 1 é o mundo, 0 fica presa na tela", Rule::Any, -100, 100}, 2},
        {{"camada.opacidade", "de 0 a 1", Rule::Number, 0, 1}},
        {{"camada.visivel", "aparece", Rule::Yes}},
    };
    return all;
}
// O texto de um campo, sem copiar: nulo se não há, ou se está vazio.
static const std::string* words(const Piece& p, std::string_view field) { const Value* v = p.find(field); const auto* t = v ? v->as<std::string>() : nullptr; return t && !t->empty() ? t : nullptr; }


void Stage::trouble(const std::string& what) { if (std::find(troubles.begin(), troubles.end(), what) == troubles.end()) troubles.push_back(what); }

// O que conta é o lugar de verdade, e não o que está escrito: um atalho também não leva para fora.
bool Stage::within(const std::string& name) const {
    std::error_code none;
    return name.find('\0') == name.npos && std::filesystem::exists(folder, none) && stays_in(std::filesystem::path(folder) / name, folder);
}
bool Stage::inside(const std::string& name) {
    const bool yes = within(name);
    if (!yes) trouble(name + ": fica fora da pasta do projeto");
    return yes;
}
// ---- o que se lê do projeto ----
// Os enganos que dá para ver sem rodar: campo que não existe, valor fora do limite e arquivo que falta.
void Stage::check(const Scene& s) {
    const auto one = [&](const std::string& id, const Piece& p) {
        for (const auto& [name, value] : p.fields) {
            const auto known = std::find_if(scene_fields().begin(), scene_fields().end(), [&](const SceneField& f) { return f.rule.name == name; });
            const std::string part = name.substr(0, name.find('.') + 1), at = file + ": " + id + ", " + name + ": ";
            if (known == scene_fields().end()) {
                if (std::any_of(scene_fields().begin(), scene_fields().end(), [&](const SceneField& f) { return f.rule.name.starts_with(part); })) trouble(at + "o jogo não conhece este campo");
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
std::vector<double> Stage::numbers(const std::string& id, const Piece& p, std::string_view field, std::vector<double> otherwise) {
    const Value* v = p.find(field);
    if (!v) return otherwise;
    const auto known = std::find_if(scene_fields().begin(), scene_fields().end(), [&](const SceneField& f) { return f.rule.name == field; });
    if (const auto* list = v->as<Value::Numbers>(); list && list->size() == known->list) return *list;
    trouble(file + ": " + id + ", " + std::string(field) + ": é uma lista de " + std::to_string(known->list) + " números");
    return otherwise;
}
int Stage::picture(const std::string& name, Filter filter) {
    for (size_t i = older; i < pictures.size(); i++) if (pictures[i].file == name && pictures[i].filter == filter && pictures[i].made.data.empty()) {
        if (!pictures[i].wrong.empty()) trouble(pictures[i].wrong);
        return int(i);
    }
    const bool ours = inside(name);
    if (ours) stamps.try_emplace(name, stamp_of(name));
    const auto bytes = ours ? load_file(path(name)) : std::vector<uint8_t>{};
    const Pixels size = bytes.empty() ? Pixels{} : image_size(bytes.data(), bytes.size());
    if (ours && !size.width) trouble(name + ": não consegui abrir a imagem");
    pictures.push_back({name, filter, size.width, size.height, {}, size.width ? "" : name + (ours ? ": não consegui abrir a imagem" : ": fica fora da pasta do projeto")});
    return int(pictures.size()) - 1;
}
int Stage::picture(const std::string& name, Pixels made, Filter filter) {
    pictures.push_back({name, filter, made.width, made.height, std::move(made)});
    return int(pictures.size()) - 1;
}
const FrameSheet* Stage::sheet(const std::string& name) {
    if (const auto i = sheets.find(name); i != sheets.end()) return i->second.get();
    Flaws flaws;
    stamps.try_emplace(name, stamp_of(name));               // antes de ler: o que entrar no meio muda a data de novo
    auto read = inside(name) ? load_frames(path(name), flaws) : std::nullopt;
    for (const Flaw& f : flaws) trouble(name + ": " + f.say());
    if (read && read->clips.empty()) trouble(name + ": não há nenhuma animação"), read.reset();
    if (read) picture(read->image, Filter::Point);
    return (sheets[name] = read ? std::make_unique<FrameSheet>(std::move(*read)) : nullptr).get();
}
const Stage::Chart* Stage::map(const std::string& name) {
    if (const auto i = maps.find(name); i != maps.end()) return i->second.get();
    Flaws flaws;
    stamps.try_emplace(name, stamp_of(name));               // antes de ler: o que entrar no meio muda a data de novo
    auto read = inside(name) ? TileMap::load(path(name), flaws) : std::nullopt;
    for (const Flaw& f : flaws) trouble(name + ": " + f.say());
    if (read) picture(read->tiles.file, Filter::Point);
    const Cells box = read ? read->bounds() : Cells{};
    return (maps[name] = read ? std::make_unique<Chart>(Chart{std::move(*read), box}) : nullptr).get();
}

void Stage::lay_floors(const Scene& view) {
    floors.clear();
    for (const auto& [id, p] : view.pieces) {
        const std::string* m = words(p, "mapa.arquivo");
        const Chart* t = m ? map(*m) : nullptr;
        if (!t) continue;
        const Vec3 at = view.place(id).at;
        floors.push_back({id, &t->map, {std::round(at.x), std::round(at.y)}, t->bounds});  // em ponto inteiro, para não abrir fresta entre azulejos
    }
}
void Stage::dress(const Scene& view) {
    lay_floors(view);
    std::erase_if(bodies, [&](const auto& b) { return !view.pieces.contains(b.first); });
    for (const auto& [id, p] : view.pieces) {
        const std::string* f = words(p, "quadros.arquivo");
        const FrameSheet* s = f ? sheet(*f) : nullptr;
        if (!s) { bodies.erase(id); continue; }
        Body& b = bodies[id];
        if (b.file != *f) b.file = *f, b.player.sheet = s;
        const std::string clip = p.text("quadros.toca", s->clips[0].name);
        if (!b.player.play(clip)) trouble(*f + ": não há a animação " + clip + ", que " + id + " pediu");
    }
}
void Stage::forget() { bodies.clear(), sheets.clear(), maps.clear(), floors.clear(), stamps.clear(), older = pictures.size(); }
Stage::Stamp Stage::stamp_of(const std::string& name) const {
    std::error_code none;
    const auto when = std::filesystem::last_write_time(path(name), none);
    if (none) return {};
    const auto size = std::filesystem::file_size(path(name), none);
    return {when, none ? 0 : size};
}
bool Stage::refresh() {
    bool any = false;
    for (auto& [name, was] : stamps) {
        const Stamp now = stamp_of(name);
        if (now == was) continue;
        was = now, any = true;
        if (sheets.erase(name)) bodies.clear();             // eles guardam o endereço da folha
        if (maps.erase(name)) floors.clear();
        for (size_t i = older; i < pictures.size(); i++) if (Picture& p = pictures[i]; p.file == name && p.made.data.empty()) {
            const auto bytes = load_file(path(name));
            const Pixels size = bytes.empty() ? Pixels{} : image_size(bytes.data(), bytes.size());
            p.wrong = size.width ? "" : name + ": não consegui abrir a imagem";
            if (size.width) p.width = size.width, p.height = size.height, p.stale = true;  // a que não abre fica como estava: pode estar pela metade
        }
    }
    return any;
}
void Stage::review(const Scene& s, std::vector<std::string> others) {
    troubles = std::move(others);
    std::erase_if(sheets, [](const auto& one) { return !one.second; }), std::erase_if(maps, [](const auto& one) { return !one.second; });  // a que não abriu diz de novo por quê
    check(s);
}
void Stage::forget_maps() {
    for (const auto& [name, read] : maps) std::erase_if(troubles, [&](const std::string& t) { return t.starts_with(name + ":"); });
    maps.clear(), floors.clear();
}

// ---- o que se vê ----
static bool has_part(const Piece& p, std::string_view part) { const auto i = p.fields.lower_bound(part); return i != p.fields.end() && i->first.starts_with(part); }
static Vec2 flat(Vec3 v) { return {v.x, v.y}; }

void Stage::put(const Scene& view, int width, int height) {
    drawn.clear();
    const auto add = [&](const std::string& id, bool tiles, auto&& make) {
        const size_t first = sprites.list.size();
        make();
        if (sprites.list.size() > first) drawn.push_back({id, first, sprites.list.size(), tiles});
    };
    for (const Ground& g : floors) add(g.piece, true, [&] { atelie::show(*g.map, sprites, camera, width, height, picture(g.map->tiles.file, Filter::Point), g.at, true, g.piece); });
    for (const auto& [id, p] : view.pieces) add(id, false, [&] { put(view, id, p, width); });
}
void Stage::upload(SpriteRenderer& to) {
    for (size_t i = 0; i < to.sheets.size() && i < pictures.size(); i++) if (Picture& p = pictures[i]; std::exchange(p.stale, false) && !to.change(int(i), path(p.file))) trouble(p.wrong = p.file + ": não consegui abrir a imagem");
    for (size_t i = to.sheets.size(); i < pictures.size(); i++) {
        Picture& p = pictures[i];
        p.stale = false;
        if (!p.made.data.empty() && to.add(p.made, p.filter) >= 0) continue;
        if (p.width && p.made.data.empty() && to.add_file(path(p.file), p.filter) >= 0) continue;
        if (p.width) trouble(p.wrong = p.file + ": não consegui abrir a imagem");
        to.add({1, 1, 4, {255, 0, 255, 255}}, Filter::Point);  // um quadrado rosa no lugar: o número de cada imagem é o lugar dela na lista
    }
}
// O que se acha é o retângulo da imagem, girado e no lugar em que o último quadro a mostrou.
const Stage::Drawn* Stage::front(Vec2 pixel, int width, int height, const std::function<bool(const Drawn&, const Sprite&, float u, float v)>& accept, Vec2* where) const {
    const Drawn* found = nullptr;
    const Sprite* best = nullptr;
    const auto rank = [&](const Sprite& s) { return std::tuple(sprites.layers[size_t(s.layer)].order, s.layer, s.order, s.image, &s - sprites.list.data()); };  // a mesma ordem do desenho
    for (const Drawn& d : drawn) for (size_t i = d.first; i < d.end; i++) {
        const Sprite& s = sprites.list[i];
        const Layer& l = sprites.layers[size_t(s.layer)];
        const Vec2 at = camera.to_scene(pixel, l, width, height);
        const float turn = -s.turn * 3.14159265f / 180, x = at.x - s.at.x, y = at.y - s.at.y;
        const float w = s.size.x != 0 ? s.size.x : s.region.w, h = s.size.y != 0 ? s.size.y : s.region.h;
        const float u = (x * std::cos(turn) - y * std::sin(turn)) / w + s.anchor.x, v = (x * std::sin(turn) + y * std::cos(turn)) / h + s.anchor.y;
        if (!l.visible || !(s.color.a * l.opacity > 0) || !(u >= 0 && u < 1 && v >= 0 && v < 1) || (best && rank(s) < rank(*best)) || !accept(d, s, u, v)) continue;
        found = &d, best = &s;
        if (where) *where = at;
    }
    return found;
}
void Stage::arrange_layers(const Scene& view) {
    for (const auto& [id, p] : view.pieces) {
        if (!has_part(p, "camada.")) continue;
        int at = sprites.find_layer(id);
        if (at < 0) at = sprites.add_layer({.name = id});
        Layer& l = sprites.layers[size_t(at)];
        const auto far = numbers(id, p, "camada.paralaxe", {1, 1});
        l.order = int(std::clamp(p.number("camada.ordem"), -1e6, 1e6)), l.parallax = {float(far[0]), float(far[1])}, l.opacity = float(p.number("camada.opacidade", 1)), l.visible = p.yes("camada.visivel", true), l.from_map = false;
    }
    // As dos mapas, também as vazias, para uma peça poder ficar nelas. Um segundo mapa com uma de mesmo nome e outra ordem ou paralaxe ganha a dele.
    std::map<std::string, const TileLayer*> taken;
    for (const Ground& g : floors) for (const auto& [id, layer] : g.map->layers) {
        const auto keep = [&](const std::string& name) {
            int at = sprites.find_layer(name);
            if (at < 0) at = sprites.add_layer({.name = name, .from_map = true});
            if (Layer& l = sprites.layers[size_t(at)]; l.from_map) l.order = layer.order, l.parallax = {float(layer.parallax[0]), float(layer.parallax[1])};
        };
        const auto [was, first] = taken.try_emplace(id, &layer);
        if (first) keep(id);
        else if (sprites.layers[size_t(sprites.find_layer(id))].from_map && (was->second->order != layer.order || was->second->parallax != layer.parallax)) keep(own_layer(g.piece, id));
    }
}
void Stage::aim(const Scene& view, int width, int height) {
    const auto eye = std::find_if(view.pieces.begin(), view.pieces.end(), [](const auto& p) { return has_part(p.second, "camera."); });
    static const Piece Bare;
    const bool any = eye != view.pieces.end();
    const std::string id = any ? eye->first : "";
    const Piece& p = any ? eye->second : Bare;
    const float tall = float(p.number("camera.altura", 180)), wide = float(p.number("camera.largura"));
    camera.points_per_metre = project.points_per_metre, camera.zoom = p.yes("camera.livre") ? std::max(.01f, float(height) / tall) : Camera2D::fit(height, tall);
    if (wide > 0) camera.zoom = std::min(camera.zoom, p.yes("camera.livre") ? std::max(.01f, float(width) / wide) : Camera2D::fit(width, wide));  // em pé, quem manda é a largura
    const std::string who = p.text("camera.segue"), limit = p.text("camera.limite");
    const bool follows = view.pieces.contains(who);
    if (!who.empty() && !follows) trouble(file + ": " + id + ", camera.segue: não há peça " + who);
    const auto aside = numbers(id, p, "camera.desvio", {0, 0});
    camera.at = flat(view.place(follows ? who : id).at), camera.at.x += float(aside[0]), camera.at.y += float(aside[1]);
    if (limit.empty()) return;
    const auto g = std::find_if(floors.begin(), floors.end(), [&](const Ground& f) { return f.piece == limit; });
    if (g == floors.end()) return trouble(file + ": " + id + ", camera.limite: não há peça " + limit + " com mapa.arquivo");
    const Cells edge = g->map->area.empty() ? g->bounds : g->map->area;  // com tamanho dito, vale ele, e não só o que se pintou
    if (edge.empty()) return;
    // Num mapa menor que a tela, a câmera fica no meio dele.
    const auto hold = [](float at, float from, float to, float half) { return to - from <= half * 2 ? (from + to) / 2 : std::clamp(at, from + half, to - half); };
    const auto w = float(g->map->tiles.width), h = float(g->map->tiles.height);
    // No sentido em que o mapa dá a volta não há beira: ele se repete, e a câmera segue.
    if (!g->map->loops_x) camera.at.x = hold(camera.at.x, g->at.x + float(edge.x0) * w, g->at.x + float(edge.x1 + 1) * w, float(width) / camera.zoom / 2);
    if (!g->map->loops_y) camera.at.y = hold(camera.at.y, g->at.y + float(edge.y0) * h, g->at.y + float(edge.y1 + 1) * h, float(height) / camera.zoom / 2);
}
Stage::Figure Stage::figure(const std::string& id, const Piece& p) {
    Region r;
    const std::string frames = p.text("quadros.arquivo"), file = p.text("imagem.arquivo");
    if (const FrameSheet* s = frames.empty() ? nullptr : sheet(frames); s && !s->clips[0].frames.empty()) r = s->region(s->clips[0].frames[0]);
    else if (!file.empty()) {
        const auto cut = numbers(id, p, "imagem.pedaco", {0, 0, 0, 0});
        const Picture& whole = pictures[size_t(picture(file, p.yes("imagem.lisa") ? Filter::Linear : Filter::Point))];
        r = cut[2] > 0 ? Region{0, 0, float(cut[2]), float(cut[3])} : Region{0, 0, float(whole.width), float(whole.height)};
    }
    const auto size = numbers(id, p, "imagem.tamanho", {double(r.w), double(r.h)}), rest = numbers(id, p, "imagem.apoio", {.5, .5});
    return {{float(size[0]), float(size[1])}, {float(rest[0]), float(rest[1])}};
}
void Stage::put(const Scene& view, const std::string& id, const Piece& p, int width) {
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
    const auto tint = numbers(id, p, "imagem.cor", {1, 1, 1});
    s.color.r = float(tint[0]), s.color.g = float(tint[1]), s.color.b = float(tint[2]);
    s.color.a = float(p.number("imagem.opacidade", 1)), s.order = float(p.number("imagem.ordem"));
    if (!p.yes("imagem.repete") || s.size.x < 1) return sprites.list.push_back(s);
    const Layer& l = sprites.layers[size_t(s.layer)];
    // Por mais longe que ela tenha nascido, só se contam as voltas que cabem na tela: `early` é quanto a primeira começa antes da beira.
    const double wide = s.size.x, reach = double(width) / camera.zoom / 2 + wide, from = double(camera.at.x) * l.parallax.x - l.offset.x - reach, far = from - double(s.at.x);
    if (!std::isfinite(far) || !std::isfinite(wide)) return;
    const double turns = std::fmod(far, wide), early = turns < 0 ? turns + wide : turns;
    for (int i = 0; i * wide - early < reach * 2; i++) s.at.x = float(from - early + i * wide), sprites.list.push_back(s);
}
}  // namespace atelie
