// SPDX-License-Identifier: MIT
#include "atelie/map_desk.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace atelie {
static std::string quoted(const char* field, const std::string& id) { return std::string(" ") + field + "=\"" + id + "\""; }  // número fixo não tem aspas nem barra

MapDesk::MapDesk(TileMap map, int tiles_on_sheet) : editor(std::move(map)), on_sheet(tiles_on_sheet) {
    if (const auto all = by_order(); !all.empty()) choice.layer = all[0];
    if (!this->map().terrains.empty()) ink.terrain = this->map().terrains.begin()->first;
}
std::vector<std::string> MapDesk::by_order() const {
    std::vector<std::string> all;
    for (const auto& [id, l] : map().layers) all.push_back(id);
    std::stable_sort(all.begin(), all.end(), [&](const std::string& a, const std::string& b) { return map().layers.at(a).order < map().layers.at(b).order; });
    std::reverse(all.begin(), all.end());                   // de ordem igual, a que se desenha por último está na frente
    return all;
}
std::string MapDesk::label(const std::string& id) const {
    const auto l = map().layers.find(id);
    return l == map().layers.end() || l->second.name.empty() ? id : l->second.name;
}

// ---- os passos ----
bool MapDesk::act(const std::vector<std::string>& lines, Choice after) {
    const size_t had = editor.undoable();
    if (!lines.empty()) if (Answer a = editor.run(lines); !a.ok) return notice = std::move(a.said), false;
    const bool on_map = editor.undoable() != had;
    if (!on_map && after == choice) return false;
    steps.resize(now), steps.push_back({choice, after, on_map}), now++;
    choice = std::move(after);
    return true;
}
bool MapDesk::choose_layer(const std::string& id) {
    if (!map().layers.contains(id)) return false;
    cancel();
    if (!act({}, {id, choice.grid})) return false;
    return notice = "Pintando em " + label(id) + ".", true;
}
bool MapDesk::step_layer(int up) {
    const auto all = by_order();
    const auto i = std::find(all.begin(), all.end(), choice.layer);
    const auto to = (i - all.begin()) - up;
    return i != all.end() && to >= 0 && to < std::ssize(all) && choose_layer(all[size_t(to)]);
}
bool MapDesk::show_layer(const std::string& id, bool visible) {
    cancel();
    if (!act({"camada" + quoted("numero", id) + " visivel=" + (visible ? "true" : "false")}, choice)) return false;
    return notice = label(id) + (visible ? " aparece." : " escondida."), true;
}
bool MapDesk::add_layer() {
    cancel();
    int number = 1, order = 0;
    while (map().layers.contains("camada-" + std::to_string(number))) number++;
    if (const auto all = by_order(); !all.empty()) order = std::min(map().layers.at(all[0]).order + 1, MapReach);
    const std::string id = "camada-" + std::to_string(number);
    if (!act({"camada" + quoted("numero", id) + quoted("nome", "Camada " + std::to_string(number)) + " ordem=" + std::to_string(order)}, {id, choice.grid})) return false;
    return notice = label(id) + " criada, por cima das outras.", true;
}
bool MapDesk::set_grid(bool on) { return cancel(), act({}, {choice.layer, on}); }
bool MapDesk::undo() {
    cancel();
    if (!now) return false;
    const Step& s = steps[--now];
    if (s.on_map) editor.undo();
    return choice = s.before, true;
}
bool MapDesk::redo() {
    cancel();
    if (now == steps.size()) return false;
    const Step& s = steps[now++];
    if (s.on_map) editor.redo();
    return choice = s.after, true;
}

