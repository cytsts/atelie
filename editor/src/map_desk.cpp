// SPDX-License-Identifier: MIT
#include "atelie/map_desk.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <utility>

namespace atelie {
static std::string place(const char* field, int x, int y) { return std::string(" ") + field + "=[" + std::to_string(x) + ", " + std::to_string(y) + "]"; }
static std::string worded(const char* field, const std::string& text) { return std::string(" ") + field + "=" + Value(text).write(); }  // o que a pessoa escreveu, com as aspas protegidas
static std::string quoted(const char* field, const std::string& id) { return std::string(" ") + field + "=\"" + id + "\""; }  // número fixo não tem aspas nem barra

MapDesk::MapDesk(TileMap map, int tiles_on_sheet) : editor(std::move(map)), on_sheet(tiles_on_sheet) {
    if (const auto all = by_order(); !all.empty()) choice.layer = all[0];
    if (!this->map().terrains.empty()) ink.terrain = this->map().terrains.begin()->first;
    settle();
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
    if (saved > now) saved = changed() ? Lost : now;        // o que foi gravado estava adiante, e vai sumir
    steps.resize(now), steps.push_back({choice, after, on_map}), now++;
    choice = std::move(after), settle();
    return true;
}
void MapDesk::settle() {
    if (!map().zones.contains(zone)) zone = map().zones.empty() ? 0 : map().zones.begin()->first;
    if (!map().passages.contains(passage)) passage.clear(), arriving = false;
    if (file.empty()) return;
    tree.maps.insert_or_assign(file, map().outline());
    const auto flaws = tree.flaws();
    wrong = flaws.empty() ? "" : "Na árvore: " + flaws[0] + (flaws.size() > 1 ? ". E mais " + std::to_string(flaws.size() - 1) + "." : ".");
}
bool MapDesk::changed() const {
    if (saved == Lost) return true;
    return std::any_of(steps.begin() + std::ptrdiff_t(std::min(now, saved)), steps.begin() + std::ptrdiff_t(std::max(now, saved)), [](const Step& s) { return s.on_map; });
}
void MapDesk::kept() { saved = now; }
void MapDesk::belongs(const std::string& name, MapTree all) { file = name, tree = std::move(all), settle(); }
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
    return choice = s.before, writing.clear(), settle(), true;
}
bool MapDesk::redo() {
    cancel();
    if (now == steps.size()) return false;
    const Step& s = steps[now++];
    if (s.on_map) editor.redo();
    return choice = s.after, writing.clear(), settle(), true;
}

