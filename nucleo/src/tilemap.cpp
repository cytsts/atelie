// SPDX-License-Identifier: MIT
#include "atelie/tilemap.h"

#include <charconv>
#include <climits>
#include <filesystem>
#include <set>
#include <tuple>

#include "atelie/image.h"
#include "map_words.h"
#include "reader.h"

namespace atelie {
using toml::control, toml::good_id, toml::inside, toml::utf8;
constexpr size_t MostFlaws = 20;
constexpr int Span = TileLayer::Span, Shift = 4;            // o pedaço de um lugar é `lugar >> Shift`, também nos negativos
static_assert(1 << Shift == Span);
// Os oito vizinhos, na ordem dos bits: a partir de cima e no sentido do relógio, com y para baixo.
constexpr int Steps[8][2] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};

// ---- a borda ----
// Um canto só muda o desenho quando os dois lados dele são do terreno: sem isso, a borda do lado já cobre o canto. Dos 256 jeitos sobram 47.
static constexpr unsigned trim(unsigned m) {
    if ((m & 5) != 5) m &= ~2u;
    if ((m & 20) != 20) m &= ~8u;
    if ((m & 80) != 80) m &= ~32u;
    if ((m & 65) != 65) m &= ~128u;
    return m & 255;
}
struct AroundTable { std::array<uint8_t, 256> index; std::array<uint8_t, 47> mask; };
static constexpr AroundTable Around = [] {                  // os 47, em ordem crescente do número dos vizinhos
    AroundTable t{};
    uint8_t made = 0;
    for (unsigned m = 0; m < 256; m++) {
        if (trim(m) == m) t.mask[made] = uint8_t(m), t.index[m] = made++;
        else t.index[m] = t.index[trim(m)];
    }
    return t;
}();
int sides_index(unsigned n) { return int((n & 1) | (n >> 1 & 2) | (n >> 2 & 4) | (n >> 3 & 8)); }
int around_index(unsigned n) { return Around.index[n & 255]; }
unsigned around_mask(int index) { return Around.mask[size_t(std::clamp(index, 0, 46))]; }

// ---- a grade ----
static bool within(int x, int y) { return x >= -MapReach && x < MapReach && y >= -MapReach && y < MapReach; }
static size_t spot(int x, int y) { return size_t((y & (Span - 1)) * Span + (x & (Span - 1))); }
int TileLayer::at(int x, int y) const {
    const auto i = held.find(key(x >> Shift, y >> Shift));
    return i == held.end() ? NoTile : i->second.tiles[spot(x, y)];
}
bool TileLayer::set(int x, int y, int tile, int* was) {
    if (!within(x, y) || tile < NoTile || tile > MostTile) return false;
    auto i = held.find(key(x >> Shift, y >> Shift));
    if (was) *was = i == held.end() ? NoTile : i->second.tiles[spot(x, y)];
    if (i == held.end()) {
        if (tile == NoTile) return false;
        i = held.emplace(key(x >> Shift, y >> Shift), Chunk{}).first;
    }
    int32_t& here = i->second.tiles[spot(x, y)];
    if (here == tile) return false;
    i->second.used += int(tile != NoTile) - int(here != NoTile), here = tile;
    if (!i->second.used) held.erase(i);                     // pedaço vazio não fica: dois mapas iguais têm os mesmos pedaços
    return true;
}

const Terrain* TileMap::terrain_of(int tile) const {
    if (tile != NoTile) for (const auto& [id, t] : terrains) if (t.has(tile)) return &t;
    return nullptr;
}
std::vector<Cells> TileMap::solid_blocks() const { return blocks([this](int tile) { return unsigned(rules_of(tile).shut); }, [](unsigned shut) { return shut == 15; }); }
std::vector<Cells> TileMap::blocks(const std::function<unsigned(int)>& says, const std::function<bool(unsigned)>& want) const {
    struct Place { int y, x; unsigned bits; };              // y antes, para a ordem ser a de quem lê
    std::vector<Place> places;
    std::unordered_map<int, unsigned> known;                // cada azulejo se pergunta uma vez, e não a cada lugar em que aparece
    const bool held = !area.empty();
    for (const auto& [id, layer] : layers) if (layer.in_world()) for (const auto& [key, chunk] : layer.chunks()) for (int i = 0; i < Span * Span; i++) {
        const int tile = chunk.tiles[size_t(i)], x = TileLayer::chunk_x(key) * Span + i % Span, y = TileLayer::chunk_y(key) * Span + i / Span;
        if (tile == NoTile || (held && loops_x && (x < area.x0 || x > area.x1)) || (held && loops_y && (y < area.y0 || y > area.y1))) continue;  // no mapa que dá a volta, só responde o que está em `area`
        const auto [it, fresh] = known.try_emplace(tile, 0);
        if (fresh) it->second = says(tile);
        if (it->second) places.push_back({y, x, it->second});
    }
    std::sort(places.begin(), places.end(), [](const Place& a, const Place& b) { return a.y != b.y ? a.y < b.y : a.x < b.x; });
    size_t kept = 0;
    for (size_t i = 0; i < places.size();) {                // as camadas se somam, e cada lugar entra uma vez só
        Place one = places[i];
        while (++i < places.size() && places[i].y == one.y && places[i].x == one.x) one.bits |= places[i].bits;
        if (want(one.bits)) places[kept++] = one;
    }
    places.resize(kept);

    std::vector<Cells> all;
    std::map<std::pair<int, int>, size_t> above;            // pelo começo e fim da fileira, o último retângulo com essa largura
    for (size_t i = 0; i < places.size();) {
        const int y = places[i].y, x0 = places[i].x;
        int x1 = x0;
        while (++i < places.size() && places[i].y == y && places[i].x == x1 + 1) x1++;
        const auto [it, fresh] = above.try_emplace({x0, x1}, all.size());
        if (!fresh && all[it->second].y1 == y - 1) { all[it->second].y1 = y; continue; }
        it->second = all.size();
        all.push_back({x0, y, x1, y});
    }
    return all;
}
Cells TileMap::bounds() const {
    Cells b{INT_MAX, INT_MAX, INT_MIN, INT_MIN};
    for (const auto& [id, layer] : layers) for (const auto& [key, chunk] : layer.chunks()) {
        const int left = TileLayer::chunk_x(key) * Span, top = TileLayer::chunk_y(key) * Span;
        if (left >= b.x0 && left + Span - 1 <= b.x1 && top >= b.y0 && top + Span - 1 <= b.y1) continue;  // já está dentro: não muda nada
        for (int i = 0; i < Span * Span; i++) if (chunk.tiles[size_t(i)] != NoTile) {
            const int x = left + i % Span, y = top + i / Span;
            b = {std::min(b.x0, x), std::min(b.y0, y), std::max(b.x1, x), std::max(b.y1, y)};
        }
    }
    return b.x1 < b.x0 ? Cells{} : b;
}

