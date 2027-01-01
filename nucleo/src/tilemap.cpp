// SPDX-License-Identifier: MIT
#include "atelie/tilemap.h"

#include <charconv>
#include <climits>

#include "atelie/image.h"
#include "reader.h"

namespace atelie {
using toml::control, toml::good_id, toml::inside, toml::utf8;
constexpr int Format = 1;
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
bool TileMap::solid(int x, int y) const {
    for (const auto& [id, layer] : layers) if (const Terrain* t = terrain_of(layer.at(x, y)); t && t->solid) return true;
    return false;
}
std::vector<Cells> TileMap::solid_blocks() const {
    std::vector<std::pair<int, int>> places;                // y e x, para a ordem ser a de quem lê
    for (const auto& [id, layer] : layers) for (const auto& [key, chunk] : layer.chunks()) for (int i = 0; i < Span * Span; i++)
        if (const Terrain* t = terrain_of(chunk.tiles[size_t(i)]); t && t->solid) places.emplace_back(TileLayer::chunk_y(key) * Span + i / Span, TileLayer::chunk_x(key) * Span + i % Span);
    std::sort(places.begin(), places.end());
    places.erase(std::unique(places.begin(), places.end()), places.end());  // sólido em duas camadas é um lugar só

    std::vector<Cells> blocks;
    std::map<std::pair<int, int>, size_t> above;            // pelo começo e fim da fileira, o último retângulo com essa largura
    for (size_t i = 0; i < places.size();) {
        const auto [y, x0] = places[i];
        int x1 = x0;
        while (++i < places.size() && places[i].first == y && places[i].second == x1 + 1) x1++;
        const auto [it, fresh] = above.try_emplace({x0, x1}, blocks.size());
        if (!fresh && blocks[it->second].y1 == y - 1) { blocks[it->second].y1 = y; continue; }
        it->second = blocks.size();
        blocks.push_back({x0, y, x1, y});
    }
    return blocks;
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
    return spread(*this, layer->second, area, [&](int x, int y) { return area.has(x, y); }, tile, nullptr, into(log, id));
}
size_t TileMap::paint_terrain(std::string_view id, Cells area, std::string_view terrain, Edits* log) {
    const auto layer = layers.find(id);
    const auto land = terrains.find(terrain);
    area = reachable(area);
    if (layer == layers.end() || land == terrains.end() || area.count() == 0 || area.count() > MostAtOnce) return 0;
    return spread(*this, layer->second, area, [&](int x, int y) { return area.has(x, y); }, NoTile, &land->second, into(log, id));
}
size_t TileMap::flood(std::string_view id, int x, int y, int tile, const Terrain* land, Edits* log) {
    const auto found = layers.find(id);
    const Cells all = bounds();
    if (found == layers.end() || !all.has(x, y) || all.count() > MostAtOnce || tile < NoTile || tile > MostTile) return 0;
    TileLayer& layer = found->second;
    const int start = layer.at(x, y);
    const Terrain* kind = terrain_of(start);                // num terreno, o balde não liga para qual borda cada lugar tem
    const auto alike = [&](int t) { return kind ? kind->has(t) : t == start; };
    const size_t wide = size_t(all.x1 - all.x0 + 1);
    std::vector<uint8_t> taken(all.count());
    const auto mark = [&](int px, int py) -> uint8_t& { return taken[size_t(py - all.y0) * wide + size_t(px - all.x0)]; };
    std::vector<std::pair<int, int>> next{{x, y}};
    Cells box{x, y, x, y};
    mark(x, y) = 1;
    while (!next.empty()) {
        const auto [px, py] = next.back();
        next.pop_back();
        box = {std::min(box.x0, px), std::min(box.y0, py), std::max(box.x1, px), std::max(box.y1, py)};
        for (int k = 0; k < 8; k += 2) {                    // só pelos lados: pelo canto, o balde vazaria de uma área fechada
            const int nx = px + Steps[k][0], ny = py + Steps[k][1];
            if (all.has(nx, ny) && !mark(nx, ny) && alike(layer.at(nx, ny))) mark(nx, ny) = 1, next.push_back({nx, ny});
        }
    }
    return spread(*this, layer, box, [&](int px, int py) { return all.has(px, py) && mark(px, py); }, tile, land, into(log, id));
}
size_t TileMap::fill(std::string_view layer, int x, int y, int tile, Edits* log) { return flood(layer, x, y, tile, nullptr, log); }
size_t TileMap::fill_terrain(std::string_view layer, int x, int y, std::string_view terrain, Edits* log) {
    const auto land = terrains.find(terrain);
    return land == terrains.end() ? 0 : flood(layer, x, y, NoTile, &land->second, log);
}
void TileMap::replay(const Edits& edits, bool back) {
    for (const auto& [id, list] : edits) {
        const auto layer = layers.find(id);
        if (layer == layers.end()) continue;                // a camada saiu, e os azulejos dela foram junto
        if (back) for (auto e = list.rbegin(); e != list.rend(); ++e) layer->second.set(e->x, e->y, e->was);
        else for (const Edit& e : list) layer->second.set(e.x, e.y, e.now);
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
    std::vector<std::pair<int, std::string_view>> groups;
    for (const auto& [id, t] : terrains) {
        if (!good_id(id)) wrong("terreno." + id, "", BadId);
        if (!utf8(t.name)) wrong("terreno." + id, "nome", "o texto não é UTF-8");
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
    }
    return out;
}

// ---- gravar ----
static std::string quoted(const std::string& text) { return Value(text).write(); }
std::string TileMap::write() const {
    std::string s = heading + "[mapa]\nformato = " + std::to_string(Format) + "\n";
    if (!name.empty()) s += "nome = " + quoted(name) + "\n";
    if (!note.empty()) s += "nota = " + quoted(note) + "\n";
    if (!tiles.file.empty()) s += "folha.arquivo = " + quoted(tiles.file) + "\n";
    s += "folha.azulejo = [" + std::to_string(tiles.width) + ", " + std::to_string(tiles.height) + "]\nfolha.colunas = " + std::to_string(tiles.columns) + "\nfolha.beira = " + std::to_string(tiles.margin) + "\nfolha.espaco = " + std::to_string(tiles.gap) + "\n";
    for (const auto& [id, t] : terrains) {
        s += "\n[terreno." + id + "]\n";
        if (!t.name.empty()) s += "nome = " + quoted(t.name) + "\n";
        s += "regra = \"" + std::string(RuleNames[t.rule]) + "\"\nprimeiro = " + std::to_string(t.first) + "\n";
        if (t.solid) s += "solido = true\n";
    }
    std::vector<uint64_t> keys;
    for (const auto& [id, layer] : layers) {
        s += "\n[camada." + id + "]\n";
        if (!layer.name.empty()) s += "nome = " + quoted(layer.name) + "\n";
        s += "ordem = " + std::to_string(layer.order) + "\n";
        if (!layer.visible) s += "visivel = false\n";
        // Uma linha por fileira de cada pedaço, de cima para baixo e da esquerda para a direita: mudar um azulejo muda só a linha dele.
        keys.clear();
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
    }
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
    TileLayer* layer = nullptr;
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
            space(after), head = false, land = nullptr, layer = nullptr;
            const bool is_land = name.starts_with("terreno."), is_layer = name.starts_with("camada.");
            if (!after.empty() || !(name == "mapa" || ((is_land || is_layer) && good_id(id)))) {
                table.clear(), lines.emplace("?", n);
                wrong("", "aqui vai uma linha só com [mapa], [terreno.numero-dele] ou [camada.numero-dela]: minúsculas sem acento, algarismos, - e _");
                continue;
            }
            table = name;
            const auto [was, fresh] = lines.emplace(name, n);
            if (!fresh) { wrong("", "já está na linha " + std::to_string(was->second) + ": junte as duas, ou dê outro número a uma"); continue; }
            if (is_land) land = &map.terrains[id];
            else if (is_layer) layer = &map.layers[id];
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
        if (!head && !land && !layer) continue;             // a tabela já foi recusada
        const auto [was, fresh] = lines.emplace(table + " " + field, n);
        if (!fresh) { wrong(field, "o campo já está na linha " + std::to_string(was->second)); continue; }

        const auto* number = value->as<double>();
        const auto* list = value->as<Value::Numbers>();
        const auto count = [](const double* v, int least, int most) { return v && *v == std::floor(*v) && *v >= least && *v <= most; };
        const auto whole_number = [&](int& to) { if (count(number, -INT_MAX, INT_MAX)) to = int(*number); else wrong(field, "é um número inteiro, sem vírgula"); };
        const auto words = [&](std::string& to) {
            const auto* word = value->as<std::string>();
            if (!word) wrong(field, "é um \"texto\"");
            else if (word->empty()) wrong(field, "está vazio: tire a linha");
            else to = *word;
        };
        const auto truth = [&](bool& to) { if (const auto* yes = value->as<bool>()) to = *yes; else wrong(field, "é true ou false"); };
        if (field == "nome") words(head ? map.name : land ? land->name : layer->name);
        else if (head) {
            if (field == "formato") format = number ? *number : 0;
            else if (field == "nota") words(map.note);
            else if (field == "folha.azulejo") {
                if (list && list->size() == 2 && count(&(*list)[0], -INT_MAX, INT_MAX) && count(&(*list)[1], -INT_MAX, INT_MAX)) map.tiles.width = int((*list)[0]), map.tiles.height = int((*list)[1]);
                else wrong(field, "é [largura, altura] de um azulejo, em pontos, com números inteiros");
            } else if (field == "folha.arquivo") words(map.tiles.file);
            else if (field == "folha.colunas") whole_number(map.tiles.columns);
            else if (field == "folha.beira") whole_number(map.tiles.margin);
            else if (field == "folha.espaco") whole_number(map.tiles.gap);
            else wrong(field, "o mapa tem formato, nome, nota, folha.arquivo, folha.azulejo, folha.colunas, folha.beira e folha.espaco");
        } else if (land) {
            if (field == "regra") {
                std::string rule;
                words(rule);
                const auto known = std::find(std::begin(RuleNames), std::end(RuleNames), rule);
                if (known != std::end(RuleNames)) land->rule = Terrain::Rule(known - std::begin(RuleNames));
                else if (!rule.empty()) wrong(field, "é \"um\", \"lados\" ou \"vizinhos\"");
            } else if (field == "primeiro") whole_number(land->first);
            else if (field == "solido") truth(land->solid);
            else wrong(field, "o terreno tem nome, regra, primeiro e solido");
        } else if (field == "ordem") whole_number(layer->order);
        else if (field == "visivel") truth(layer->visible);
        else if (field.size() > 1 && field[0] == 'y' && (field[1] == '-' || (field[1] >= '0' && field[1] <= '9'))) {
            int x = 0, y = 0;
            if (!row_key(field, x, y) || x % Span) wrong(field, BadRow);
            else if (!within(x, y)) wrong(field, "fica fora do alcance do mapa, que vai de -" + std::to_string(MapReach) + " a " + std::to_string(MapReach - 1));
            else if (!list || list->size() > size_t(Span) || !std::all_of(list->begin(), list->end(), [&](const double& v) { return count(&v, NoTile, MostTile); }))
                wrong(field, "é uma lista de até " + std::to_string(Span) + " azulejos: números inteiros de 0 a " + std::to_string(MostTile) + ", e -1 onde não há nada");
            else for (size_t i = 0; i < list->size(); i++) layer->set(x + int(i), y, int((*list)[i]));
        } else wrong(field, "a camada tem nome, ordem, visivel e as fileiras, como y0.x16 = [1, 2, 3]");
    }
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
    if (out.empty()) for (Flaw& f : out = map.flaws()) f.line = lines.contains(f.piece + " " + f.field) ? line_of(f.piece + " " + f.field) : line_of(f.piece);
    std::stable_sort(out.begin(), out.end(), [](const Flaw& a, const Flaw& b) { return a.line < b.line; });
    if (out.empty()) return map;
    if (out.size() > MostFlaws) { const size_t more = out.size() - MostFlaws; out.resize(MostFlaws), out.push_back({"", "", "e mais " + std::to_string(more)}); }
    return std::nullopt;
}
std::optional<TileMap> TileMap::load(const std::string& path, Flaws& out) {
    const std::vector<uint8_t> bytes = load_file(path);
    if (!bytes.empty()) return read({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, out);
    out = {{"", "", "não consegui ler " + path + ", ou está vazio"}};
    return std::nullopt;
}

// ---- desenhar ----
size_t show(const TileMap& map, Sprites& sprites, const Camera2D& camera, int width, int height, int image, Vec2 origin) {
    const float w = float(map.tiles.width), h = float(map.tiles.height);
    size_t shown = 0;
    for (const auto& [id, layer] : map.layers) {
        const auto& chunks = layer.chunks();
        if (!layer.visible || chunks.empty()) continue;
        int to = sprites.find_layer(id);
        if (to < 0) to = sprites.add_layer({.name = id, .order = layer.order});
        // O que a câmera vê desta camada: os quatro cantos da tela levados para a cena, com o giro, o zoom e a paralaxe dela.
        float left = 1e30f, top = 1e30f, right = -1e30f, bottom = -1e30f;
        for (const Vec2 corner : {Vec2{0, 0}, Vec2{float(width), 0}, Vec2{0, float(height)}, Vec2{float(width), float(height)}}) {
            const Vec2 p = camera.to_scene(corner, sprites.layers[size_t(to)], width, height);
            left = std::min(left, p.x), right = std::max(right, p.x), top = std::min(top, p.y), bottom = std::max(bottom, p.y);
        }
        const auto place = [](float v) { return int(std::clamp(std::floor(v), float(-MapReach), float(MapReach - 1))); };
        const int x0 = place((left - origin.x) / w), x1 = place((right - origin.x) / w), y0 = place((top - origin.y) / h), y1 = place((bottom - origin.y) / h);
        const auto put = [&](const TileLayer::Chunk& chunk, int cx, int cy) {
            for (int y = std::max(y0, cy * Span); y <= std::min(y1, cy * Span + Span - 1); y++) for (int x = std::max(x0, cx * Span); x <= std::min(x1, cx * Span + Span - 1); x++) {
                const int tile = chunk.tiles[spot(x, y)];
                if (tile == NoTile) continue;
                // Lugar inteiro e apoio no canto: dois vizinhos dividem o mesmo canto, e não abre fresta.
                sprites.list.push_back({.image = image, .layer = to, .region = map.tiles.region(tile), .at = {origin.x + float(x) * w, origin.y + float(y) * h}, .anchor = {0, 0}});
                shown++;
            }
        };
        const size_t across = size_t((x1 >> Shift) - (x0 >> Shift) + 1), down = size_t((y1 >> Shift) - (y0 >> Shift) + 1);
        if (across * down > chunks.size()) for (const auto& [key, chunk] : chunks) put(chunk, TileLayer::chunk_x(key), TileLayer::chunk_y(key));  // de muito longe, há menos pedaços no mapa do que lugares na tela
        else for (int cy = y0 >> Shift; cy <= y1 >> Shift; cy++) for (int cx = x0 >> Shift; cx <= x1 >> Shift; cx++)
            if (const auto i = chunks.find(TileLayer::key(cx, cy)); i != chunks.end()) put(i->second, cx, cy);
    }
    return shown;
}
}  // namespace atelie