// ---- o ponteiro ----
std::optional<MapDesk::Spot> MapDesk::spot_at(Vec2 at) const {
    if (at.x < 0 || at.y < 0 || at.x >= float(width) || at.y >= float(height)) return {};
    const Vec2 p = camera.to_scene(at, Layer{}, width, height);
    const float x = std::floor(p.x / float(map().tiles.width)), y = std::floor(p.y / float(map().tiles.height));
    if (!(std::fabs(x) < float(MapReach)) || !(std::fabs(y) < float(MapReach))) return {};
    return Spot{int(x), int(y)};
}
bool MapDesk::ready() {
    const auto l = map().layers.find(choice.layer);
    if (l == map().layers.end()) return notice = "O mapa não tem camada: crie uma para pintar.", false;
    if (!l->second.visible) return notice = label(choice.layer) + " está escondida: mostre-a para pintar nela.", false;
    return true;
}
std::string MapDesk::line(const char* command, Spot s) const {
    std::string text = command + quoted("camada", choice.layer) + " em=[" + std::to_string(s[0]) + ", " + std::to_string(s[1]) + "]";
    if (tool != Eraser) text += ink.terrain.empty() ? " azulejo=" + std::to_string(ink.tile) : quoted("terreno", ink.terrain);
    return text;
}
bool MapDesk::fill(Vec2 at) {
    const auto s = spot_at(at);
    return s && ready() && act({line("preencher", *s)}, choice) && (notice.clear(), true);
}
// O traço anda numa cópia do mapa, para se ver e se largar sem rastro; só quando é solto vira comando, e um passo só.
void MapDesk::begin() { stroke.emplace().map = map(), notice.clear(); }
void MapDesk::put(Spot s) {
    if (!stroke->seen.insert(uint64_t(uint32_t(s[1])) << 32 | uint32_t(s[0])).second) return;
    stroke->spots.push_back(s);
    const Cells one{s[0], s[1], s[0], s[1]};
    if (tool == Eraser) stroke->map.erase(choice.layer, one);
    else if (ink.terrain.empty()) stroke->map.paint(choice.layer, one, ink.tile);
    else stroke->map.paint_terrain(choice.layer, one, ink.terrain);
}
// Do último lugar até este, um passo por vez e só pelos lados: o ponteiro rápido não deixa buraco, e o caminho que ele pinta fica ligado.
void MapDesk::reach(Vec2 at) {
    const auto to = spot_at(at);
    if (!to) { stroke->last.reset(); return; }              // saiu da tela: volta a pintar de onde entrar
    if (!stroke->last) put(*to), stroke->last = to;
    Spot s = *stroke->last;
    const int dx = (*to)[0] - s[0], dy = (*to)[1] - s[1], across = std::abs(dx), down = std::abs(dy);
    for (int i = 0, j = 0; i < across || j < down; put(s)) {
        if (j >= down || (i < across && (2 * int64_t(i) + 1) * down < (2 * int64_t(j) + 1) * across)) s[0] += dx > 0 ? 1 : -1, i++;
        else s[1] += dy > 0 ? 1 : -1, j++;
    }
    stroke->last = to;
}
bool MapDesk::finish() {
    std::vector<std::string> lines;
    for (const Spot& s : stroke->spots) lines.push_back(line(tool == Eraser ? "apagar" : "pintar", s));
    stroke.reset();
    return !lines.empty() && act(lines, choice);
}
bool MapDesk::tap(Vec2 at) {
    cancel(), ignoring = false;
    if (tool == Bucket) return fill(at);
    if (!spot_at(at) || !ready()) return false;
    return begin(), reach(at), finish();
}
bool MapDesk::drag(bool held, Vec2 from, Vec2 at, bool move) {
    if (!held) return ignoring = moving = false, stroke && finish();
    if (ignoring) return false;
    if (!moving && !stroke) {                               // começou agora
        if (move) moving = true, was = from;
        else if (tool == Bucket) return ignoring = true, fill(from);
        else if (!ready()) return ignoring = true, false;
        else begin(), reach(from);
    }
    if (moving) pan({at.x - was.x, at.y - was.y}), was = at;
    else reach(at);
    return false;
}
void MapDesk::cancel() {
    if (stroke || moving) ignoring = true;
    stroke.reset(), moving = false;
}