// ---- pintar ----
// O miolo de todas as operações. `inside` diz os lugares que recebem a tinta: o azulejo `tile` ou, se `land` vier, esse terreno. Em volta deles,
// quem é de terreno tem a borda acertada. Cada lugar é escrito uma vez só, já com o azulejo final: para saber de que terreno um vizinho vai
// ser, olha-se a tinta, se ele está dentro, e a grade, se está fora.
template <class Inside> static size_t spread(const TileMap& map, TileLayer& layer, Cells box, const Inside& inside, int tile, const Terrain* land, std::vector<Edit>* log) {
    size_t changed = 0;
    const auto put = [&](int x, int y, int now) {
        int was = NoTile;
        if (!layer.set(x, y, now, &was)) return;
        changed++;
        if (log) log->push_back({x, y, was, now});
    };
    for (int y = box.y0 - 1; y <= box.y1 + 1; y++) for (int x = box.x0 - 1; x <= box.x1 + 1; x++) {
        const bool in = inside(x, y);
        if (in && !land) { put(x, y, tile); continue; }
        const Terrain* t = land;
        if (!in) {                                          // de fora, só quem encosta no que foi pintado: o resto fica como a pessoa deixou
            bool beside = false;
            for (int k = 0; k < 8 && !beside; k++) beside = inside(x + Steps[k][0], y + Steps[k][1]);
            t = beside ? map.terrain_of(layer.at(x, y)) : nullptr;
        }
        if (!t || (t->rule == Terrain::One && !in)) continue;
        unsigned same = 0;
        if (t->rule != Terrain::One) for (unsigned k = 0; k < 8; k++) {
            const int nx = x + Steps[k][0], ny = y + Steps[k][1];
            same |= unsigned(inside(nx, ny) ? (land ? land == t : t->has(tile)) : t->has(layer.at(nx, ny))) << k;
        }
        put(x, y, t->first + (t->rule == Terrain::Around ? around_index(same) : sides_index(same)));
    }
    return changed;
}
static Cells reachable(Cells a) { return {std::max(a.x0, -MapReach), std::max(a.y0, -MapReach), std::min(a.x1, MapReach - 1), std::min(a.y1, MapReach - 1)}; }
static std::vector<Edit>* into(Edits* log, std::string_view layer) { return log ? &(*log)[std::string(layer)] : nullptr; }

size_t TileMap::paint(std::string_view id, Cells area, int tile, Edits* log) {
    const auto layer = layers.find(id);
    area = reachable(area);
    if (layer == layers.end() || area.count() == 0 || area.count() > MostAtOnce || tile < NoTile || tile > MostTile) return 0;
    size_t changed = 0;
    for (const Cells& part : turned(area)) changed += spread(*this, layer->second, part, [&](int x, int y) { return part.has(x, y); }, tile, nullptr, into(log, id));
    return changed;
}
size_t TileMap::paint_terrain(std::string_view id, Cells area, std::string_view terrain, Edits* log) {
    const auto layer = layers.find(id);
    const auto land = terrains.find(terrain);
    area = reachable(area);
    if (layer == layers.end() || land == terrains.end() || area.count() == 0 || area.count() > MostAtOnce) return 0;
    size_t changed = 0;
    for (const Cells& part : turned(area)) changed += spread(*this, layer->second, part, [&](int x, int y) { return part.has(x, y); }, NoTile, &land->second, into(log, id));
    return changed;
}
// Os lugares que o balde alcança dentro de `all`, a partir de um, andando só pelos lados: pelo canto, ele vazaria de uma área fechada.
struct Soaked {
    Cells all, box;
    std::vector<uint8_t> taken;
    uint8_t& mark(int x, int y) { return taken[size_t(y - all.y0) * size_t(all.x1 - all.x0 + 1) + size_t(x - all.x0)]; }
};
template <class Alike> static Soaked soak(Cells all, int x, int y, const Alike& alike) {
    Soaked s{all, {x, y, x, y}, std::vector<uint8_t>(all.count())};
    std::vector<std::pair<int, int>> next{{x, y}};
    s.mark(x, y) = 1;
    while (!next.empty()) {
        const auto [px, py] = next.back();
        next.pop_back();
        s.box = {std::min(s.box.x0, px), std::min(s.box.y0, py), std::max(s.box.x1, px), std::max(s.box.y1, py)};
        for (int k = 0; k < 8; k += 2) {
            const int nx = px + Steps[k][0], ny = py + Steps[k][1];
            if (all.has(nx, ny) && !s.mark(nx, ny) && alike(nx, ny)) s.mark(nx, ny) = 1, next.push_back({nx, ny});
        }
    }
    return s;
}
size_t TileMap::flood(std::string_view id, int x, int y, int tile, const Terrain* land, Edits* log) {
    const auto found = layers.find(id);
    const Cells all = bounds();
    wrap(x, y);
    if (found == layers.end() || !all.has(x, y) || all.count() > MostAtOnce || tile < NoTile || tile > MostTile) return 0;
    TileLayer& layer = found->second;
    const int start = layer.at(x, y);
    const Terrain* kind = terrain_of(start);                // num terreno, o balde não liga para qual borda cada lugar tem
    Soaked s = soak(all, x, y, [&](int px, int py) { const int t = layer.at(px, py); return kind ? kind->has(t) : t == start; });
    return spread(*this, layer, s.box, [&](int px, int py) { return all.has(px, py) && s.mark(px, py); }, tile, land, into(log, id));
}
size_t TileMap::fill(std::string_view layer, int x, int y, int tile, Edits* log) { return flood(layer, x, y, tile, nullptr, log); }
size_t TileMap::fill_terrain(std::string_view layer, int x, int y, std::string_view terrain, Edits* log) {
    const auto land = terrains.find(terrain);
    return land == terrains.end() ? 0 : flood(layer, x, y, NoTile, &land->second, log);
}
// As regiões: a mesma grade e o mesmo balde, sem borda a acertar.
static size_t put_zone(TileLayer& grid, Cells box, int zone, Edits* log, const auto& inside) {
    std::vector<Edit>* const list = into(log, OnZones);
    size_t changed = 0;
    for (int y = box.y0; y <= box.y1; y++) for (int x = box.x0; x <= box.x1; x++) {
        int was = NoTile;
        const int now = zone ? zone : NoTile;
        if (!inside(x, y) || !grid.set(x, y, now, &was)) continue;
        changed++;
        if (list) list->push_back({x, y, was, now});
    }
    return changed;
}
size_t TileMap::paint_zone(Cells box, int zone, Edits* log) {
    box = reachable(box);
    if (box.count() == 0 || box.count() > MostAtOnce || zone < 0 || zone > MostZone) return 0;
    size_t changed = 0;
    for (const Cells& part : turned(box)) changed += put_zone(zoned, part, zone, log, [](int, int) { return true; });
    return changed;
}
size_t TileMap::fill_zone(int x, int y, int zone, Edits* log) {
    const Cells all = bounds();
    wrap(x, y);
    if (!all.has(x, y) || all.count() > MostAtOnce || zone < 0 || zone > MostZone) return 0;
    Soaked s = soak(all, x, y, [&, start = zoned.at(x, y)](int px, int py) { return zoned.at(px, py) == start; });
    return put_zone(zoned, s.box, zone, log, [&](int px, int py) { return s.mark(px, py) != 0; });
}
void TileMap::replay(const Edits& edits, bool back) {
    for (const auto& [id, list] : edits) {
        const auto layer = layers.find(id);
        TileLayer* const grid = id == OnZones ? &zoned : layer == layers.end() ? nullptr : &layer->second;
        if (!grid) continue;                                // a camada saiu, e os azulejos dela foram junto
        if (back) for (auto e = list.rbegin(); e != list.rend(); ++e) grid->set(e->x, e->y, e->was);
        else for (const Edit& e : list) grid->set(e.x, e.y, e.now);
    }
}

