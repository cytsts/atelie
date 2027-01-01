// SPDX-License-Identifier: MIT
// O que o jogo pergunta ao mapa: se dá para passar, o que há num lugar, que região é e aonde a passagem leva.
#include <algorithm>
#include <climits>
#include <cstdlib>

#include "atelie/tilemap.h"

namespace atelie {
int side_named(std::string_view name) {
    const auto i = std::find(std::begin(SideNames), std::end(SideNames), name);
    return i == std::end(SideNames) ? -1 : int(i - std::begin(SideNames));
}
void TileRules::join(const TileRules& other) {
    shut |= other.shut, harm = std::max(harm, other.harm), counter |= other.counter, ladder |= other.ladder;
    if (mark.empty()) mark = other.mark;
}

// ---- um lugar ----
static int turn_back(int at, int low, int high) {           // o mesmo lugar, entre `low` e `high`
    const int size = high - low + 1, over = (at - low) % size;
    return low + (over < 0 ? over + size : over);
}
void TileMap::wrap(int& x, int& y) const {
    if (area.empty()) return;
    if (loops_x) x = turn_back(x, area.x0, area.x1);
    if (loops_y) y = turn_back(y, area.y0, area.y1);
}
TileRules TileMap::rules_of(int tile) const {
    TileRules all;
    if (tile == NoTile) return all;
    if (const auto own = rules.find(tile); own != rules.end()) all = own->second;
    if (const Terrain* t = terrain_of(tile)) { all.join(t->rules); if (t->solid) all.shut = 15; }
    return all;
}
TileRules TileMap::here(int x, int y) const {
    wrap(x, y);
    TileRules all;
    std::string mark;
    int order = INT_MIN;
    for (const auto& [id, layer] : layers) if (layer.in_world()) {
        const TileRules one = rules_of(layer.at(x, y));
        if (!one.mark.empty() && layer.order >= order) mark = one.mark, order = layer.order;
        all.join(one);
    }
    all.mark = std::move(mark);
    return all;
}
bool TileMap::solid(int x, int y) const { return here(x, y).shut == 15; }
int TileMap::zone_at(int x, int y) const { wrap(x, y); return std::max(zoned.at(x, y), 0); }
const Passage* TileMap::passage_at(int x, int y) const {
    wrap(x, y);
    for (const auto& [id, p] : passages) if (p.from.has(x, y)) return &p;
    return nullptr;
}

// ---- andar ----
bool TileMap::can_go(int x, int y, int to_x, int to_y) const {
    wrap(x, y), wrap(to_x, to_y);
    int dx = to_x - x, dy = to_y - y;
    if (loops_x && std::abs(dx) > 1 && std::abs(dx) == area.x1 - area.x0) dx = dx > 0 ? -1 : 1;  // o vizinho do outro lado da volta
    if (loops_y && std::abs(dy) > 1 && std::abs(dy) == area.y1 - area.y0) dy = dy > 0 ? -1 : 1;
    if (std::abs(dx) > 1 || std::abs(dy) > 1) return false;
    if (dx && dy) return can_go(x, y, x + dx, y) && can_go(x + dx, y, x + dx, y + dy) && can_go(x, y, x, y + dy) && can_go(x, y + dy, x + dx, y + dy);
    if (!dx && !dy) return true;
    if (!area.empty() && !area.has(to_x, to_y)) return false;
    const int side = dy < 0 ? 0 : dx > 0 ? 1 : dy > 0 ? 2 : 3, back = (side + 2) % 4;
    return !(here(x, y).shut >> side & 1) && !(here(to_x, to_y).shut >> back & 1);
}
std::array<int, 2> TileMap::ahead(int x, int y, int side) const {
    constexpr int Step[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
    std::array<int, 2> to{x, y};
    if (side < 0 || side > 3) return to;
    for (int i = 0; i < 2; i++) {
        to[0] += Step[side][0], to[1] += Step[side][1];
        if (!here(to[0], to[1]).counter) break;
    }
    wrap(to[0], to[1]);
    return to;
}

// ---- o mapa sem os azulejos ----
// O único lugar que diz quais são os campos: quem acrescenta um ao mapa o põe aqui, e ele passa a se desfazer.
static void copy_outline(const TileMap& from, TileMap& to) {
    to.heading = from.heading, to.name = from.name, to.note = from.note, to.tiles = from.tiles, to.terrains = from.terrains;
    to.parent = from.parent, to.area = from.area, to.loops_x = from.loops_x, to.loops_y = from.loops_y;
    to.rules = from.rules, to.zones = from.zones, to.passages = from.passages;
    std::erase_if(to.layers, [&](const auto& layer) { return !from.layers.contains(layer.first); });  // a camada que não estava some, com os azulejos dela
    for (const auto& [id, layer] : from.layers) { TileLayer& l = to.layers[id]; l.name = layer.name, l.order = layer.order, l.visible = layer.visible, l.parallax = layer.parallax; }
}
TileMap TileMap::outline() const { TileMap o; return copy_outline(*this, o), o; }
void TileMap::set_outline(const TileMap& o) { copy_outline(o, *this); }
}  // namespace atelie