// ---- a vista ----
void MapDesk::resize(int w, int h) {
    const bool first = width < 1 || height < 1;
    if (w < 1 || h < 1) return;
    width = w, height = h;
    if (first) look_at_all();
}
void MapDesk::pan(Vec2 points) {
    const float w = float(map().tiles.width) * float(MapReach), h = float(map().tiles.height) * float(MapReach);
    camera.at = {std::clamp(camera.at.x - points.x / camera.zoom, -w, w), std::clamp(camera.at.y - points.y / camera.zoom, -h, h)};
}
void MapDesk::zoom(int by, Vec2 around) {
    int i = 0;
    while (i + 1 < int(Zooms.size()) && Zooms[size_t(i)] < camera.zoom) i++;
    const Vec2 from_middle{around.x - float(width / 2), around.y - float(height / 2)};
    pan({-from_middle.x, -from_middle.y});                  // o ponto vai para o meio, a vista se aproxima, e ele volta
    camera.zoom = Zooms[size_t(std::clamp(i + by, 0, int(Zooms.size()) - 1))];
    pan(from_middle);
}
void MapDesk::look_at_all() {
    const Cells all = map().bounds();
    const float w = float(map().tiles.width), h = float(map().tiles.height);
    if (all.empty()) { camera.at = {0, 0}, camera.zoom = w > 24 ? 1 : 3; return; }
    const float across = float(all.x1 - all.x0 + 3) * w, down = float(all.y1 - all.y0 + 3) * h;  // com um lugar de folga de cada lado
    camera.zoom = Zooms[0];
    for (const float z : Zooms) if (z <= 8 && across * z <= float(width) && down * z <= float(height)) camera.zoom = z;
    camera.at = {std::round(float(all.x0 + all.x1 + 1) * w / 2), std::round(float(all.y0 + all.y1 + 1) * h / 2)};
}
std::vector<MapDesk::Line> MapDesk::grid_lines() const {
    std::vector<Line> lines;
    const Vec2 low = camera.to_scene({0, 0}, Layer{}, width, height), high = camera.to_scene({float(width), float(height)}, Layer{}, width, height);
    for (const bool upright : {true, false}) {
        const float side = float(upright ? map().tiles.width : map().tiles.height);
        const int step = side * camera.zoom >= 8 ? 1 : 16;
        if (side * camera.zoom * float(step) < 8) continue;
        const int first = int(std::ceil((upright ? low.x : low.y) / side / float(step))), last = int(std::floor((upright ? high.x : high.y) / side / float(step)));
        for (int i = first; i <= last; i++) {
            const float v = float(i * step) * side;
            const Vec2 p = camera.to_screen({upright ? v : 0, upright ? 0 : v}, Layer{}, width, height);
            lines.push_back({upright, std::floor(upright ? p.x : p.y), i * step % 16 == 0});
        }
    }
    return lines;
}