// ---- conferir ----
static bool good_file(std::string_view s) { return utf8(s) && inside(s); }  // a partir da pasta do projeto
constexpr const char* BadId = "o número tem só minúsculas sem acento, algarismos, - e _, e começa por letra";
Flaws TileMap::flaws() const {
    Flaws out;
    const auto wrong = [&](std::string piece, std::string field, std::string what) { out.push_back({std::move(piece), std::move(field), std::move(what)}); };
    for (std::string_view left = heading; !left.empty();) {
        const size_t end = left.find('\n');
        const std::string_view line = left.substr(0, end);
        if (end == left.npos || (!line.empty() && line[0] != '#') || !utf8(line) || std::any_of(line.begin(), line.end(), control)) { wrong("", "", "no topo só vão linhas de comentário, começadas por # e em UTF-8"); break; }
        left.remove_prefix(end + 1);
    }
    if (!utf8(name)) wrong("mapa", "nome", "o texto não é UTF-8");
    if (!utf8(note)) wrong("mapa", "nota", "o texto não é UTF-8");
    if (!tiles.file.empty() && !good_file(tiles.file)) wrong("mapa", "folha.arquivo", "é o caminho da folha a partir da pasta do projeto, como \"arte/chao.png\", sem .. nem barra no começo");
    if (tiles.width < 1 || tiles.width > 4096 || tiles.height < 1 || tiles.height > 4096) wrong("mapa", "folha.azulejo", "a largura e a altura vão de 1 a 4096 pontos");
    if (tiles.columns < 1 || tiles.columns > MostTile + 1) wrong("mapa", "folha.colunas", "vai de 1 a " + std::to_string(MostTile + 1));
    if (tiles.margin < 0 || tiles.margin > 4096) wrong("mapa", "folha.beira", "vai de 0 a 4096 pontos");
    if (tiles.gap < 0 || tiles.gap > 4096) wrong("mapa", "folha.espaco", "vai de 0 a 4096 pontos");
    const auto good_map = [](const std::string& file) { return good_file(file) && file.ends_with(".mapa.toml"); };
    constexpr const char* MapFile = "é o caminho de um mapa a partir da pasta do projeto, como \"casa.mapa.toml\", sem .. nem barra no começo";
    const auto far = [](const Cells& c) { return c.empty() || !within(c.x0, c.y0) || !within(c.x1, c.y1); };
    const auto check_rules = [&](const std::string& piece, const TileRules& r) {
        if (r.harm < 0 || r.harm > MostHarm) wrong(piece, "dano", "vai de 0 a " + std::to_string(MostHarm));
        if (!utf8(r.mark)) wrong(piece, "marca", "o texto não é UTF-8");
    };
    if (!parent.empty() && !good_map(parent)) wrong("mapa", "pai", MapFile);
    if (area != Cells{} && far(area)) wrong("mapa", "area", "é [x, y, x, y]: o canto de cima à esquerda e o de baixo à direita, que entram junto, dentro do alcance do mapa");
    if ((loops_x || loops_y) && area.empty()) wrong("mapa", "volta", "para dar a volta, o mapa precisa dizer o tamanho, em area");
    std::vector<std::pair<int, std::string_view>> groups;
    for (const auto& [id, t] : terrains) {
        if (!good_id(id)) wrong("terreno." + id, "", BadId);
        if (!utf8(t.name)) wrong("terreno." + id, "nome", "o texto não é UTF-8");
        check_rules("terreno." + id, t.rules);
        if (t.first < 0 || t.first > MostTile + 1 - t.tiles()) wrong("terreno." + id, "primeiro", "vai de 0 a " + std::to_string(MostTile + 1 - t.tiles()) + ": o grupo tem " + std::to_string(t.tiles()) + " azulejos seguidos");
        else groups.emplace_back(t.first, id);
    }
    std::sort(groups.begin(), groups.end());
    for (size_t i = 1; i < groups.size(); i++) {
        const Terrain& before = terrains.find(groups[i - 1].second)->second;
        if (before.first + before.tiles() > groups[i].first) wrong("terreno." + std::string(groups[i].second), "primeiro", "os azulejos de " + std::to_string(before.first) + " a " + std::to_string(before.first + before.tiles() - 1) + " já são do terreno " + std::string(groups[i - 1].second));
    }
    for (const auto& [id, layer] : layers) {
        if (!good_id(id)) wrong("camada." + id, "", BadId);
        if (!utf8(layer.name)) wrong("camada." + id, "nome", "o texto não é UTF-8");
        if (layer.order < -MapReach || layer.order > MapReach) wrong("camada." + id, "ordem", "vai de -" + std::to_string(MapReach) + " a " + std::to_string(MapReach));
        for (const double p : layer.parallax) if (!(p >= 0 && p <= MostParallax)) { wrong("camada." + id, "paralaxe", "cada número vai de 0 a " + Value(MostParallax).write()); break; }
    }
    for (const auto& [tile, r] : rules) {
        if (tile < 0 || tile > MostTile) wrong("azulejo." + std::to_string(tile), "", "o número do azulejo vai de 0 a " + std::to_string(MostTile));
        check_rules("azulejo." + std::to_string(tile), r);
    }
    for (const auto& [number, z] : zones) {
        const std::string piece = "regiao." + std::to_string(number);
        if (number < 1 || number > MostZone) wrong(piece, "", "o número da região vai de 1 a " + std::to_string(MostZone));
        if (!utf8(z.name)) wrong(piece, "nome", "o texto não é UTF-8");
        if (std::any_of(z.encounters.begin(), z.encounters.end(), [](const std::string& e) { return e.empty() || !utf8(e); })) wrong(piece, "encontros", "é uma lista de nomes, nenhum vazio, em UTF-8");
    }
    std::set<int> unknown;
    for (const auto& [key, chunk] : zoned.chunks()) for (const int z : chunk.tiles) if (z != NoTile && !zones.contains(z)) unknown.insert(z);
    for (const int z : unknown) wrong("regioes", "", "há lugares da região " + std::to_string(z) + ", e não há [regiao." + std::to_string(z) + "]");
    if (passages.size() > MostPassages) wrong("mapa", "", "são " + std::to_string(passages.size()) + " passagens, e cabem " + std::to_string(MostPassages));
    else for (auto p = passages.begin(); p != passages.end(); ++p) {
        const std::string piece = "passagem." + p->first;
        const Cells& c = p->second.from;
        if (!good_id(p->first)) wrong(piece, "", BadId);
        if (far(c)) wrong(piece, "em", "é [x, y], e ate é o outro canto, para baixo e para a direita, dentro do alcance do mapa");
        if (!p->second.to.empty() && !good_map(p->second.to)) wrong(piece, "para", MapFile);
        if (!within(p->second.x, p->second.y)) wrong(piece, "chega", "fica fora do alcance do mapa");
        for (auto q = passages.begin(); q != p; ++q) if (meet(q->second.from, c)) { wrong(piece, "em", "um lugar dela já é da passagem " + q->first); break; }
    }
    return out;
}

