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
// Quanto `at` fica adiante de `from`; no sentido que dá a volta, sem passar de uma.
static int64_t beyond(int at, int from, bool loops, int low, int high) {
    const int64_t far = int64_t(at) - from, size = int64_t(high) - low + 1;
    return loops ? (far % size + size) % size : far;
}
bool TileMap::covers(const Cells& c, int x, int y) const {
    const int64_t dx = beyond(x, c.x0, loops_x && !area.empty(), area.x0, area.x1), dy = beyond(y, c.y0, loops_y && !area.empty(), area.y0, area.y1);
    return dx >= 0 && dx <= int64_t(c.x1) - c.x0 && dy >= 0 && dy <= int64_t(c.y1) - c.y0;
}
bool TileMap::meet(const Cells& a, const Cells& b) const {  // num sentido, dois trechos se encontram quando um começa dentro do outro
    const auto touch = [](int a0, int a1, int b0, int b1, bool loops, int low, int high) {
        const int64_t b_in_a = beyond(b0, a0, loops, low, high), a_in_b = beyond(a0, b0, loops, low, high);
        return (b_in_a >= 0 && b_in_a <= int64_t(a1) - a0) || (a_in_b >= 0 && a_in_b <= int64_t(b1) - b0);
    };
    return !a.empty() && !b.empty() && touch(a.x0, a.x1, b.x0, b.x1, loops_x && !area.empty(), area.x0, area.x1) && touch(a.y0, a.y1, b.y0, b.y1, loops_y && !area.empty(), area.y0, area.y1);
}
std::vector<Cells> TileMap::turned(const Cells& c) const {
    using Span = std::pair<int, int>;
    const auto parts = [](bool loops, int from, int to, int low, int high) -> std::vector<Span> {
        if (!loops || (from >= low && to <= high)) return {{from, to}};
        if (int64_t(to) - from >= int64_t(high) - low) return {{low, high}};  // dá a volta inteira
        const int first = turn_back(from, low, high), last = turn_back(to, low, high);
        return first <= last ? std::vector<Span>{{first, last}} : std::vector<Span>{{first, high}, {low, last}};
    };
    if (c.empty()) return {};
    std::vector<Cells> all;
    for (const auto& [y0, y1] : parts(loops_y && !area.empty(), c.y0, c.y1, area.y0, area.y1)) for (const auto& [x0, x1] : parts(loops_x && !area.empty(), c.x0, c.x1, area.x0, area.x1)) all.push_back({x0, y0, x1, y1});
    return all;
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
    for (const auto& [id, p] : passages) if (covers(p.from, x, y)) return &p;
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
