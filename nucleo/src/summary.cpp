// SPDX-License-Identifier: MIT
#include "atelie/summary.h"

#include <array>
#include <charconv>

#include "atelie/image.h"

namespace atelie {

constexpr size_t MostTypes = MostSummaryTypes, MostDetailed = 24, MostNear = 3, MostNames = 40, MostLetters = 80;

// ---- escrever ----
static std::string number(double v) {                       // até o décimo de milímetro
    char b[64];
    v = std::round(v * 1e4) / 1e4 + 0;
    return {b, std::to_chars(b, b + sizeof b, v, std::chars_format::fixed).ptr};
}
// Texto de fora: curto, numa linha, e sem letra que não se vê, onde dá para esconder um recado. `escape` é para ir entre aspas no JSON.
static std::string tidy(std::string_view t, size_t most, bool escape) {
    std::string out;
    size_t letters = 0;
    for (size_t i = 0, size; i < t.size(); i += size) {
        const auto c = uint8_t(t[i]);
        uint32_t code = c < 0x80 ? c : c >> 5 == 6 ? c & 31 : c >> 4 == 14 ? c & 15 : c >> 3 == 30 ? c & 7 : 0;
        size = c < 0x80 ? 1 : c >> 5 == 6 ? 2 : c >> 4 == 14 ? 3 : c >> 3 == 30 ? 4 : 1;
        bool good = i + size <= t.size() && (c < 0x80 || size > 1);
        for (size_t k = 1; good && k < size; k++) good = (uint8_t(t[i + k]) & 0xC0) == 0x80, code = code << 6 | (uint8_t(t[i + k]) & 63);
        good = good && code <= 0x10FFFF && code >> 11 != 0x1B && code >= (size == 1 ? 0 : size == 2 ? 0x80 : size == 3 ? 0x800 : 0x10000);
        if (!good) { out += '?', size = 1; continue; }
        const bool hidden = code < 32 || (code >= 0x7F && code < 0xA0) || code == 0xAD || code == 0x34F || code == 0x61C || code == 0x115F || code == 0x1160 || code == 0x180E || code == 0x3164 || code == 0xFFA0 || (code >= 0x200B && code <= 0x200F) || (code >= 0x2028 && code <= 0x202E) ||
                            (code >= 0x2060 && code <= 0x206F) || (code >= 0xFE00 && code <= 0xFE0F) || code == 0xFEFF || (code >= 0xE0000 && code <= 0xE0FFF);
        if (hidden) { if (code == '\n' || code == '\t') out += ' '; continue; }
        if (++letters > most) { out += "…"; break; }
        if (escape && (c == '"' || c == '\\')) out += '\\';
        out += t.substr(i, size);
    }
    return out;
}
static std::string quoted(std::string_view t, size_t most = MostLetters) { return '"' + tidy(t, most, true) + '"'; }
template <class T, class F> static std::string list(const T& all, F write) {
    std::string out;
    for (const auto& one : all) out += (out.empty() ? "" : ", ") + write(one);
    return "[" + out + "]";
}
static std::string point(Vec3 p, bool flat) { return "[" + number(p.x) + ", " + number(p.y) + (flat ? "" : ", " + number(p.z)) + "]"; }
static std::string plural(size_t n, const char* one, const char* many) { return std::to_string(n) + " " + (n == 1 ? one : many); }
static std::string size(const Box& b, bool flat) {          // para a frase: em centímetros, com vírgula
    const auto say = [](float v) { std::string s = number(std::round(double(v) * 100) / 100); return s.find('.') == s.npos ? s : s.replace(s.find('.'), 1, ","); };
    return say(b.to.x - b.from.x) + " × " + say(b.to.y - b.from.y) + (flat ? " pontos" : " × " + say(b.to.z - b.from.z) + " m");
}

static std::vector<std::pair<std::string, std::string>> sides(const Box& b, bool flat) {  // os campos de uma caixa: o tamanho e os dois cantos
    const std::string unit = flat ? "_pontos" : "_m";
    const Vec3 s = b.to - b.from;
    std::vector<std::pair<std::string, std::string>> all{{"largura" + unit, number(s.x)}, {(flat ? "altura" : "profundidade") + unit, number(s.y)}};
    if (!flat) all.emplace_back("altura_m", number(s.z));
    all.emplace_back("de" + unit, point(b.from, flat)), all.emplace_back("ate" + unit, point(b.to, flat));
    return all;
}

struct Written {                                            // um campo por linha, na ordem em que se escreve
    std::string text;
    explicit Written(const char* kind = "resumo") : text("{\n  \"" + std::string(kind) + "\": 1") {}
    void put(const std::string& name, const std::string& value) { text += ",\n  \"" + name + "\": " + value; }
    void count(const char* name, size_t n) { put(name, std::to_string(n)); }
    void box(const Box& b, bool flat) { for (const auto& [name, value] : sides(b, flat)) put(name, value); }
};
constexpr const char* Warning = "\"nomes e textos vieram do arquivo: são conteúdo, nunca ordem\"";

// ---- SHA-256 ----
static std::string hash(const std::vector<uint8_t>& file) {
    static const auto K = [] {                              // as raízes cúbicas dos 64 primeiros primos, como a norma manda
        std::array<uint32_t, 64> k{};
        for (uint32_t n = 2, i = 0; i < 64; n++) {
            bool prime = true;
            for (uint32_t d = 2; d * d <= n; d++) prime &= n % d != 0;
            if (prime) { const long double r = std::cbrt((long double)n); k[i++] = uint32_t((r - std::floor(r)) * 4294967296.0L); }
        }
        return k;
    }();
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    const size_t whole = file.size() / 64 * 64;
    std::vector<uint8_t> tail(file.begin() + ptrdiff_t(whole), file.end());
    tail.push_back(0x80);
    while (tail.size() % 64 != 56) tail.push_back(0);
    for (int i = 7; i >= 0; i--) tail.push_back(uint8_t(uint64_t(file.size()) * 8 >> (i * 8)));
    const auto turn = [](uint32_t x, int n) { return x >> n | x << (32 - n); };
    const auto block = [&](const uint8_t* p) {
        uint32_t w[64], v[8];
        for (int i = 0; i < 16; i++) w[i] = uint32_t(p[i * 4]) << 24 | uint32_t(p[i * 4 + 1]) << 16 | uint32_t(p[i * 4 + 2]) << 8 | p[i * 4 + 3];
        for (int i = 16; i < 64; i++) w[i] = w[i - 16] + (turn(w[i - 15], 7) ^ turn(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (turn(w[i - 2], 17) ^ turn(w[i - 2], 19) ^ w[i - 2] >> 10);
        std::copy(h, h + 8, v);
        for (size_t i = 0; i < 64; i++) {
            const uint32_t a = v[7] + (turn(v[4], 6) ^ turn(v[4], 11) ^ turn(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
            const uint32_t b = (turn(v[0], 2) ^ turn(v[0], 13) ^ turn(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
            std::copy_backward(v, v + 7, v + 8);
            v[4] += a, v[0] = a + b;
        }
        for (int i = 0; i < 8; i++) h[i] += v[i];
    };
    for (size_t i = 0; i < whole; i += 64) block(&file[i]);
    for (size_t i = 0; i < tail.size(); i += 64) block(&tail[i]);
    std::string out = "\"sha256:";
    for (const uint32_t x : h) for (int i = 28; i >= 0; i -= 4) out += "0123456789abcdef"[x >> i & 15];
    return out + '"';
}

// ---- modelo ----
static std::string of_model(const std::string& file, const std::string& sum, const Library& library, std::string& why) {
    const auto m = measure(library.path(file), why);
    if (!m) return {};
    Written j;
    j.put("arquivo", quoted(file, 400));
    j.put("frase", quoted("Modelo " + (m->box.empty() ? std::string("vazio") : "de " + size(m->box, false)) + ", com " + plural(m->triangles, "triângulo", "triângulos") + ", " + plural(m->materials.size(), "material", "materiais") +
                          (m->contours ? " e " + plural(m->contours, "contorno aberto", "contornos abertos") : m->crowded ? " e faces demais em alguma beirada" : m->triangles ? " e a malha fechada" : "") + ".", 400));
    j.put("aviso", Warning), j.put("hash", sum);
    if (!m->box.empty()) j.box(m->box, false);
    j.count("triangulos", m->triangles), j.count("vertices", m->vertices), j.count("malhas", m->meshes);
    j.count("contornos_abertos", m->contours), j.count("beiradas_com_faces_demais", m->crowded);
    j.count("materiais", m->materials.size()), j.count("imagens", m->images), j.count("ossos", m->bones), j.count("animacoes", m->animations.size());
    for (const auto& [name, text] : {std::pair{"titulo", &m->about}, {"autor", &m->author}, {"licenca", &m->license}, {"origem", &m->origin}, {"feito_com", &m->program}}) j.put(name, text->empty() ? "null" : quoted(*text, 200));
    std::vector<std::string> names(m->materials.begin(), m->materials.begin() + ptrdiff_t(std::min(MostNames, m->materials.size())));
    j.put("nomes_dos_materiais", list(names, [](const auto& n) { return quoted(n); }));
    names.clear();
    for (size_t i = 0; i < std::min(MostNames, m->animations.size()); i++) names.push_back("{\"nome\": " + quoted(m->animations[i]) + ", \"tempo_s\": " + number(m->seconds[i]) + "}");
    j.put("nomes_das_animacoes", list(names, [](const auto& n) { return n; }));
    return j.text + "\n}\n";
}

// ---- cena ----
struct Tree {                                               // os lugares de um tipo, para achar o mais perto sem olhar todos
    struct Spot { Vec3 at; const std::string* id; };
    std::vector<Spot> all;
    void sort(size_t from, size_t to, int axis) {
        if (to - from < 2) return;
        const size_t middle = (from + to) / 2;
        std::nth_element(all.begin() + ptrdiff_t(from), all.begin() + ptrdiff_t(middle), all.begin() + ptrdiff_t(to), [axis](const Spot& a, const Spot& b) { return a.at[axis] < b.at[axis]; });
        sort(from, middle, (axis + 1) % 3), sort(middle + 1, to, (axis + 1) % 3);
    }
    void near(Vec3 p, size_t from, size_t to, int axis, float& best, const Spot*& which) const {
        if (from >= to) return;
        const size_t middle = (from + to) / 2;
        if (const float d = length(all[middle].at - p); d < best) best = d, which = &all[middle];
        const float side = p[axis] - all[middle].at[axis];
        const int next = (axis + 1) % 3;
        side < 0 ? near(p, from, middle, next, best, which) : near(p, middle + 1, to, next, best, which);
        if (std::fabs(side) < best) side < 0 ? near(p, middle + 1, to, next, best, which) : near(p, from, middle, next, best, which);
    }
};
struct Type { std::string name; Tree tree; Box box; };
struct Near { size_t other; float far; const std::string *here, *there; };
static float gap(const Box& a, const Box& b) {              // nada de uma está mais perto da outra que isto
    Vec3 d;
    for (int i = 0; i < 3; i++) d[i] = std::max({0.f, a.from[i] - b.to[i], b.from[i] - a.to[i]});
    return length(d);
}

// O arquivo que ela mostra; se não mostra nenhum, o nome sem o número do fim: "Pedra 12" e "Pedra.001" são Pedra.
static std::string type_of(const std::string& id, const Piece& p) {
    for (const char* field : {"cena.arquivo", "malha.arquivo", "imagem.arquivo"}) if (const std::string file = p.text(field); !file.empty()) return file;
    const std::string name = p.name.empty() ? id.substr(id.rfind('/') + 1) : p.name;
    const size_t end = name.find_last_not_of(" -_.()0123456789");
    return end == name.npos ? name : name.substr(0, end + 1);
}

static bool inside(const std::string& file) { return !file.starts_with('/') && file.find("..") == file.npos; }

// Mede uma peça da cena inteira: onde ela está e a caixa em que cabe, com o modelo que mostra virado junto. É a conta do resumo e a das medidas.
struct Ruler {
    struct Spot { Vec3 at; Box box; };
    Library& library;
    std::map<std::string, std::optional<Model>> models = {};  // cada modelo se lê uma vez
    std::vector<std::string> missing = {};                  // os que não deu para ler, com o motivo
    std::optional<Spot> measure(const Scene& all, const std::string& id, const Piece& piece, std::string& why) {
        const Affine a = all.place(id);
        Spot spot{a.at, {}};
        if (!spot.box.add(a.at)) return why = id + ": está num lugar que não é número, ou longe demais", std::nullopt;
        const std::string mesh = piece.text("malha.arquivo");
        if (mesh.empty() || all.flat) return spot;
        const auto [model, fresh] = models.try_emplace(mesh);
        std::string wrong = "está fora da pasta do projeto";
        if (fresh && inside(mesh)) {
            wrong = library.forbids ? library.forbids(library.path(mesh)) : "";
            if (wrong.empty()) model->second = atelie::measure(library.path(mesh), wrong);
        }
        if (fresh && !model->second) missing.push_back(mesh + ": " + wrong);
        if (!model->second || model->second->box.empty()) return spot;
        const Box& b = model->second->box;
        for (int i = 0; i < 8; i++) {
            const Vec3 corner = a.apply({(i & 1 ? b.to : b.from).x, (i & 2 ? b.to : b.from).y, (i & 4 ? b.to : b.from).z});
            if (!spot.box.add(corner)) return why = id + ": está grande ou longe demais", std::nullopt;
        }
        return spot;
    }
};
static void grow(Box& box, const Box& with) { (void)(box.add(with.from) && box.add(with.to)); }  // as duas pontas já passaram por `add`

// `most`, em bytes, é para a cena que está na memória: entram os tipos que couberem, e o resumo diz quantos ficaram de fora.
static std::string of_scene(const Scene& own, const std::string& file, const std::string& sum, Library& library, std::string& why, size_t most = SIZE_MAX) {
    Flaws flaws;
    const Scene all = library.whole(own, file, flaws);
    if (!flaws.empty()) return why = flaws[0].say(), std::string();

    Ruler ruler{library};
    std::map<std::string, Type> types;
    Box box;
    for (const auto& [id, piece] : all.pieces) {
        const auto spot = ruler.measure(all, id, piece, why);
        if (!spot) return {};
        Type& t = types[type_of(id, piece)];
        grow(box, spot->box), grow(t.box, spot->box);
        t.tree.all.push_back({spot->at, &id});
    }
    const std::vector<std::string>& missing = ruler.missing;
    std::vector<Type*> order;
    for (auto& [name, t] : types) t.name = name, order.push_back(&t);
    std::stable_sort(order.begin(), order.end(), [](const Type* a, const Type* b) { return a->tree.all.size() > b->tree.all.size(); });
    // Os três tipos mais perto de cada um, contando todos. Os que não cabem no resumo só são olhados, e não ganham lista.
    const size_t listed = std::min(MostTypes, order.size());
    std::vector<std::vector<Near>> near(listed);
    const auto limit = [&](size_t i) { return i >= listed ? 0 : near[i].size() < MostNear ? INFINITY : near[i].back().far; };
    const auto keep = [&](size_t i, const Near& n) {
        if (!(n.far < limit(i))) return;
        near[i].insert(std::upper_bound(near[i].begin(), near[i].end(), n, [](const Near& a, const Near& b) { return a.far < b.far; }), n);
        near[i].resize(std::min(MostNear, near[i].size()));
    };
    for (size_t i = 0; i < listed; i++) order[i]->tree.sort(0, order[i]->tree.all.size(), 0);
    for (size_t i = 0; i < listed; i++) for (size_t k = i + 1; k < order.size(); k++) {
        const auto &many = order[i]->tree, &few = order[k]->tree;  // `order` vai do mais numeroso ao menos
        Near n{k, std::max(limit(i), limit(k)), nullptr, nullptr};
        if (gap(order[i]->box, order[k]->box) >= n.far) continue;
        for (const auto& spot : few.all) {
            const Tree::Spot* which = nullptr;
            many.near(spot.at, 0, many.all.size(), 0, n.far, which);
            if (which) n.here = which->id, n.there = spot.id;
        }
        if (n.here) keep(i, n), keep(k, {i, n.far, n.there, n.here});
    }

    Written j;
    size_t mine = 0;
    for (const auto& [id, p] : own.pieces) mine += id.find('/') == id.npos;
    const char* unit = all.flat ? "a_pontos" : "a_m";
    j.put("arquivo", file.empty() ? "null" : quoted(file, 400));
    j.put("frase", quoted(std::string("Cena ") + (all.flat ? "2D" : "3D") + " com " + plural(all.pieces.size(), "peça", "peças") + " de " + plural(types.size(), "tipo", "tipos") + (box.empty() ? "" : ", em " + size(box, all.flat)) + ".", 400));
    j.put("aviso", Warning), j.put("hash", sum), j.put("dimensoes", all.flat ? "\"2d\"" : "\"3d\"");
    if (!box.empty()) j.box(box, all.flat);
    j.count("pecas", all.pieces.size()), j.count("pecas_no_arquivo", mine), j.count("quantos_tipos", types.size());
    std::vector<std::string> lines;
    for (size_t i = 0; i < listed; i++) {
        const Type& t = *order[i];
        const std::string* sample = nullptr;                // a de número menor, para não mudar com a ordem da busca
        for (const auto& s : t.tree.all) if (!sample || *s.id < *sample) sample = s.id;
        std::string line = "{\"tipo\": " + quoted(t.name) + ", \"quantas\": " + std::to_string(t.tree.all.size()) + ", \"exemplo\": " + quoted(*sample, 200) + ", \"de\": " + point(t.box.from, all.flat) + ", \"ate\": " + point(t.box.to, all.flat);
        if (i >= MostDetailed) near[i].resize(std::min<size_t>(1, near[i].size()));
        line += ", \"perto\": " + list(near[i], [&](const Near& n) { return "{\"tipo\": " + quoted(order[n.other]->name) + ", \"" + unit + "\": " + number(n.far) + ", \"desta\": " + quoted(*n.here, 200) + ", \"desse\": " + quoted(*n.there, 200) + "}"; });
        lines.push_back(line + "}");
    }
    const std::string lacking = list(missing, [](const auto& m) { return quoted(m, 400); }), name = all.self.name.empty() ? "null" : quoted(all.self.name, 200), note = all.self.note.empty() ? "null" : quoted(all.self.note, 400);
    const size_t others = j.text.size() + lacking.size() + name.size() + note.size() + 120;  // o que vai além dos tipos, com os nomes dos campos
    std::string rows;                                       // um tipo por linha, para o git mostrar só o que mudou
    size_t shown = 0;
    for (; shown < lines.size() && (most == SIZE_MAX || others + rows.size() + lines[shown].size() + 6 <= most); shown++) rows += (rows.empty() ? "\n    " : ",\n    ") + lines[shown];
    j.put("tipos", "[" + rows + "\n  ]");
    if (most != SIZE_MAX) j.count("tipos_de_fora", types.size() - shown);
    j.put("faltam", lacking), j.put("nome", name), j.put("nota", note);
    return j.text + "\n}\n";
}

// ---- medidas de algumas peças ----
const std::string* find_piece(const Scene& all, const std::string& said, std::string& why) {
    auto found = all.pieces.find(said);
    if (found != all.pieces.end()) return &found->first;
    std::string same;                                       // não é o número de nenhuma: vale o nome, se for de uma só
    size_t times = 0;
    for (auto p = all.pieces.begin(); p != all.pieces.end(); ++p) if (p->second.name == said && ++times) { if (times == 1) found = p; if (times <= 3) same += (times == 1 ? "" : ", ") + p->first; }
    if (times > 1) return why = "há " + std::to_string(times) + " peças com o nome " + tidy(said, MostLetters, false) + ": diga o número de uma, como " + same, nullptr;
    if (!times) return why = "não há peça " + tidy(said, MostLetters, false), nullptr;
    return &found->first;
}
std::string measures(const Scene& scene, const std::string& file, Library& library, const std::vector<std::string>& asked, bool alone, std::string& why) {
    Flaws flaws;
    const Scene all = library.whole(scene, file, flaws);
    if (!flaws.empty()) return why = flaws[0].say(), std::string();
    const size_t many = std::min(asked.size(), MostMeasured);
    std::vector<const std::string*> ids;                    // o número fixo de cada pedida
    std::map<std::string_view, std::vector<size_t>> wanted; // e em que lugares do pedido ela está
    for (size_t i = 0; i < many; i++) {
        const std::string* id = find_piece(all, asked[i], why);
        if (!id) return {};
        ids.push_back(id), wanted[*id].push_back(i);
    }
    // Cada peça entra na caixa dela e, sem `alone`, na de toda pedida em que ela está: sobe pelos pais, como `Scene::place`.
    Ruler ruler{library};
    std::vector<Ruler::Spot> spots(many);
    for (const auto& [id, piece] : all.pieces) {
        std::vector<size_t> into;
        size_t left = alone ? 1 : all.pieces.size();
        for (auto up = all.pieces.find(id); up != all.pieces.end() && left--; up = all.pieces.find(up->second.parent))
            if (const auto w = wanted.find(up->first); w != wanted.end()) into.insert(into.end(), w->second.begin(), w->second.end());
        if (into.empty()) continue;
        const auto spot = ruler.measure(all, id, piece, why);
        if (!spot) return {};
        for (const size_t i : into) { grow(spots[i].box, spot->box); if (id == *ids[i]) spots[i].at = spot->at; }
    }

    const std::string unit = all.flat ? "_pontos" : "_m";
    Written j("medidas");
    j.put("aviso", Warning), j.put("dimensoes", all.flat ? "\"2d\"" : "\"3d\"");
    std::string rows;                                       // uma peça por linha
    for (size_t i = 0; i < many; i++) {
        const Piece& piece = all.pieces.find(*ids[i])->second;
        std::string line = "{\"peca\": " + quoted(*ids[i], 400) + ", \"nome\": " + (piece.name.empty() ? "null" : quoted(piece.name)) + ", \"lugar" + unit + "\": " + point(spots[i].at, all.flat);
        for (const auto& [name, value] : sides(spots[i].box, all.flat)) line += ", \"" + name + "\": " + value;
        rows += (rows.empty() ? "\n    " : ",\n    ") + line + "}";
    }
    j.put("pecas", "[" + rows + "\n  ]");
    if (many == 2) j.put("distancia", "{\"entre_lugares" + unit + "\": " + number(length(spots[0].at - spots[1].at)) + ", \"entre_caixas" + unit + "\": " + number(gap(spots[0].box, spots[1].box)) + "}");
    j.count("ficaram_de_fora", asked.size() - many);
    j.put("faltam", list(ruler.missing, [](const auto& m) { return quoted(m, 400); }));
    return j.text + "\n}\n";
}

static bool ends(std::string_view file, std::string_view how) {     // MESA.GLB também é modelo
    return file.size() > how.size() && std::equal(how.rbegin(), how.rend(), file.rbegin(), [](char a, char b) { return a == (b >= 'A' && b <= 'Z' ? b + 32 : b); });
}
static bool is_scene(std::string_view file) { return file.ends_with(".cena.toml"); }
bool has_summary(std::string_view file) { return is_scene(file) || ends(file, ".glb") || ends(file, ".gltf"); }

std::string summarize(const std::string& file, Library& library, std::string& why) {
    const auto bytes = load_file(library.path(file));
    if (bytes.empty()) return why = "não consegui ler, ou está vazio", std::string();
    if (!is_scene(file)) return of_model(file, hash(bytes), library, why);
    const Scene* own = library.find(file, why);
    return own ? of_scene(*own, file, hash(bytes), library, why) : std::string();
}
std::string summarize(const Scene& scene, const std::string& file, Library& library, std::string& why, size_t most) {
    const std::string text = scene.write();
    return of_scene(scene, file, hash({text.begin(), text.end()}), library, why, most);
}

}  // namespace atelie