// ---- gravar ----
static std::string quoted(const std::string& text) { return Value(text).write(); }
static std::string spot_text(int x, int y) { return "[" + std::to_string(x) + ", " + std::to_string(y) + "]"; }
static std::string written(const TileRules& r) {
    std::string s;
    if (r.shut) s += "fecha = " + words::sides(r.shut).write() + "\n";
    if (r.harm) s += "dano = " + std::to_string(r.harm) + "\n";
    if (r.counter) s += "balcao = true\n";
    if (r.ladder) s += "escada = true\n";
    if (!r.mark.empty()) s += "marca = " + quoted(r.mark) + "\n";
    return s;
}
// Uma linha por fileira de cada pedaço, de cima para baixo e da esquerda para a direita: mudar um azulejo muda só a linha dele.
static std::string written(const TileLayer& layer) {
    std::string s;
    std::vector<uint64_t> keys;
    for (const auto& [key, chunk] : layer.chunks()) keys.push_back(key);
    std::sort(keys.begin(), keys.end(), [](uint64_t a, uint64_t b) { return std::pair(TileLayer::chunk_y(a), TileLayer::chunk_x(a)) < std::pair(TileLayer::chunk_y(b), TileLayer::chunk_x(b)); });
    for (size_t from = 0, to = 0; from < keys.size(); from = to) {
        while (to < keys.size() && TileLayer::chunk_y(keys[to]) == TileLayer::chunk_y(keys[from])) to++;
        for (int row = 0; row < Span; row++) for (size_t k = from; k < to; k++) {
            const int32_t* tiles = &layer.chunks().at(keys[k]).tiles[size_t(row * Span)];
            int last = Span - 1;
            while (last >= 0 && tiles[last] == NoTile) last--;  // o vazio do fim não se escreve
            if (last < 0) continue;
            s += "y" + std::to_string(TileLayer::chunk_y(keys[k]) * Span + row) + ".x" + std::to_string(TileLayer::chunk_x(keys[k]) * Span) + " = [";
            for (int i = 0; i <= last; i++) s += (i ? ", " : "") + std::to_string(tiles[i]);
            s += "]\n";
        }
    }
    return s;
}
std::string TileMap::write() const {
    std::string s = heading + "[mapa]\nformato = " + std::to_string(Format) + "\n";
    if (!name.empty()) s += "nome = " + quoted(name) + "\n";
    if (!note.empty()) s += "nota = " + quoted(note) + "\n";
    if (!tiles.file.empty()) s += "folha.arquivo = " + quoted(tiles.file) + "\n";
    s += "folha.azulejo = [" + std::to_string(tiles.width) + ", " + std::to_string(tiles.height) + "]\nfolha.colunas = " + std::to_string(tiles.columns) + "\nfolha.beira = " + std::to_string(tiles.margin) + "\nfolha.espaco = " + std::to_string(tiles.gap) + "\n";
    if (!parent.empty()) s += "pai = " + quoted(parent) + "\n";
    if (!area.empty()) s += "area = " + Value(Value::Numbers{double(area.x0), double(area.y0), double(area.x1), double(area.y1)}).write() + "\n";
    if (loops_x || loops_y) s += "volta = " + words::loops(loops_x, loops_y).write() + "\n";
    for (const auto& [id, t] : terrains) {
        s += "\n[terreno." + id + "]\n";
        if (!t.name.empty()) s += "nome = " + quoted(t.name) + "\n";
        s += "regra = \"" + std::string(RuleNames[t.rule]) + "\"\nprimeiro = " + std::to_string(t.first) + "\n";
        if (t.solid) s += "solido = true\n";
        s += written(t.rules);
    }
    for (const auto& [tile, r] : rules) if (!(r == TileRules{})) s += "\n[azulejo." + std::to_string(tile) + "]\n" + written(r);
    for (const auto& [number, z] : zones) {
        s += "\n[regiao." + std::to_string(number) + "]\n";
        if (!z.name.empty()) s += "nome = " + quoted(z.name) + "\n";
        if (!z.encounters.empty()) s += "encontros = " + Value(z.encounters).write() + "\n";
    }
    for (const auto& [id, p] : passages) {
        s += "\n[passagem." + id + "]\nem = " + spot_text(p.from.x0, p.from.y0) + "\n";
        if (p.from.count() > 1) s += "ate = " + spot_text(p.from.x1, p.from.y1) + "\n";
        if (!p.to.empty()) s += "para = " + quoted(p.to) + "\n";
        s += "chega = " + spot_text(p.x, p.y) + "\n";
        if (p.facing >= 0 && p.facing < 4) s += "olha = \"" + std::string(SideNames[p.facing]) + "\"\n";
    }
    for (const auto& [id, layer] : layers) {
        s += "\n[camada." + id + "]\n";
        if (!layer.name.empty()) s += "nome = " + quoted(layer.name) + "\n";
        s += "ordem = " + std::to_string(layer.order) + "\n";
        if (!layer.visible) s += "visivel = false\n";
        if (!layer.in_world()) s += "paralaxe = " + Value(Value::Numbers{layer.parallax[0], layer.parallax[1]}).write() + "\n";
        s += written(layer);
    }
    if (!zoned.chunks().empty()) s += "\n[regioes]\n" + written(zoned);
    return s;
}
bool TileMap::save(const std::string& path, Flaws& out) const {
    out = flaws();
    if (!out.empty()) return false;
    const std::string s = write();
    if (save_file(path, s.data(), s.size())) return true;
    out.push_back({"", "", "não consegui gravar " + path});
    return false;
}