// ---- o que o jogo entende ----
void MapDesk::turn_to(Page p) { drop(), open = p, notice.clear(); }
void MapDesk::drop() { cancel(), writing.clear(), framing = hanging = arriving = false; }
bool MapDesk::set_rule(const Ink& on) {
    cancel();
    const auto own = map().rules.find(on.tile);
    const TileRules now = !on.terrain.empty() ? map().terrains.at(on.terrain).rules : own == map().rules.end() ? TileRules{} : own->second;
    std::string line = "propriedade" + (on.terrain.empty() ? " azulejo=" + std::to_string(on.tile) : quoted("terreno", on.terrain));
    const auto shut = [&](int sides) { std::string all; for (int i = 0; i < 4; i++) if (sides >> i & 1) all += (all.empty() ? "\"" : ", \"") + std::string(SideNames[i]) + "\""; return " fecha=[" + all + "]"; };
    if (tool == Eraser) line += " fecha=[] dano=0 balcao=false escada=false marca=\"\"";
    else switch (trait) {
        case Wall: line += shut(now.shut == 15 ? 0 : 15); break;
        case Up: case Right: case Down: case Left: line += shut(now.shut ^ 1 << (trait - Up)); break;
        case Harm: line += " dano=" + std::to_string(now.harm == harm ? 0 : harm); break;
        case Counter: line += now.counter ? " balcao=false" : " balcao=true"; break;
        case Ladder: line += now.ladder ? " escada=false" : " escada=true"; break;
        case Mark:
            if (mark.empty()) return notice = "Escreva antes a marca, no campo da coluna.", false;
            line += worded("marca", now.mark == mark ? "" : mark);
    }
    if (!act({line}, choice)) return false;
    const std::string what = on.terrain.empty() ? "Azulejo " + std::to_string(on.tile) : "Terreno " + (map().terrains.at(on.terrain).name.empty() ? on.terrain : map().terrains.at(on.terrain).name);
    return notice = what + " mudado, em todo lugar em que aparece.", true;
}
bool MapDesk::add_zone() {
    cancel();
    int number = 1;
    while (map().zones.contains(number)) number++;
    if (!act({"regiao numero=" + std::to_string(number)}, choice)) return false;
    return zone = number, notice = "Região " + std::to_string(number) + " criada: pinte onde ela fica.", true;
}
bool MapDesk::deepen() {
    cancel();
    static constexpr double Depths[] = {1, .75, .5, .25, 0};
    const auto l = map().layers.find(choice.layer);
    if (l == map().layers.end()) return false;
    const auto now = std::find(std::begin(Depths), std::end(Depths), l->second.parallax[1]);
    const std::string next = Value(now == std::end(Depths) || now + 1 == std::end(Depths) ? 1. : now[1]).write();
    return act({"camada" + quoted("numero", choice.layer) + " paralaxe=[" + next + ", " + next + "]"}, choice);
}
bool MapDesk::loop(bool across) {
    cancel();
    const bool x = map().loops_x != across, y = map().loops_y != !across;  // troca só o sentido pedido
    std::string line = std::string("limites volta=[") + (x ? "\"x\"" : "") + (x && y ? ", " : "") + (y ? "\"y\"" : "") + "]";
    if (map().area.empty()) {
        const Cells all = map().bounds();
        if (all.empty()) return notice = "O mapa está vazio: pinte, ou diga o tamanho dele, antes de dar a volta.", false;
        line += " area=[" + std::to_string(all.x0) + ", " + std::to_string(all.y0) + ", " + std::to_string(all.x1) + ", " + std::to_string(all.y1) + "]";
    }
    return act({line}, choice);
}
bool MapDesk::arrive(const std::string& to, Spot at) {
    arriving = false;
    if (!map().passages.contains(passage)) return false;
    if (!act({"passagem" + quoted("numero", passage) + worded("para", to == file ? "" : to) + place("chega", at[0], at[1])}, choice)) return false;
    return notice = passage + " leva a " + (to.empty() || to == file ? "este mapa" : to) + ", em " + std::to_string(at[0]) + ", " + std::to_string(at[1]) + ".", true;
}
bool MapDesk::hang(const std::string& to) {
    hanging = false;
    return act({"pai" + worded("mapa", to == file ? "" : to)}, choice);
}
bool MapDesk::choose_file(const std::string& to) {
    if (!hanging) return wanted = to, true;
    if (to != file && tree.within(to, file)) return hanging = false, notice = to + " já fica dentro deste mapa.", true;
    return hang(to), true;
}

// ---- os campos ----
std::string MapDesk::field_text(const std::string& id) const {
    if (id == "dano") return std::to_string(harm);
    if (id == "palavra") return mark;
    const auto z = map().zones.find(zone);
    if (z == map().zones.end()) return "";
    if (id == "nome") return z->second.name;
    std::string all;
    for (const std::string& who : z->second.encounters) all += (all.empty() ? "" : ", ") + who;
    return all;
}
void MapDesk::open_field(const std::string& id) { cancel(), writing = id, written = field_text(id); }
void MapDesk::letters(const std::string& utf8) {
    for (const char c : utf8) {
        if (c != 8) { written += c; continue; }
        while (!written.empty() && (uint8_t(written.back()) & 0xC0) == 0x80) written.pop_back();
        if (!written.empty()) written.pop_back();
    }
}
bool MapDesk::enter() {
    const std::string id = writing, number = " numero=" + std::to_string(zone);
    if (id.empty()) return true;
    notice.clear();
    if (id == "dano") {
        int n = 0;
        const auto read = std::from_chars(written.data(), written.data() + written.size(), n);
        if (read.ec != std::errc() || read.ptr != written.data() + written.size() || n < 1 || n > MostHarm) return notice = "O dano é um número inteiro, de 1 a " + std::to_string(MostHarm) + ".", false;
        harm = n, trait = Harm;
    } else if (id == "palavra") mark = written, trait = Mark;
    else if (id == "nome") act({"regiao" + number + worded("nome", written)}, choice);
    else {                                                  // os encontros, separados por vírgula
        Value::Texts names;
        for (std::string_view left = written; !left.empty();) {
            const size_t comma = std::min(left.find(','), left.size());
            std::string_view one = left.substr(0, comma);
            left.remove_prefix(std::min(comma + 1, left.size()));
            while (one.starts_with(' ')) one.remove_prefix(1);
            while (one.ends_with(' ')) one.remove_suffix(1);
            if (!one.empty()) names.emplace_back(one);
        }
        act({"regiao" + number + " encontros=" + Value(std::move(names)).write()}, choice);
    }
    if (!notice.empty()) return false;
    return writing.clear(), true;
}

