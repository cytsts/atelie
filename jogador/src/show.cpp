// SPDX-License-Identifier: MIT
// O que se vê de um jogo rodando: as camadas, a câmera e cada imagem no lugar. Só lê a cena; quem anda é game.cpp.
#include "atelie/game.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

namespace atelie {
static bool has_part(const Piece& p, std::string_view part) { const auto i = p.fields.lower_bound(part); return i != p.fields.end() && i->first.starts_with(part); }
static Vec2 flat(Vec3 v) { return {v.x, v.y}; }

void Game::show(int width, int height) {
    if (!running) settle();                                 // um aviso, ou o próprio passo, pode ter mudado a cena depois do último acerto
    const Scene& view = look();
    sprites.list.clear(), touchable.clear();
    arrange_layers(view), aim(view, width, height);
    for (const auto& part : parts) part->aim(*this);        // antes dos mapas, que só põem na lista o que a câmera vê
    for (const Ground& g : floors) atelie::show(*g.map, sprites, camera, width, height, picture(g.map->tiles.file, Filter::Point), g.at, true, g.piece);
    for (const auto& [id, p] : view.pieces) {
        const size_t first = sprites.list.size();
        put(view, id, p, width);
        if (sprites.list.size() > first && brains.contains(id)) touchable.push_back({id, first, sprites.list.size()});
    }
    for (const auto& part : parts) part->draw(*this, width, height);
}
// O que se toca é o retângulo da imagem, girado e no lugar em que o último quadro a mostrou.
void Game::touch(Vec2 pixel, const GameView& screen) {
    const Drawn* front = nullptr;
    const Sprite* best = nullptr;
    Vec2 where;
    const auto rank = [&](const Sprite& s) { return std::tuple(sprites.layers[size_t(s.layer)].order, s.layer, s.order, s.image, &s - sprites.list.data()); };  // a mesma ordem do desenho
    for (const Drawn& d : touchable) for (size_t i = d.first; i < d.end; i++) {
        const Sprite& s = sprites.list[i];
        const Layer& l = sprites.layers[size_t(s.layer)];
        const Vec2 at = camera.to_scene(pixel, l, screen.width, screen.height);
        const float turn = -s.turn * 3.14159265f / 180, x = at.x - s.at.x, y = at.y - s.at.y;
        const float u = (x * std::cos(turn) - y * std::sin(turn)) / s.size.x + s.anchor.x, v = (x * std::sin(turn) + y * std::cos(turn)) / s.size.y + s.anchor.y;
        if (!l.visible || !(s.color.a * l.opacity > 0) || !(u >= 0 && u < 1 && v >= 0 && v < 1) || (best && rank(s) < rank(*best))) continue;
        front = &d, best = &s, where = at;
    }
    if (front) send(std::string(front->piece), "toque", {double(where.x), double(where.y)});
}
void Game::arrange_layers(const Scene& view) {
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
void Game::aim(const Scene& view, int width, int height) {
    const auto eye = std::find_if(view.pieces.begin(), view.pieces.end(), [](const auto& p) { return has_part(p.second, "camera."); });
    static const Piece None;
    const bool any = eye != view.pieces.end();
    const std::string id = any ? eye->first : "";
    const Piece& p = any ? eye->second : None;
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
Game::Figure Game::figure(const std::string& id, const Piece& p) {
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