// ---- ler ----
constexpr const char* Lost = "comentário aqui se perderia ao gravar: ponha o texto no campo nota do [mapa]";
constexpr const char* BadRow = "a fileira se escreve y0.x16 = [1, 2, 3]: a fileira, e o lugar em que o pedaço começa, que é múltiplo de 16";
static void space(std::string_view& s) { while (!s.empty() && (s[0] == ' ' || s[0] == '\t')) s.remove_prefix(1); }
// O número de um azulejo ou de uma região, no nome da tabela: um jeito só de escrever, sem zero à esquerda. -1 se não serve.
static int table_number(std::string_view text, int least, int most) {
    int n = -1;
    const auto read = std::from_chars(text.data(), text.data() + text.size(), n);
    return !text.empty() && read.ec == std::errc() && read.ptr == text.data() + text.size() && std::to_string(n) == text && n >= least && n <= most ? n : -1;
}
// De "y-3.x16" tira a fileira e o começo do pedaço. Um jeito só de escrever cada número: sem +, sem zero à esquerda e sem -0.
static bool row_key(std::string_view key, int& x, int& y) {
    const auto whole = [&](int& to) {
        const size_t first = key.starts_with('-');
        size_t n = first;
        while (n < key.size() && key[n] >= '0' && key[n] <= '9') n++;
        if (n == first || n - first > 7 || (key[first] == '0' && (n - first > 1 || first))) return false;
        std::from_chars(key.data(), key.data() + n, to), key.remove_prefix(n);
        return true;
    };
    if (!key.starts_with('y')) return false;
    key.remove_prefix(1);
    if (!whole(y) || !key.starts_with(".x")) return false;
    key.remove_prefix(2);
    return whole(x) && key.empty();
}