// ---- o ponteiro ----
std::optional<MapDesk::Spot> MapDesk::spot_at(Vec2 at) const {
    if (at.x < 0 || at.y < 0 || at.x >= float(width) || at.y >= float(height)) return {};
    const Vec2 p = camera.to_scene(at, sight(), width, height);
    const float x = std::floor(p.x / float(map().tiles.width)), y = std::floor(p.y / float(map().tiles.height));
    if (!(std::fabs(x) < float(MapReach)) || !(std::fabs(y) < float(MapReach))) return {};
    return Spot{int(x), int(y)};
}
bool MapDesk::ready() {
    if (open == Zones) return zone || tool == Eraser || (notice = "Não há região: crie uma para pintar.", false);
    const auto l = map().layers.find(choice.layer);
    if (l == map().layers.end()) return notice = "O mapa não tem camada: crie uma para pintar.", false;
    if (!l->second.visible) return notice = label(choice.layer) + " está escondida: mostre-a para pintar nela.", false;
    return true;
}
std::string MapDesk::line(const char* command, Spot s) const {
    if (open == Zones) return "marcar" + place("em", s[0], s[1]) + " regiao=" + std::to_string(tool == Eraser ? 0 : zone) + (tool == Bucket ? " balde=true" : "");
    std::string text = command + quoted("camada", choice.layer) + place("em", s[0], s[1]);
    if (tool != Eraser) text += ink.terrain.empty() ? " azulejo=" + std::to_string(ink.tile) : quoted("terreno", ink.terrain);
    return text;
}
bool MapDesk::fill(Vec2 at) {
    auto s = spot_at(at);
    if (s) map().wrap((*s)[0], (*s)[1]);
    return s && ready() && act({line("preencher", *s)}, choice) && (notice.clear(), true);
}
// O traço anda numa cópia do mapa, para se ver e se largar sem rastro; só quando é solto vira comando, e um passo só.
void MapDesk::begin() { stroke.emplace().map = map(), notice.clear(); }
void MapDesk::put(Spot s) {
    map().wrap(s[0], s[1]);                                 // no mapa que dá a volta, pinta-se em qualquer das vezes em que ele aparece
    if (!stroke->seen.insert(uint64_t(uint32_t(s[1])) << 32 | uint32_t(s[0])).second) return;
    stroke->spots.push_back(s);
    const Cells one{s[0], s[1], s[0], s[1]};
    if (open == Zones) stroke->map.paint_zone(one, tool == Eraser ? 0 : zone);
    else if (tool == Eraser) stroke->map.erase(choice.layer, one);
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
std::optional<MapDesk::Ink> MapDesk::under(Vec2 at) const {
    auto s = spot_at(at);
    if (!s) return {};
    map().wrap((*s)[0], (*s)[1]);
    for (const std::string& id : by_order()) {              // a da frente primeiro
        const TileLayer& l = map().layers.at(id);
        const int tile = l.at((*s)[0], (*s)[1]);
        if (!l.visible || !l.in_world() || tile == NoTile) continue;
        for (const auto& [land, t] : map().terrains) if (t.has(tile)) return Ink{land, 0};
        return Ink{"", tile};
    }
    return {};
}
bool MapDesk::once(Vec2 at) {
    if (open != Rules) return fill(at);
    const auto on = under(at);
    return on ? set_rule(*on) : (notice = "Não há azulejo ali.", false);
}
bool MapDesk::boxed() {
    Cells c = *box;
    box.reset();
    if (framing) return framing = false, act({"limites area=[" + std::to_string(c.x0) + ", " + std::to_string(c.y0) + ", " + std::to_string(c.x1) + ", " + std::to_string(c.y1) + "]"}, choice);
    const int wide = c.x1 - c.x0, tall = c.y1 - c.y0;
    map().wrap(c.x0, c.y0), c.x1 = c.x0 + wide, c.y1 = c.y0 + tall;
    std::string there;
    for (const auto& [id, p] : map().passages) if (map().covers(p.from, c.x0, c.y0)) there = id;
    if (tool == Eraser) return !there.empty() && act({"tirar" + quoted("passagem", there)}, choice) && (notice = there + " tirada.", true);
    if (!there.empty()) return passage = there, notice.clear(), false;
    int number = 1;
    while (map().passages.contains("passagem-" + std::to_string(number))) number++;
    const std::string id = "passagem-" + std::to_string(number);
    if (!act({"passagem" + quoted("numero", id) + place("em", c.x0, c.y0) + (c.count() > 1 ? place("ate", c.x1, c.y1) : "") + place("chega", c.x0, c.y0)}, choice)) return false;
    return passage = id, notice = id + " criada. Agora diga aonde ela leva, em Chegada.", true;
}
bool MapDesk::tap(Vec2 at) {
    cancel(), ignoring = false;
    if (open == Maps) {
        const auto s = spot_at(at);
        return s && (box = Cells{(*s)[0], (*s)[1], (*s)[0], (*s)[1]}, boxed());
    }
    if (open == Rules || tool == Bucket) return once(at);
    if (!spot_at(at) || !ready()) return false;
    return begin(), reach(at), finish();
}
bool MapDesk::drag(bool held, Vec2 from, Vec2 at, bool move) {
    if (!held) {
        if (shaky) pointed = std::exchange(shaky, {});
        ignoring = moving = false;
        return box ? boxed() : stroke && finish();
    }
    if (ignoring) return false;
    if (!moving && !stroke && !box) {                           // começou agora
        if (move) moving = true, was = from;
        else if (expecting && !framing) return ignoring = true, shaky = from, false;
        else if (open == Maps) {
            const auto s = spot_at(from);
            if (!s) return ignoring = true, false;
            box_from = *s, box.emplace();
        }
        else if (open == Rules || tool == Bucket) return ignoring = true, once(from);
        else if (!ready()) return ignoring = true, false;
        else begin(), reach(from);
    }
    if (moving) pan({at.x - was.x, at.y - was.y}), was = at;
    else if (box) {
        if (const auto s = spot_at(at)) box = Cells{std::min(box_from[0], (*s)[0]), std::min(box_from[1], (*s)[1]), std::max(box_from[0], (*s)[0]), std::max(box_from[1], (*s)[1])};
        else if (box->empty()) box = Cells{box_from[0], box_from[1], box_from[0], box_from[1]};  // saiu da tela: fica como estava
    }
    else reach(at);
    return false;
}
void MapDesk::cancel() {
    if (stroke || moving || box) ignoring = true;
    stroke.reset(), box.reset(), shaky.reset(), moving = false;
}

// ---- a vista ----
Layer MapDesk::sight() const {
    Layer l;
    const auto chosen = map().layers.find(choice.layer);
    if (open == Tiles && chosen != map().layers.end()) l.parallax = {float(chosen->second.parallax[0]), float(chosen->second.parallax[1])};
    return l;
}
Cells MapDesk::visible(const Layer& l) const {
    const Vec2 low = camera.to_scene({0, 0}, l, width, height), high = camera.to_scene({float(width), float(height)}, l, width, height);
    const auto at = [](float v, int side) { return int(std::clamp(std::floor(v / float(side)), float(-MapReach), float(MapReach - 1))); };
    return {at(low.x, map().tiles.width), at(low.y, map().tiles.height), at(high.x, map().tiles.width), at(high.y, map().tiles.height)};
}
Rect MapDesk::on_screen(const Cells& c) const {
    const float w = float(map().tiles.width), h = float(map().tiles.height);
    const Vec2 a = camera.to_screen({float(c.x0) * w, float(c.y0) * h}, sight(), width, height), b = camera.to_screen({float(c.x1 + 1) * w, float(c.y1 + 1) * h}, sight(), width, height);
    const float x0 = std::max(a.x, 0.f), y0 = std::max(a.y, 0.f), x1 = std::min(b.x, float(width)), y1 = std::min(b.y, float(height));
    return x1 > x0 && y1 > y0 ? Rect{x0, y0, x1 - x0, y1 - y0} : Rect{};
}
// As voltas do mapa em que o trecho de `low` a `high` encosta no que se vê, de `from` a `to`; sem volta, só a zero.
static std::pair<int, int> turns_seen(bool loops, int size, int low, int high, int from, int to) {
    const auto floor_div = [](int a, int b) { return a / b - (a % b < 0); };
    return loops ? std::pair{floor_div(from - high + size - 1, size), floor_div(to - low, size)} : std::pair{0, 0};
}
// A passagem aparece em cada vez que o mapa aparece: a que passa da emenda fica à vista dos dois lados dela. Primeiro todas onde estão escritas.
void MapDesk::add_doors(std::vector<Sign>& all, const Cells& see, float side) const {
    constexpr size_t MostRepeats = 4096;                    // de longe, um mapa pequeno se repete milhares de vezes
    const TileMap& m = shown();
    const bool turning = !m.area.empty() && !framing, x = m.loops_x && turning, y = m.loops_y && turning;
    const Cells& near = side >= 4 ? see : m.area;           // de longe não se ladrilha: só a parte que passou da emenda aparece também do outro lado
    const int across = m.area.x1 - m.area.x0 + 1, down = m.area.y1 - m.area.y0 + 1;
    const auto once = [&](Cells c) {                        // maior do que o mapa, cobriria a si mesma
        if (x) c.x1 = std::min(c.x1, c.x0 + across - 1);
        if (y) c.y1 = std::min(c.y1, c.y0 + down - 1);
        return c;
    };
    const auto put = [&](const std::string& id, const Cells& c, int dx, int dy) {
        all.push_back({.kind = Sign::Door, .cells = {c.x0 + dx, c.y0 + dy, c.x1 + dx, c.y1 + dy}, .text = id, .chosen = id == passage});
    };
    for (const auto& [id, p] : m.passages) put(id, once(p.from), 0, 0);
    const size_t most = all.size() + MostRepeats;
    if (x || y) for (const auto& [id, p] : m.passages) {
        const Cells c = once(p.from);
        const auto [x0, x1] = turns_seen(x, across, c.x0, c.x1, near.x0, near.x1);
        const auto [y0, y1] = turns_seen(y, down, c.y0, c.y1, near.y0, near.y1);
        for (int ty = y0; ty <= y1; ty++) for (int tx = x0; tx <= x1 && all.size() < most; tx++) if (tx || ty) put(id, c, x ? tx * across : 0, y ? ty * down : 0);
    }
}
std::vector<MapDesk::Sign> MapDesk::signs() const {
    std::vector<Sign> all;
    const TileMap& m = shown();
    const Cells see = visible(Layer{});
    const float side = float(std::min(m.tiles.width, m.tiles.height)) * camera.zoom;
    if (open == Rules && side >= 12) {                      // de mais longe não se leria, e custaria caro
        for (int y = see.y0; y <= see.y1; y++) for (int x = see.x0; x <= see.x1; x++) if (TileRules r = m.here(x, y); !(r == TileRules{})) all.push_back({.kind = Sign::Rule, .cells = {x, y, x, y}, .rules = std::move(r)});
    }
    if (open == Zones && side >= 4) for (int y = see.y0; y <= see.y1; y++) for (int x = see.x0; x <= see.x1;) {
        const int z = m.zone_at(x, y), from = x;            // os vizinhos da mesma região, numa fileira, vão juntos
        while (x <= see.x1 && m.zone_at(x, y) == z) x++;
        if (z) all.push_back({.kind = Sign::Zone, .cells = {from, y, x - 1, y}, .zone = z, .text = std::to_string(z), .chosen = z == zone});
    }
    if (open == Maps) {
        if (!m.area.empty()) all.push_back({.kind = Sign::Size, .cells = m.area});
        add_doors(all, see, side);
        if (box && !box->empty()) all.push_back({.kind = Sign::Box, .cells = *box});
    }
    std::erase_if(all, [&](const Sign& s) { return on_screen(s.cells).w <= 0; });
    return all;
}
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
    const Vec2 low = camera.to_scene({0, 0}, sight(), width, height), high = camera.to_scene({float(width), float(height)}, sight(), width, height);
    for (const bool upright : {true, false}) {
        const float side = float(upright ? map().tiles.width : map().tiles.height);
        const int step = side * camera.zoom >= 8 ? 1 : 16;
        if (side * camera.zoom * float(step) < 8) continue;
        const int first = int(std::ceil((upright ? low.x : low.y) / side / float(step))), last = int(std::floor((upright ? high.x : high.y) / side / float(step)));
        for (int i = first; i <= last; i++) {
            const float v = float(i * step) * side;
            const Vec2 p = camera.to_screen({upright ? v : 0, upright ? 0 : v}, sight(), width, height);
            lines.push_back({upright, std::floor(upright ? p.x : p.y), i * step % 16 == 0});
        }
    }
    return lines;
}