// ---- a coluna de escolhas ----
namespace look {
constexpr float Margin = 12, Gap = 6, Title = 22, Button = 32, Row = 27, Cell = 34, Wide = 300;
constexpr size_t MostRows = 6;                              // de camadas e de terrenos; o resto vem com a roda
}
MapDesk::Tray MapDesk::tray(Rect panel) const {
    using namespace look;
    Tray t;
    const float side = std::min(Wide, std::floor(panel.w * .45f)), x = panel.x + Margin, wide = side - 2 * Margin, bottom = panel.y + panel.h - Margin;
    t.all = {panel.x, panel.y, side, panel.h}, t.canvas = {panel.x + side, panel.y, panel.w - side, panel.h};
    if (wide < 60) return t;
    float y = panel.y + Margin;
    const float each = (wide - 3 * Gap) / 4;
    if (y + Button <= bottom) for (size_t i = 0; i < 4; i++) t.tools[i] = {x + float(i) * (each + Gap), y, each, Button};
    y += Button + Gap;
    const auto rows = [&](const std::vector<std::string>& ids, size_t skip, std::vector<Tray::Row>& to, bool eyes) {
        const size_t fit = std::min(ids.size(), MostRows), first = std::min(skip, ids.size() - fit);
        for (size_t i = first; i < first + fit && y + Row <= bottom; i++, y += Row) to.push_back({{x, y, wide, Row}, eyes ? Rect{x + wide - Row, y, Row, Row} : Rect{}, ids[i]});
    };
    if (y + Title <= bottom) t.layers_title = y;
    y += Title, rows(by_order(), first_layer, t.layers, true);
    if (y + Row <= bottom) t.add = {x, y, wide, Row};
    y += Row + Gap;
    if (!map().terrains.empty()) {
        std::vector<std::string> lands;
        for (const auto& [id, terrain] : map().terrains) lands.push_back(id);
        if (y + Title <= bottom) t.lands_title = y;
        y += Title, rows(lands, first_land, t.lands, false), y += Gap;
    }
    if (on_sheet < 1) return t;
    if (y + Title <= bottom) t.tiles_title = y;
    y += Title;
    const size_t across = size_t(std::max(wide / Cell, 1.f)), fit = bottom > y ? size_t((bottom - y) / Cell) : 0, all = (size_t(on_sheet) + across - 1) / across;
    for (size_t i = std::min(first_tile, all - std::min(fit, all)) * across, n = 0; i < size_t(on_sheet) && n < fit * across; i++, n++)
        t.tiles.push_back({{x + float(n % across) * Cell, y + float(n / across) * Cell, Cell - 2, Cell - 2}, int(i)});
    return t;
}
bool MapDesk::tap_tray(const Tray& t, float x, float y) {
    for (size_t i = 0; i < 3; i++) if (t.tools[i].has(x, y)) return cancel(), tool = Tool(i), true;
    if (t.tools[3].has(x, y)) return set_grid(!choice.grid), true;
    for (const Tray::Row& r : t.layers) {
        if (!map().layers.contains(r.id)) continue;         // a coluna é a do começo do quadro, e um desfazer no meio dele pode ter tirado a camada
        if (r.eye.has(x, y)) return show_layer(r.id, !map().layers.at(r.id).visible), true;
        if (r.box.has(x, y)) return choose_layer(r.id), true;
    }
    if (t.add.has(x, y)) return add_layer(), true;
    const auto take = [&](Ink i) { cancel(), ink = std::move(i), tool = tool == Eraser ? Pencil : tool; return true; };  // quem escolhe a tinta quer pintar
    for (const Tray::Row& r : t.lands) if (r.box.has(x, y)) return take({r.id, 0});
    for (const Tray::Tile& c : t.tiles) if (c.box.has(x, y)) return take({"", c.tile});
    return false;
}
void MapDesk::roll(const Tray& t, float x, float y, int down) {
    if (!t.all.has(x, y)) return;                           // o ponteiro está em outro painel, na mesma altura
    const auto turn = [&](size_t& first, size_t all, size_t shown) { first = size_t(std::clamp<int64_t>(int64_t(first) + down, 0, int64_t(all - std::min(all, shown)))); };
    if (t.tiles_title > 0 && y >= t.tiles_title) {
        if (t.tiles.empty()) return;
        size_t across = 1;
        while (across < t.tiles.size() && t.tiles[across].box.y == t.tiles[0].box.y) across++;
        turn(first_tile, (size_t(on_sheet) + across - 1) / across, (t.tiles.size() + across - 1) / across);
    } else if (t.lands_title > 0 && y >= t.lands_title) turn(first_land, map().terrains.size(), look::MostRows);
    else if (t.layers_title > 0 && y >= t.layers_title) turn(first_layer, map().layers.size(), look::MostRows);
}
}  // namespace atelie
