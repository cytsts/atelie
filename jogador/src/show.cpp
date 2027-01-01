// SPDX-License-Identifier: MIT
// O que se vê de um jogo rodando: as camadas, a câmera e cada imagem no lugar. Só lê a cena; quem anda é game.cpp.
#include "atelie/game.h"

#include <algorithm>
#include <cmath>

namespace atelie {
static bool has_part(const Piece& p, std::string_view part) { const auto i = p.fields.lower_bound(part); return i != p.fields.end() && i->first.starts_with(part); }
static Vec2 flat(Vec3 v) { return {v.x, v.y}; }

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
        l.order = int(std::clamp(p.number("camada.ordem"), -1e6, 1e6)), l.parallax = {float(far[0]), float(far[1])}, l.opacity = float(p.number("camada.opacidade", 1)), l.visible = p.yes("camada.visivel", true);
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
    // Por mais longe que ela tenha nascido, só se contam as voltas que cabem na tela: `early` é quanto a primeira começa antes da beira.
    const double wide = s.size.x, reach = double(width) / camera.zoom / 2 + wide, from = double(camera.at.x) * l.parallax.x - l.offset.x - reach, far = from - double(s.at.x);
    if (!std::isfinite(far) || !std::isfinite(wide)) return;
    const double turns = std::fmod(far, wide), early = turns < 0 ? turns + wide : turns;
    for (int i = 0; i * wide - early < reach * 2; i++) s.at.x = float(from - early + i * wide), sprites.list.push_back(s);
}
}  // namespace atelie