// ---- a coluna de escolhas ----
namespace look {
constexpr float Margin = 12, Gap = 6, Title = 22, Button = 32, Row = 27, Cell = 34, Wide = 300;
constexpr size_t MostRows = 6;                              // de cada lista; o resto vem com a roda
constexpr const char* Traits[] = {"parede", "fecha-cima", "fecha-direita", "fecha-baixo", "fecha-esquerda", "machuca", "balcao", "escada", "marca"};  // os botões, na ordem de `Trait`
}
std::string MapDesk::caption(const std::string& id) const {
    static const std::map<std::string, std::string> Plain{{"parede", "Parede"}, {"fecha-cima", "Fecha cima"}, {"fecha-direita", "Fecha direita"}, {"fecha-baixo", "Fecha baixo"}, {"fecha-esquerda", "Fecha esq."}, {"machuca", "Machuca"}, {"balcao", "Balcão"}, {"escada", "Escada"}, {"marca", "Marca"},
                                                          {"tamanho", "Tamanho"}, {"volta-x", "Volta lados"}, {"volta-y", "Volta alto"}};
    if (const auto i = Plain.find(id); i != Plain.end()) return i->second;
    const auto layer = map().layers.find(choice.layer);
    const auto door = map().passages.find(passage);
    if (id == "fundo" && layer != map().layers.end()) return layer->second.in_world() ? "Fundo: não" : "Fundo: " + Value(layer->second.parallax[0]).write();
    if (id == "dentro") return hanging ? "Clique no mapa de fora" : map().parent.empty() ? "Dentro de: nenhum" : "Dentro de: " + map().parent;
    if (door == map().passages.end()) return "";
    if (id == "chegada") return arriving ? "Clique onde se chega" : "Chegada: " + (door->second.to.empty() ? "aqui" : door->second.to) + ", " + std::to_string(door->second.x) + ", " + std::to_string(door->second.y);
    if (id == "olha") return "Chega olhando: " + (door->second.facing < 0 ? std::string("como estava") : std::string(SideNames[door->second.facing]));
    return "";
}
bool MapDesk::lit(const std::string& id) const {
    if (open == Rules) return id == look::Traits[trait];
    const auto layer = map().layers.find(choice.layer);
    return (id == "fundo" && layer != map().layers.end() && !layer->second.in_world()) || (id == "tamanho" && framing) || (id == "volta-x" && map().loops_x) || (id == "volta-y" && map().loops_y) || (id == "chegada" && arriving) || (id == "dentro" && hanging);
}
bool MapDesk::press(const std::string& id) {
    for (size_t i = 0; i < std::size(look::Traits); i++) if (open == Rules && id == look::Traits[i]) return cancel(), trait = Trait(i), tool = tool == Eraser ? Pencil : tool, notice.clear(), true;
    if (id == "fundo") return deepen(), true;
    if (id == "volta-x" || id == "volta-y") return loop(id == "volta-x"), true;
    if (id == "tamanho") return arriving = false, framing = !framing, notice = framing ? "Arraste um retângulo do tamanho do mapa." : "", true;
    if (id == "dentro") return hanging = !hanging, notice = hanging ? "Clique na árvore: este mapa fica dentro do que você escolher. Nele mesmo, fica solto." : "", true;
    if (id == "chegada" && map().passages.contains(passage)) return arriving = !arriving, notice = arriving ? "Clique onde se chega. Se for em outro mapa, abra-o antes na árvore." : "", true;
    if (id == "olha" && map().passages.contains(passage)) {
        const int next = map().passages.at(passage).facing + 1;
        return act({"passagem" + quoted("numero", passage) + quoted("olha", next > 3 ? "" : std::string(SideNames[next]))}, choice), true;
    }
    return false;
}
MapDesk::Tray MapDesk::tray(Rect panel) const {
    using namespace look;
    Tray t;
    const float side = std::min(Wide, std::floor(panel.w * .45f)), x = panel.x + Margin, wide = side - 2 * Margin, bottom = panel.y + panel.h - Margin;
    t.all = {panel.x, panel.y, side, panel.h}, t.canvas = {panel.x + side, panel.y, panel.w - side, panel.h};
    if (wide < 60) return t;
    float y = panel.y + Margin;
    const auto across = [&](float tall, size_t count, const auto& give) {  // uma fileira de `count` botões iguais
        const float each = (wide - float(count - 1) * Gap) / float(count);
        if (y + tall <= bottom) for (size_t i = 0; i < count; i++) give(i, Rect{x + float(i) * (each + Gap), y, each, tall});
        y += tall + Gap;
    };
    const auto buttons = [&](std::vector<std::string> ids) { across(Row, ids.size(), [&](size_t i, Rect r) { t.buttons.push_back({r, {}, ids[i]}); }); };
    const auto title = [&](const char* text, List list) { if (y + Title <= bottom) t.titles.push_back({y, text, list}); y += Title; };
    const auto rows = [&](const std::vector<std::string>& ids, List list, std::vector<Tray::Row>& to, bool eyes = false) {
        const size_t fit = std::min(ids.size(), MostRows), from = std::min(first[list], ids.size() - fit);
        for (size_t i = from; i < from + fit && y + Row <= bottom; i++, y += Row) to.push_back({{x, y, wide, Row}, eyes ? Rect{x + wide - Row, y, Row, Row} : Rect{}, ids[i]});
    };
    const auto field = [&](const char* name, const char* id) { title(name, Lists); if (y + Row <= bottom) t.fields.push_back({{x, y, wide, Row}, {}, id}); y += Row + Gap; };
    const auto keys = [](const auto& held) { std::vector<std::string> ids; for (const auto& [id, one] : held) ids.push_back(id); return ids; };
    across(Row, 4, [&](size_t i, Rect r) { t.pages[i] = r; });
    across(Button, 4, [&](size_t i, Rect r) { t.tools[i] = r; });
    if (open == Tiles) {
        title("Camadas, a da frente em cima", OfLayers), rows(by_order(), OfLayers, t.layers, true);
        across(Row, 2, [&](size_t i, Rect r) { if (!i) t.add = r; else if (!choice.layer.empty()) t.buttons.push_back({r, {}, "fundo"}); });
    } else if (open == Zones) {
        std::vector<std::string> numbers;
        for (const auto& [number, z] : map().zones) numbers.push_back(std::to_string(number));
        title("Regiões", OfZones), rows(numbers, OfZones, t.zones);
        across(Row, 1, [&](size_t, Rect r) { t.add = r; });
        if (zone) field("Nome da região", "nome"), field("Quem aparece nela, com vírgulas", "encontros");
        return t;
    } else if (open == Maps) {
        buttons({"tamanho", "volta-x", "volta-y"});
        title("Passagens: arraste no mapa para criar", OfDoors), rows(keys(map().passages), OfDoors, t.doors), y += Gap;
        if (!passage.empty()) buttons({"chegada"}), buttons({"olha"});
        const auto lines = tree.lines();
        std::vector<std::string> files;
        for (const MapTree::Line& l : lines) files.push_back(l.file);
        title("Mapas do projeto", OfFiles), rows(files, OfFiles, t.files), y += Gap;
        for (Tray::Row& r : t.files) for (const MapTree::Line& l : lines) if (l.file == r.id) r.depth = l.depth;
        buttons({"dentro"});
        return t;
    } else {
        for (size_t i = 0; i < std::size(Traits); i += 3) buttons({Traits[i], Traits[i + 1], Traits[i + 2]});
        if (trait == Harm) field("Quanto machuca", "dano");
        if (trait == Mark) field("A marca: uma palavra para o jogo", "palavra");
    }
    if (!map().terrains.empty()) title("Terrenos", OfLands), rows(keys(map().terrains), OfLands, t.lands), y += Gap;
    if (on_sheet < 1) return t;
    title("Azulejos da folha", OfTiles);
    const size_t each = size_t(std::max(wide / Cell, 1.f)), fit = bottom > y ? size_t((bottom - y) / Cell) : 0, all = (size_t(on_sheet) + each - 1) / each;
    for (size_t i = std::min(first[OfTiles], all - std::min(fit, all)) * each, n = 0; i < size_t(on_sheet) && n < fit * each; i++, n++)
        t.tiles.push_back({{x + float(n % each) * Cell, y + float(n / each) * Cell, Cell - 2, Cell - 2}, int(i)});
    return t;
}
// A coluna é a do começo do quadro, e um desfazer no meio dele pode ter tirado a camada, a região ou a passagem que ela ainda mostra.
bool MapDesk::tap_tray(const Tray& t, float x, float y) {
    for (size_t i = 0; i < 4; i++) if (t.pages[i].has(x, y)) return turn_to(Page(i)), true;
    for (size_t i = 0; i < 3; i++) if (t.tools[i].has(x, y)) return cancel(), tool = Tool(i), true;
    if (t.tools[3].has(x, y)) return set_grid(!choice.grid), true;
    for (const Tray::Row& r : t.buttons) if (r.box.has(x, y)) return press(r.id);
    for (const Tray::Row& r : t.fields) if (r.box.has(x, y)) return open_field(r.id), true;
    for (const Tray::Row& r : t.layers) {
        if (!map().layers.contains(r.id)) continue;
        if (r.eye.has(x, y)) return show_layer(r.id, !map().layers.at(r.id).visible), true;
        if (r.box.has(x, y)) return choose_layer(r.id), true;
    }
    for (const Tray::Row& r : t.zones) if (map().zones.contains(std::stoi(r.id)) && r.box.has(x, y)) return cancel(), zone = std::stoi(r.id), tool = tool == Eraser ? Pencil : tool, true;
    for (const Tray::Row& r : t.doors) if (map().passages.contains(r.id) && r.box.has(x, y)) return cancel(), passage = r.id, true;
    for (const Tray::Row& r : t.files) if (r.box.has(x, y)) return cancel(), choose_file(r.id);
    if (t.add.has(x, y)) return open == Zones ? add_zone() : add_layer(), true;
    const auto take = [&](Ink i) {                          // quem escolhe a tinta quer pintar; na página das regras, o clique já põe a regra nela
        if (open == Rules) return set_rule(i), true;
        return cancel(), ink = std::move(i), tool = tool == Eraser ? Pencil : tool, true;
    };
    for (const Tray::Row& r : t.lands) if (r.box.has(x, y)) return take({r.id, 0});
    for (const Tray::Tile& c : t.tiles) if (c.box.has(x, y)) return take({"", c.tile});
    return false;
}
void MapDesk::roll(const Tray& t, float x, float y, int down) {
    if (!t.all.has(x, y)) return;                           // o ponteiro está em outro painel, na mesma altura
    int list = Lists;
    for (const Tray::Title& title : t.titles) if (y >= title.y) list = title.list;
    const size_t sizes[Lists] = {map().layers.size(), map().terrains.size(), 0, map().zones.size(), map().passages.size(), tree.maps.size()};
    size_t all = list < Lists ? sizes[list] : 0, shown = look::MostRows;
    if (list == OfTiles) {
        size_t across = 1;
        while (across < t.tiles.size() && t.tiles[across].box.y == t.tiles[0].box.y) across++;
        all = t.tiles.empty() ? 0 : (size_t(on_sheet) + across - 1) / across, shown = (t.tiles.size() + across - 1) / across;
    }
    if (all) first[size_t(list)] = size_t(std::clamp<int64_t>(int64_t(first[size_t(list)]) + down, 0, int64_t(all - std::min(all, shown))));
}
}  // namespace atelie