std::optional<TileMap> TileMap::read(std::string_view text, Flaws& out) {
    out.clear();
    TileMap map;
    std::map<std::string, int, std::less<>> lines;          // onde cada tabela e cada campo dela foi escrito
    std::string table;                                      // a tabela em que estamos: mapa, terreno.grama, camada.chao
    Terrain* land = nullptr;
    TileLayer* layer = nullptr;                             // uma camada, ou a grade das regiões
    TileRules* meaning = nullptr;                           // de um azulejo ou, junto com `land`, de um terreno
    Zone* zone = nullptr;
    Passage* door = nullptr;
    bool head = false;
    double format = 0;
    int n = 0;
    const auto wrong = [&](std::string field, std::string what) { out.push_back({table, std::move(field), std::move(what), n}); };
    if (text.starts_with("\xEF\xBB\xBF")) { out.push_back({"", "", "o arquivo começa com uma marca invisível, a BOM: grave em UTF-8 sem ela", 1}); return std::nullopt; }
    for (std::string_view rest = text; !rest.empty();) {
        const size_t end = std::min(rest.find('\n'), rest.size());
        std::string_view s = rest.substr(0, end);
        rest.remove_prefix(std::min(end + 1, rest.size())), n++;
        if (s.ends_with('\r')) s.remove_suffix(1);
        const std::string_view whole = s;
        space(s);
        if (s.empty()) { if (lines.empty() && !map.heading.empty()) map.heading += "\n"; continue; }
        if (!utf8(whole)) { wrong("", "a linha não é UTF-8"); continue; }
        if (s[0] == '#') {
            if (!lines.empty()) wrong("", Lost);
            else if (std::any_of(whole.begin(), whole.end(), control)) wrong("", "há no comentário uma letra de controle");
            else map.heading += std::string(s) + "\n";
            continue;
        }
        if (s.starts_with("<<<<<<<") || s.starts_with("=======") || s.starts_with(">>>>>>>")) { wrong("", "sobrou aqui uma briga do git: escolha um dos lados"); continue; }
        if (s[0] == '[') {
            const size_t close = s.find(']');
            const std::string name(s.substr(1, close == s.npos ? s.npos : close - 1)), id = name.find('.') == name.npos ? "" : name.substr(name.find('.') + 1);
            std::string_view after = close == s.npos ? s : s.substr(close + 1);
            space(after), head = false, land = nullptr, layer = nullptr, meaning = nullptr, zone = nullptr, door = nullptr;
            const bool is_land = name.starts_with("terreno."), is_layer = name.starts_with("camada."), is_door = name.starts_with("passagem."), is_zones = name == "regioes";
            const int tile = name.starts_with("azulejo.") ? table_number(id, 0, MostTile) : -1, number = name.starts_with("regiao.") ? table_number(id, 1, MostZone) : -1;
            if (!after.empty() || !(name == "mapa" || is_zones || tile >= 0 || number >= 0 || ((is_land || is_layer || is_door) && good_id(id)))) {
                table.clear(), lines.emplace("?", n);
                wrong("", "aqui vai uma linha só com [mapa], [terreno.numero-dele] ou [camada.numero-dela]: minúsculas sem acento, algarismos, - e _. Ou [passagem.numero-dela], do mesmo jeito, [azulejo.83], [regiao.3] e [regioes]");
                continue;
            }
            table = name;
            const auto [was, fresh] = lines.emplace(name, n);
            if (!fresh) { wrong("", "já está na linha " + std::to_string(was->second) + ": junte as duas, ou dê outro número a uma"); continue; }
            if (is_land) land = &map.terrains[id], meaning = &land->rules;
            else if (is_layer) layer = &map.layers[id];
            else if (is_zones) layer = &map.zoned;
            else if (is_door) door = &map.passages[id];
            else if (tile >= 0) meaning = &map.rules[tile];
            else if (number >= 0) zone = &map.zones[number];
            else head = true;
            continue;
        }
        const size_t stop = std::min(s.find_first_of(" \t="), s.size());
        const std::string field(s.substr(0, stop));
        s.remove_prefix(stop), space(s);
        if (s.empty() || s[0] != '=') { wrong("", "não entendi a linha: ela é [mapa], [terreno.numero], [camada.numero] ou campo = valor"); continue; }
        if (lines.empty()) { wrong(field, "antes dos campos vem a linha [mapa]"); continue; }
        s.remove_prefix(1), space(s);
        std::string why;
        const auto value = Value::read(s, why);
        space(s);
        if (!value) { wrong(field, why); continue; }
        if (!s.empty()) { wrong(field, s[0] == '#' ? Lost : "sobrou algo depois do valor"); continue; }
        if (!head && !land && !layer && !meaning && !zone && !door) continue;             // a tabela já foi recusada
        const auto [was, fresh] = lines.emplace(table + " " + field, n);
        if (!fresh) { wrong(field, "o campo já está na linha " + std::to_string(was->second)); continue; }

        const auto* number = value->as<double>();
        const auto* list = value->as<Value::Numbers>();
        const auto count = [](const double* v, int least, int most) { return v && *v == std::floor(*v) && *v >= least && *v <= most; };
        const auto whole_number = [&](int& to) { if (count(number, -INT_MAX, INT_MAX)) to = int(*number); else wrong(field, "é um número inteiro, sem vírgula"); };
        const auto phrase = [&](std::string& to) {
            const auto* word = value->as<std::string>();
            if (!word) wrong(field, "é um \"texto\"");
            else if (word->empty()) wrong(field, "está vazio: tire a linha");
            else to = *word;
        };
        const auto truth = [&](bool& to) { if (const auto* yes = value->as<bool>()) to = *yes; else wrong(field, "é true ou false"); };
        const auto spot = [&](int& x, int& y) {
            if (list && list->size() == 2 && count(&(*list)[0], -MapReach, MapReach - 1) && count(&(*list)[1], -MapReach, MapReach - 1)) x = int((*list)[0]), y = int((*list)[1]);
            else wrong(field, "é [x, y], um lugar na grade, com números inteiros dentro do alcance do mapa");
        };
        const bool zones = layer == &map.zoned;
        if (field == "nome" && (head || land || zone || (layer && !zones))) phrase(head ? map.name : land ? land->name : zone ? zone->name : layer->name);
        else if (meaning && field == "fecha") {
            if (const auto shut = words::sides(*value)) meaning->shut = *shut; else wrong(field, words::SideList);
        } else if (meaning && field == "dano") whole_number(meaning->harm);
        else if (meaning && field == "balcao") truth(meaning->counter);
        else if (meaning && field == "escada") truth(meaning->ladder);
        else if (meaning && field == "marca") phrase(meaning->mark);
        else if (meaning && !land) wrong(field, "o azulejo tem fecha, dano, balcao, escada e marca");
        else if (zone) {
            if (field != "encontros") wrong(field, "a região tem nome e encontros");
            else if (const auto* names = words::list(*value)) zone->encounters = *names;
            else wrong(field, "é uma lista de nomes, como [\"lobo\", \"morcego\"]");
        } else if (door) {
            if (field == "em") spot(door->from.x0, door->from.y0);
            else if (field == "ate") spot(door->from.x1, door->from.y1);
            else if (field == "para") phrase(door->to);
            else if (field == "chega") spot(door->x, door->y);
            else if (field == "olha") {
                std::string side;
                phrase(side);
                if ((door->facing = side_named(side)) < 0 && !side.empty()) wrong(field, words::OneSide);
            } else wrong(field, "a passagem tem em, ate, para, chega e olha");
        } else if (head) {
            if (field == "formato") format = number ? *number : 0;
            else if (field == "nota") phrase(map.note);
            else if (field == "folha.azulejo") {
                if (list && list->size() == 2 && count(&(*list)[0], -INT_MAX, INT_MAX) && count(&(*list)[1], -INT_MAX, INT_MAX)) map.tiles.width = int((*list)[0]), map.tiles.height = int((*list)[1]);
                else wrong(field, "é [largura, altura] de um azulejo, em pontos, com números inteiros");
            } else if (field == "folha.arquivo") phrase(map.tiles.file);
            else if (field == "folha.colunas") whole_number(map.tiles.columns);
            else if (field == "folha.beira") whole_number(map.tiles.margin);
            else if (field == "folha.espaco") whole_number(map.tiles.gap);
            else if (field == "pai") phrase(map.parent);
            else if (field == "area") {
                if (list && list->size() == 4 && std::all_of(list->begin(), list->end(), [&](const double& v) { return count(&v, -MapReach, MapReach - 1); }) && (*list)[0] <= (*list)[2] && (*list)[1] <= (*list)[3]) map.area = {int((*list)[0]), int((*list)[1]), int((*list)[2]), int((*list)[3])};
                else wrong(field, "é [x, y, x, y]: o canto de cima à esquerda e o de baixo à direita, que entram junto, com números inteiros");
            } else if (field == "volta") {
                if (const auto both = words::loops(*value)) std::tie(map.loops_x, map.loops_y) = *both; else wrong(field, words::LoopList);
            } else wrong(field, "o mapa tem formato, nome, nota, folha.arquivo, folha.azulejo, folha.colunas, folha.beira, folha.espaco, pai, area e volta");
        } else if (land) {
            if (field == "regra") {
                std::string rule;
                phrase(rule);
                const auto known = std::find(std::begin(RuleNames), std::end(RuleNames), rule);
                if (known != std::end(RuleNames)) land->rule = Terrain::Rule(known - std::begin(RuleNames));
                else if (!rule.empty()) wrong(field, "é \"um\", \"lados\" ou \"vizinhos\"");
            } else if (field == "primeiro") whole_number(land->first);
            else if (field == "solido") truth(land->solid);
            else wrong(field, "o terreno tem nome, regra, primeiro, solido, fecha, dano, balcao, escada e marca");
        } else if (!zones && field == "ordem") whole_number(layer->order);
        else if (!zones && field == "visivel") truth(layer->visible);
        else if (!zones && field == "paralaxe") {
            if (list && list->size() == 2) layer->parallax = {(*list)[0], (*list)[1]};
            else wrong(field, "é [para os lados, para cima e para baixo]: 1 anda com o mundo, 0.5 a metade, 0 fica parada na tela");
        }
        else if (field.size() > 1 && field[0] == 'y' && (field[1] == '-' || (field[1] >= '0' && field[1] <= '9'))) {
            int x = 0, y = 0;
            if (!row_key(field, x, y) || x % Span) wrong(field, BadRow);
            else if (!within(x, y)) wrong(field, "fica fora do alcance do mapa, que vai de -" + std::to_string(MapReach) + " a " + std::to_string(MapReach - 1));
            else if (zones && (!list || list->size() > size_t(Span) || !std::all_of(list->begin(), list->end(), [&](const double& v) { return v != 0 && count(&v, NoTile, MostZone); })))
                wrong(field, "é uma lista de até " + std::to_string(Span) + " regiões: números inteiros de 1 a " + std::to_string(MostZone) + ", e -1 onde não há nada");
            else if (!list || list->size() > size_t(Span) || !std::all_of(list->begin(), list->end(), [&](const double& v) { return count(&v, NoTile, MostTile); }))
                wrong(field, "é uma lista de até " + std::to_string(Span) + " azulejos: números inteiros de 0 a " + std::to_string(MostTile) + ", e -1 onde não há nada");
            else for (size_t i = 0; i < list->size(); i++) layer->set(x + int(i), y, int((*list)[i]));
        } else wrong(field, zones ? "aqui só vão as fileiras das regiões, como y0.x16 = [1, 1, 2]" : "a camada tem nome, ordem, visivel e as fileiras, como y0.x16 = [1, 2, 3], e paralaxe");
    }
    std::erase_if(map.rules, [](const auto& r) { return r.second == TileRules{}; });  // o azulejo que não diz nada não fica
    for (auto& [id, p] : map.passages) if (!lines.contains("passagem." + id + " ate")) p.from.x1 = p.from.x0, p.from.y1 = p.from.y0;
    n = 0, table = "mapa";
    const auto line_of = [&](const std::string& key) { const auto i = lines.find(key); return i == lines.end() ? 0 : i->second; };
    const bool newer = format > Format;
    if (!lines.contains("mapa")) table.clear(), wrong("", "falta a linha [mapa], com formato = " + std::to_string(Format));
    else if (format != Format) {
        if (newer) out.clear();                             // o resto pode ser novidade, e não defeito
        n = lines.contains("mapa formato") ? line_of("mapa formato") : line_of("mapa");
        wrong("formato", newer ? "foi gravado por um Ateliê mais novo do que este, que lê até o formato " + std::to_string(Format) : "falta formato = " + std::to_string(Format));
    }
    if (!newer) for (const auto& [id, t] : map.terrains) for (const char* needed : {"regra", "primeiro"})
        if (const std::string at = "terreno." + id; !lines.contains(at + " " + needed)) out.push_back({at, needed, needed == std::string_view("regra") ? "falta regra = \"um\", \"lados\" ou \"vizinhos\"" : "falta primeiro, o número do primeiro azulejo do grupo", line_of(at)});
    if (!newer) for (const auto& [id, p] : map.passages) for (const char* needed : {"em", "chega"})
        if (const std::string at = "passagem." + id; !lines.contains(at + " " + needed)) out.push_back({at, needed, needed == std::string_view("em") ? "falta em = [x, y], onde ela fica" : "falta chega = [x, y], onde se chega", line_of(at)});
    if (out.empty()) for (Flaw& f : out = map.flaws()) f.line = lines.contains(f.piece + " " + f.field) ? line_of(f.piece + " " + f.field) : line_of(f.piece);
    std::stable_sort(out.begin(), out.end(), [](const Flaw& a, const Flaw& b) { return a.line < b.line; });
    if (out.empty()) return map;
    if (out.size() > MostFlaws) { const size_t more = out.size() - MostFlaws; out.resize(MostFlaws), out.push_back({"", "", "e mais " + std::to_string(more)}); }
    return std::nullopt;
}
std::optional<TileMap> TileMap::load(const std::string& path, Flaws& out) {
    std::error_code bad;
    if (std::filesystem::exists(path, bad) && !std::filesystem::is_regular_file(path, bad)) return out = {{"", "", "não é um arquivo comum"}}, std::nullopt;  // ler uma fila esperaria para sempre
    const std::vector<uint8_t> bytes = load_file(path);
    if (!bytes.empty()) return read({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, out);
    out = {{"", "", "não consegui ler " + path + ", ou está vazio"}};
    return std::nullopt;
}

// ---- desenhar ----
// Quantas voltas do mapa a tela pega, da primeira à última; sem volta, uma só, a zero.
static std::pair<int, int> turns(bool loops, int low, int high, int from, int to) {
    const auto floor_div = [](int a, int b) { return a / b - (a % b < 0); };
    return loops ? std::pair{floor_div(from - low, high - low + 1), floor_div(to - low, high - low + 1)} : std::pair{0, 0};
}
size_t show(const TileMap& map, Sprites& sprites, const Camera2D& camera, int width, int height, int image, Vec2 origin, bool around, const std::string& own) {
    const float w = float(map.tiles.width), h = float(map.tiles.height);
    const bool loops_x = around && map.loops_x && !map.area.empty(), loops_y = around && map.loops_y && !map.area.empty();
    size_t shown = 0;
    struct View { const TileLayer* layer; int to; Cells screen, held; };
    std::vector<View> views;
    for (const auto& [id, layer] : map.layers) {
        const auto& chunks = layer.chunks();
        if (!layer.visible || chunks.empty()) continue;
        int to = own.empty() ? -1 : sprites.find_layer(own_layer(own, id));
        if (to < 0) to = sprites.find_layer(id);
        if (to < 0) to = sprites.add_layer({.name = id, .from_map = true});
        if (Layer& l = sprites.layers[size_t(to)]; l.from_map) l.order = layer.order, l.parallax = {float(layer.parallax[0]), float(layer.parallax[1])};  // o jogo pode ter trocado de mapa
        // O que a câmera vê desta camada: os quatro cantos da tela levados para a cena, com o giro, o zoom e a paralaxe dela.
        float left = 1e30f, top = 1e30f, right = -1e30f, bottom = -1e30f;
        for (const Vec2 corner : {Vec2{0, 0}, Vec2{float(width), 0}, Vec2{0, float(height)}, Vec2{float(width), float(height)}}) {
            const Vec2 p = camera.to_scene(corner, sprites.layers[size_t(to)], width, height);
            left = std::min(left, p.x), right = std::max(right, p.x), top = std::min(top, p.y), bottom = std::max(bottom, p.y);
        }
        const auto place = [](float v) { return int(std::clamp(std::floor(v), float(-MapReach), float(MapReach - 1))); };
        Cells screen{place((left - origin.x) / w), place((top - origin.y) / h), place((right - origin.x) / w), place((bottom - origin.y) / h)};
        const auto narrow = [&](int& low, int& high) { if (const int over = high - low + 1 - MostAround; over > 0) low += over / 2, high = low + MostAround - 1, sprites.only_middle = true; };
        if (loops_x) narrow(screen.x0, screen.x1);
        if (loops_y) narrow(screen.y0, screen.y1);
        views.push_back({&layer, to, screen, {-MapReach, -MapReach, MapReach - 1, MapReach - 1}});
    }
    // Quantos azulejos cada camada pode pôr, no máximo. Se todas juntas não cabem, encolhe o pedaço da tela que se enche, o mesmo para todas.
    const auto area = [](const Cells& c) { return c.empty() ? size_t(0) : size_t(c.x1 - c.x0 + 1) * size_t(c.y1 - c.y0 + 1); };
    const auto middle = [](Cells c, double part) {
        for (const auto& [low, high] : {std::pair{&c.x0, &c.x1}, {&c.y0, &c.y1}}) { const int all = *high - *low + 1, keep = std::max(1, int(all * part)); *low += (all - keep) / 2, *high = *low + keep - 1; }
        return c;
    };
    const auto most = [&](double part) {
        size_t all = 0;
        for (const View& v : views) {
            const Cells c = middle(v.screen, part);
            const size_t full = loops_x || loops_y ? SIZE_MAX : v.layer->chunks().size() * size_t(Span * Span);
            all += std::min(full, area({std::max(c.x0, v.held.x0), std::max(c.y0, v.held.y0), std::min(c.x1, v.held.x1), std::min(c.y1, v.held.y1)}));
        }
        return all;
    };
    const size_t room = MostTiles - std::min(MostTiles, sprites.list.size());
    if (most(1) > room) {
        for (View& v : views) {                             // o que está fora do pintado não gasta: só agora vale percorrer os pedaços
            Cells in{INT_MAX, INT_MAX, INT_MIN, INT_MIN};
            for (const auto& [key, chunk] : v.layer->chunks()) in.x0 = std::min(in.x0, TileLayer::chunk_x(key) * Span), in.y0 = std::min(in.y0, TileLayer::chunk_y(key) * Span), in.x1 = std::max(in.x1, TileLayer::chunk_x(key) * Span + Span - 1), in.y1 = std::max(in.y1, TileLayer::chunk_y(key) * Span + Span - 1);
            if (!loops_x) v.held.x0 = in.x0, v.held.x1 = in.x1;
            if (!loops_y) v.held.y0 = in.y0, v.held.y1 = in.y1;
        }
        double fits = 0, over = 1;
        for (int i = 0; i < 30; i++) (most((fits + over) / 2) > room ? over : fits) = (fits + over) / 2;
        if (most(1) > room) {
            sprites.only_middle = true;
            if (most(fits) > room) return 0;
            for (View& v : views) v.screen = middle(v.screen, fits);
        }
    }
    for (const View& v : views) {
        const auto& chunks = v.layer->chunks();
        const Cells& screen = v.screen;
        const int to = v.to;
        // Uma vez o mapa, ou o pedaço dele que aparece, posto `dx` e `dy` lugares adiante.
        const auto once = [&](Cells see, int dx, int dy) {
            const auto put = [&](const TileLayer::Chunk& chunk, int cx, int cy) {
                for (int y = std::max(see.y0, cy * Span); y <= std::min(see.y1, cy * Span + Span - 1); y++) for (int x = std::max(see.x0, cx * Span); x <= std::min(see.x1, cx * Span + Span - 1); x++) {
                    const int tile = chunk.tiles[spot(x, y)];
                    if (tile == NoTile) continue;
                    // Lugar inteiro e apoio no canto: dois vizinhos dividem o mesmo canto, e não abre fresta.
                    sprites.list.push_back({.image = image, .layer = to, .region = map.tiles.region(tile), .at = {origin.x + float(x + dx) * w, origin.y + float(y + dy) * h}, .anchor = {0, 0}});
                    shown++;
                }
            };
            const size_t across = size_t((see.x1 >> Shift) - (see.x0 >> Shift) + 1), down = size_t((see.y1 >> Shift) - (see.y0 >> Shift) + 1);
            if (across * down > chunks.size()) for (const auto& [key, chunk] : chunks) put(chunk, TileLayer::chunk_x(key), TileLayer::chunk_y(key));  // de muito longe, há menos pedaços no mapa do que lugares na tela
            else for (int cy = see.y0 >> Shift; cy <= see.y1 >> Shift; cy++) for (int cx = see.x0 >> Shift; cx <= see.x1 >> Shift; cx++)
                if (const auto i = chunks.find(TileLayer::key(cx, cy)); i != chunks.end()) put(i->second, cx, cy);
        };
        const Cells& a = map.area;
        const auto [first_x, last_x] = turns(loops_x, a.x0, a.x1, screen.x0, screen.x1);
        const auto [first_y, last_y] = turns(loops_y, a.y0, a.y1, screen.y0, screen.y1);
        for (int ty = first_y; ty <= last_y; ty++) for (int tx = first_x; tx <= last_x; tx++) {
            const int dx = loops_x ? tx * (a.x1 - a.x0 + 1) : 0, dy = loops_y ? ty * (a.y1 - a.y0 + 1) : 0;
            Cells see{screen.x0 - dx, screen.y0 - dy, screen.x1 - dx, screen.y1 - dy};
            if (loops_x) see.x0 = std::max(see.x0, a.x0), see.x1 = std::min(see.x1, a.x1);
            if (loops_y) see.y0 = std::max(see.y0, a.y0), see.y1 = std::min(see.y1, a.y1);
            if (!see.empty()) once(see, dx, dy);
        }
    }
    return shown;
}
}  // namespace atelie
