// SPDX-License-Identifier: MIT
// A malha para desenhar: o que se lê de um glTF, e as versões de longe contra a original.
#include <array>
#include <cstdio>
#include <filesystem>
#include <map>

#include "atelie/model.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool near(Vec3 a, Vec3 b, float slack = 1e-4f) { return length(a - b) < slack; }

static float bump(Vec3 d) { return 1 + .16f * std::sin(d.x * 5 + 1) * std::sin(d.y * 4) + .07f * std::sin(d.z * 13 + d.x * 9) + .012f * std::sin(d.y * 41) * std::sin(d.x * 37); }
// Uma pedra de dois metros, de dois materiais; a imagem dá a volta, e a emenda dela divide os pontos.
static Mesh stone(int n) {
    Mesh m;
    const auto at = [&](int i, int j) {
        const float a = float(i % (2 * n)) / float(n) * 3.14159265f, b = float(j) / float(n) * 3.14159265f, r = j == 0 || j == n ? 0 : std::sin(b);
        const Vec3 d{r * std::cos(a), r * std::sin(a), j == 0 ? 1 : j == n ? -1 : std::cos(b)};
        Point p{.p = d * bump(d), .uv = {float(i) / float(n), float(j) / float(n)}};
        for (int k = 0; k < 3; k++) p.n[k] = int8_t(std::lround(d[k] * 127));
        return p;
    };
    m.levels.emplace_back();
    for (int half = 0; half < 2; half++) {
        m.materials.push_back({.name = half ? "baixo" : "cima"});
        const uint32_t first = uint32_t(m.indices.size());
        for (int j = half ? n / 2 : 0; j < (half ? n : n / 2); j++) for (int i = 0; i < 2 * n; i++) for (const auto& [x, y] : {std::pair{0, 0}, {0, 1}, {1, 1}, {0, 0}, {1, 1}, {1, 0}}) {
            m.indices.push_back(uint32_t(m.points.size())), m.points.push_back(at(i + x, j + y));
        }
        m.levels[0].parts.push_back({half, first, uint32_t(m.indices.size()) - first});
    }
    return m;
}

static float to_triangle(Vec3 p, Vec3 a, Vec3 b, Vec3 c) {  // de um ponto até o mais perto da face
    const Vec3 ab = b - a, ac = c - a, n = cross(ab, ac), ap = p - a;
    const float area = dot(n, n);
    if (area > 0) if (const float v = dot(cross(ap, ac), n) / area, w = dot(cross(ab, ap), n) / area; v >= 0 && w >= 0 && v + w <= 1) return std::fabs(dot(ap, n)) / std::sqrt(area);
    float best = INFINITY;
    for (const auto& [from, to] : {std::pair{a, b}, {b, c}, {c, a}}) { const Vec3 d = to - from; best = std::min(best, length(p - from - d * std::clamp(dot(p - from, d) / std::max(dot(d, d), 1e-20f), 0.f, 1.f))); }
    return best;
}
static size_t open_edges(const Mesh& m, const Mesh::Level& level) {
    std::map<std::array<float, 3>, uint32_t> same;
    std::map<std::pair<uint32_t, uint32_t>, int> edges;
    for (const auto& part : level.parts) for (uint32_t i = 0; i < part.count; i += 3) {
        uint32_t c[3];
        for (uint32_t k = 0; k < 3; k++) { const Vec3 p = m.points[m.indices[part.first + i + k]].p; c[k] = same.try_emplace({p.x, p.y, p.z}, uint32_t(same.size())).first->second; }
        if (c[0] != c[1] && c[1] != c[2] && c[2] != c[0]) for (int k = 0; k < 3; k++) edges[std::minmax(c[k], c[(k + 1) % 3])]++;
    }
    size_t open = 0;
    for (const auto& [e, faces] : edges) open += faces == 1;
    return open;
}

static void far_away() {
    Mesh m = stone(120);
    const size_t before = m.points.size();
    const Mesh loose = m;
    finish(m);
    check(m.points.size() < before / 5 && m.points.size() == 121 * 241, "os pontos iguais viram um só: " + std::to_string(m.points.size()));
    check(length(m.middle) < .2f && m.radius > 1 && m.radius < 1.4f, "a bola em volta: " + std::to_string(m.radius));
    bool inside = true;
    for (const Point& p : m.points) inside &= length(p.p - m.middle) <= m.radius * 1.0001f;
    check(inside, "a bola guarda todos os pontos");
    const auto sum = [](const Mesh& a) { double s = 0; for (uint32_t i = 0; i < a.indices.size(); i += 3) { const Vec3 p = a.points[a.indices[i]].p; s += dot(p, cross(a.points[a.indices[i + 1]].p, a.points[a.indices[i + 2]].p)); } return s / 6; };
    check(std::fabs(sum(m) - sum(loose)) < 1e-3 && sum(m) > 3, "arrumar não muda o volume: " + std::to_string(sum(m)));

    add_levels(m);
    printf("%zu versões\n", m.levels.size());
    check(m.levels.size() >= 6, "faz ao menos seis versões");
    const size_t points = m.points.size();
    for (size_t k = 0; k < m.levels.size(); k++) {
        const auto& level = m.levels[k];
        float away = 0;
        std::vector<std::array<Vec3, 3>> faces;
        for (const auto& part : level.parts) for (uint32_t i = 0; i < part.count; i += 3) { std::array<Vec3, 3> f; for (uint32_t c = 0; c < 3; c++) f[c] = m.points[m.indices[part.first + i + c]].p; faces.push_back(f); }
        if (k) for (size_t i = 0; i < points; i += 101) { float best = INFINITY; for (const auto& f : faces) best = std::min(best, to_triangle(m.points[i].p, f[0], f[1], f[2])); away = std::max(away, best); }
        printf("  %zu: %6zu triângulos, diz %.4f m, medido %.4f m, %zu trechos\n", k, level.triangles(), level.error, away, level.parts.size());
        check(!open_edges(m, level), "a versão " + std::to_string(k) + " abriu uma fresta");
        check(level.parts.size() == 2 && level.parts[0].material == 0 && level.parts[1].material == 1, "cada versão guarda os dois materiais");
        if (k) check(away <= level.error * 1.5f && level.error > m.levels[k - 1].error, "o que a versão " + std::to_string(k) + " se afasta");
        if (k) check(level.triangles() * 5 <= m.levels[k - 1].triangles() * 4, "cada versão é mais leve que a de antes");
    }
    for (uint32_t i : m.indices) if (i >= m.points.size()) return check(false, "índice fora da malha");
}

// Um .glb montado aqui: os números vão para o pedaço binário, e o resto é o JSON escrito no teste.
struct Glb {
    std::string bytes, views, lists;
    int count = 0;
    template <class T> int put(const std::vector<T>& v, int kind, const char* shape, size_t each) {
        const std::string comma = count ? "," : "";
        views += comma + "{\"buffer\":0,\"byteOffset\":" + std::to_string(bytes.size()) + ",\"byteLength\":" + std::to_string(v.size() * sizeof(T)) + "}";
        if (shape) lists += (lists.empty() ? "" : ",") + ("{\"bufferView\":" + std::to_string(count)) + ",\"componentType\":" + std::to_string(kind) + ",\"type\":\"" + shape + "\",\"count\":" + std::to_string(v.size() / each) + "}";
        bytes.append(reinterpret_cast<const char*>(v.data()), v.size() * sizeof(T)), bytes.resize((bytes.size() + 3) / 4 * 4);
        return count++;
    }
    void save(const std::string& path, const std::string& rest) const {
        std::string json = "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":" + std::to_string(bytes.size()) + "}],\"bufferViews\":[" + views + "],\"accessors\":[" + lists + "]," + rest + "}", out;
        json.resize((json.size() + 3) / 4 * 4, ' ');
        const auto word = [&](size_t n) { const uint32_t w = uint32_t(n); out.append(reinterpret_cast<const char*>(&w), 4); };
        word(0x46546C67), word(2), word(28 + json.size() + bytes.size()), word(json.size()), word(0x4E4F534A), out += json, word(bytes.size()), word(0x004E4942), out += bytes;
        save_file(path, out.data(), out.size());
    }
};
static const std::vector<float> Corners = {0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0};  // no glTF: um metro para o lado e um para cima, visto de frente
static const std::vector<uint16_t> Two = {0, 1, 2, 0, 2, 3};

static std::string folder;
static Mesh read(const Glb& g, const std::string& rest) {
    std::string why;
    g.save(folder + "/m.glb", rest);
    auto m = load_mesh(folder + "/m.glb", why);
    check(m.has_value(), "não leu: " + why);
    return m ? *m : Mesh{.levels = {{}}};
}
static Vec3 facing(const Mesh& m, uint32_t from) { const auto p = [&](uint32_t i) { return m.points[m.indices[from + i]].p; }; return normalize(cross(p(1) - p(0), p(2) - p(0))); }
static Vec3 leaning(const Mesh& m, uint32_t i) { const Point& p = m.points[m.indices[i]]; return normalize(Vec3{float(p.n[0]), float(p.n[1]), float(p.n[2])}); }

static void places() {
    Glb g;
    g.put(Corners, 5126, "VEC3", 3), g.put(Two, 5123, "SCALAR", 1), g.put(std::vector<float>{0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1}, 5126, "VEC3", 3);
    const std::string plain = "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1}]},{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":2},\"indices\":1}]}],";
    Mesh m = read(g, plain + "\"nodes\":[{\"mesh\":0}]");
    check(m.indices.size() == 6 && m.points.size() == 4 && m.levels.size() == 1 && m.levels[0].parts.size() == 1 && m.materials.size() == 1, "um quadrado de duas faces e quatro pontos, com o material que falta");
    check(near(m.middle, {.5f, 0, .5f}) && near(facing(m, 0), {0, -1, 0}) && near(leaning(m, 0), {0, -1, 0}, .01f), "o que olha para +z no glTF olha para -y aqui, e z é para cima");
    for (const char* mesh : {"0", "1"}) {
        m = read(g, plain + "\"nodes\":[{\"mesh\":" + mesh + ",\"scale\":[-2,1,3],\"translation\":[10,0,0]}]");
        check(near(m.middle, {9, 0, .5f}) && near(facing(m, 0), {0, -1, 0}) && near(facing(m, 3), {0, -1, 0}) && near(leaning(m, 0), {0, -1, 0}, .01f), "a peça espelhada não vira do avesso");
    }
    m = read(g, plain + "\"nodes\":[{\"mesh\":1,\"rotation\":[0,0.38268343,0,0.92387953],\"scale\":[1,1,1],\"children\":[1]},{\"mesh\":1,\"scale\":[4,1,1],\"rotation\":[0,0.38268343,0,0.92387953]}],\"scenes\":[{\"nodes\":[0]}]");
    check(m.indices.size() == 12 && m.levels[0].parts.size() == 1 && m.points.size() == 8, "duas peças do mesmo material viram um trecho só");
    bool straight = true;
    for (uint32_t i = 0; i < 12; i += 3) straight &= near(facing(m, i), leaning(m, i), .02f);
    check(straight, "a normal acompanha a peça esticada");
    for (const auto& [mode, corners] : {std::pair{"5", std::vector<float>{0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 1, 0}}, {"6", Corners}}) {
        Glb k;
        k.put(corners, 5126, "VEC3", 3);
        m = read(k, std::string("\"meshes\":[{\"primitives\":[{\"mode\":") + mode + ",\"attributes\":{\"POSITION\":0}}]}],\"nodes\":[{\"mesh\":0}]");
        check(m.indices.size() == 6 && near(facing(m, 0), {0, -1, 0}) && near(facing(m, 3), {0, -1, 0}), "em tira e em leque, todas as faces olham para o mesmo lado");
    }
    // Dois ossos: o de cima leva os pontos de cima. O lugar da peça não conta.
    g.put(std::vector<uint8_t>{0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0}, 5121, "VEC4", 4), g.put(std::vector<float>{1, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0}, 5126, "VEC4", 4);
    m = read(g, "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":2,\"JOINTS_0\":3,\"WEIGHTS_0\":4},\"indices\":1}]}],\"nodes\":[{\"mesh\":0,\"skin\":0,\"translation\":[50,0,0]},{\"children\":[2]},{\"translation\":[0,3,0]}],\"skins\":[{\"joints\":[1,2]}],\"scenes\":[{\"nodes\":[0,1]}]");
    check(near(m.middle, {.5f, 0, 2}) && near(leaning(m, 0), {0, -1, 0}, .01f), "a malha com ossos fica na pose do arquivo");
    const std::string piece = "{\"attributes\":{\"POSITION\":0,\"NORMAL\":2,\"JOINTS_0\":3,\"WEIGHTS_0\":4},\"indices\":1";
    m = read(g, "\"meshes\":[{\"primitives\":[" + piece + ",\"material\":0}," + piece + ",\"material\":1}]}],\"materials\":[{},{}],\"nodes\":[{\"mesh\":0,\"skin\":0},{\"translation\":[0,0,-7],\"children\":[2]},{\"translation\":[0,3,0]}],\"skins\":[{\"joints\":[1,2]}],\"scenes\":[{\"nodes\":[0,1]}]");
    check(m.levels[0].parts.size() == 2 && near(m.middle, {.5f, 7, 2}) && m.radius < 2.1f, "cada material da malha com ossos fica no mesmo lugar: " + std::to_string(m.radius));
}

// O personagem: a malha parada, os ossos e os movimentos. Parado, tem de ficar igual ao que `load_mesh` lê do mesmo arquivo.
static bool same_points(const Mesh& a, const Mesh& b) {
    for (const Mesh* one : {&a, &b}) for (const Point& p : one->points) {
        bool found = false;
        for (const Point& q : (one == &a ? b : a).points) found |= near(p.p, q.p, 1e-4f) && std::abs(p.n[0] - q.n[0]) + std::abs(p.n[1] - q.n[1]) + std::abs(p.n[2] - q.n[2]) < 4;
        if (!found) return false;
    }
    return a.indices.size() == b.indices.size();
}
static void figures() {
    std::string why;
    Glb g;
    g.put(Corners, 5126, "VEC3", 3), g.put(Two, 5123, "SCALAR", 1), g.put(std::vector<float>{0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1}, 5126, "VEC3", 3);
    g.put(std::vector<uint8_t>{0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0}, 5121, "VEC4", 4), g.put(std::vector<float>{1, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0}, 5126, "VEC4", 4);
    g.put(std::vector<float>{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, -1, 0, 1}, 5126, "MAT4", 16);  // 5: o de cima foi preso um metro acima
    g.put(std::vector<float>{0, 1}, 5126, "SCALAR", 1), g.put(std::vector<float>{0, 0, 0, 1, 0, 0, .70710678f, .70710678f}, 5126, "VEC4", 4);       // 6 e 7: em um segundo, um quarto de volta em torno de z
    g.put(std::vector<float>{0, .5f}, 5126, "SCALAR", 1), g.put(std::vector<float>{0, 3, 0, 0, 5, 0}, 5126, "VEC3", 3);                              // 8 e 9: aos 0,5 s, sobe de 3 para 5
    g.put(std::vector<float>{0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 1, 2, 3, 0, 0, 0}, 5126, "VEC3", 3), g.put(std::vector<float>{1, 0}, 5126, "SCALAR", 1);  // 10: cresce em curva; 11: tempo que anda para trás
    const std::string mesh = "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":2,\"JOINTS_0\":3,\"WEIGHTS_0\":4},\"indices\":1}]}],";

    // O mais simples: dois ossos, e o de cima dá um quarto de volta. Conta feita à mão: os pontos de cima, que estavam em x = 0 e 1, três metros acima,
    // vão para um metro à esquerda, a três e a quatro metros de altura.
    g.save(folder + "/f.glb", mesh + "\"nodes\":[{\"mesh\":0,\"skin\":0,\"translation\":[50,0,0]},{\"name\":\"base\",\"children\":[2]},{\"name\":\"ponta\",\"translation\":[0,3,0]}],\"skins\":[{\"joints\":[1,2]}],\"scenes\":[{\"nodes\":[0,1]}],"
                              "\"animations\":[{\"name\":\"Vira\",\"samplers\":[{\"input\":6,\"output\":7}],\"channels\":[{\"sampler\":0,\"target\":{\"node\":2,\"path\":\"rotation\"}}]}]");
    auto f = load_figure(folder + "/f.glb", why);
    auto whole = load_mesh(folder + "/f.glb", why);
    if (!f || !whole) return check(false, "não leu o personagem: " + why);
    const Skeleton& s = f->skeleton;
    check(s.bones.size() == 3 && s.joints.size() == 2 && s.find("ponta") >= 0 && s.bones[size_t(s.find("ponta"))].parent == s.find("base") && s.find("nada") == -1, "cada peça do arquivo é um osso, com o nome e o pai dela");
    check(f->mesh.pulls.size() == f->mesh.points.size() && f->mesh.points.size() == 4 && near(f->mesh.middle, {.5f, 0, .5f}), "a malha vem parada, como foi feita, com os ossos de cada ponto");
    check(same_points(posed(f->mesh, skin(s, s.rest())), *whole), "parado, o personagem é igual à malha lida de uma vez");
    check(f->clips.size() == 1 && f->clips[0].name == "Vira" && f->clips[0].seconds == 1 && f->clips[0].tracks.size() == 1, "o movimento vem com o nome e o tempo");
    Pose p = s.rest();
    sample(f->clips[0], 1, false, p);
    const Mesh turned = posed(f->mesh, skin(s, p));
    int low = 0, high = 0, still = 0;
    for (const Point& q : turned.points) low += near(q.p, {-1, 0, 3}), high += near(q.p, {-1, 0, 4}), still += near(q.p, {0, 0, 0}) || near(q.p, {1, 0, 0});
    check(low == 1 && high == 1 && still == 2, "o osso gira como o arquivo manda, já com z para cima");

    // O completo: osso escrito como tabela, com giro e tamanho; pele presa noutro lugar; uma peça dura pendurada no osso; os três jeitos de ir de uma marca a outra.
    g.save(folder + "/f.glb", mesh + "\"nodes\":[{\"mesh\":0,\"skin\":0},{\"name\":\"base\",\"matrix\":[0,0,-2,0,0,2,0,0,2,0,0,0,0,0,-7,1],\"children\":[2]},{\"name\":\"ponta\",\"translation\":[0,3,0],\"rotation\":[0.5,0.5,0.5,0.5],\"scale\":[1,2,-1],\"children\":[3]},"
                              "{\"name\":\"espada\",\"mesh\":0,\"translation\":[1,0,0]}],\"skins\":[{\"joints\":[1,2],\"inverseBindMatrices\":5}],\"scenes\":[{\"nodes\":[0,1]}],"
                              "\"animations\":[{\"name\":\"Dobra\",\"samplers\":[{\"input\":6,\"output\":7},{\"input\":8,\"output\":9,\"interpolation\":\"STEP\"},{\"input\":6,\"output\":10,\"interpolation\":\"CUBICSPLINE\"},{\"input\":11,\"output\":7}],"
                              "\"channels\":[{\"sampler\":0,\"target\":{\"node\":2,\"path\":\"rotation\"}},{\"sampler\":1,\"target\":{\"node\":2,\"path\":\"translation\"}},{\"sampler\":2,\"target\":{\"node\":1,\"path\":\"scale\"}},{\"sampler\":3,\"target\":{\"node\":3,\"path\":\"rotation\"}}]},"
                              "{\"name\":\"Torto\",\"samplers\":[{\"input\":11,\"output\":7}],\"channels\":[{\"sampler\":0,\"target\":{\"node\":3,\"path\":\"rotation\"}}]}]");
    f = load_figure(folder + "/f.glb", why), whole = load_mesh(folder + "/f.glb", why);
    if (!f || !whole) return check(false, "não leu o personagem completo: " + why);
    const Skeleton& t = f->skeleton;
    check(t.bones.size() == 4 && t.joints.size() == 3 && f->mesh.points.size() == 8, "a peça dura entra como mais um osso que puxa");
    check(same_points(posed(f->mesh, skin(t, t.rest())), *whole) && whole->radius > 3, "parado, o completo também é igual à malha lida de uma vez: giro, tamanho, tabela e pele presa noutro lugar");
    const Local& base = t.bones[size_t(t.find("base"))].rest;
    check(near(base.at, {0, 7, 0}) && near(base.size, {2, 2, 2}) && std::fabs(std::fabs(base.turn.z) - .70710678f) < 1e-5f, "o osso escrito como tabela se separa em lugar, giro e tamanho");
    check(f->clips.size() == 2 && f->clips[0].tracks.size() == 3 && f->clips[0].seconds == 1 && f->clips[1].tracks.empty() && f->clips[1].seconds == 0, "movimento com o tempo andando para trás não entra, e os outros ficam");
    const int tip = t.find("ponta"), root = t.find("base");
    p = t.rest(), sample(f->clips[0], .49f, false, p);
    check(near(p[size_t(tip)].at, {0, 0, 3}), "em degrau, o lugar espera a marca");
    sample(f->clips[0], .5f, false, p);
    check(near(p[size_t(tip)].at, {0, 0, 5}) && near(p[size_t(root)].size, {1, 2, 1.5f}), "e a curva, no meio, está a meio caminho: o tamanho troca de eixo junto com o osso");
    sample(f->clips[0], 1, false, p);
    check(near(Vec3{p[size_t(tip)].turn.x, p[size_t(tip)].turn.y, p[size_t(tip)].turn.z}, {0, -.70710678f, 0}) && near(p[size_t(root)].size, {1, 3, 2}), "o giro em torno do z do arquivo é em torno do nosso −y");
    for (const float at : {0.f, .3f, .7f, 1.f}) {           // em qualquer instante, a pose não vira número que não existe
        sample(f->clips[0], at, true, p);
        const Mesh now = posed(f->mesh, skin(t, p));
        check(std::isfinite(now.radius) && now.radius > 0, "a pose do instante " + std::to_string(at) + " é de verdade");
    }
    g.save(folder + "/f.glb", "\"nodes\":[{}]");
    check(!load_figure(folder + "/f.glb", why) && why.find("nenhuma face") != why.npos, "arquivo sem malha é recusado: " + why);
}

static std::string base64(const std::vector<uint8_t>& v) {
    static const char* const abc = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (size_t i = 0; i < v.size(); i += 3) {
        const uint32_t n = uint32_t(v[i] << 16) | uint32_t(i + 1 < v.size() ? v[i + 1] << 8 : 0) | uint32_t(i + 2 < v.size() ? v[i + 2] : 0);
        for (int k = 0; k < 4; k++) out += k <= int(std::min<size_t>(v.size() - i, 3)) ? abc[n >> (18 - 6 * k) & 63] : '=';
    }
    return out;
}
static void looks() {
    Glb g;
    g.put(Corners, 5126, "VEC3", 3), g.put(Two, 5123, "SCALAR", 1), g.put(std::vector<float>{0, 1, 1, 1, 1, 0, 0, 0}, 5126, "VEC2", 2), g.put(std::vector<float>{1, .5f, 0, 1, .5f, 0, 1, .5f, 0, 1, .5f, 0}, 5126, "VEC3", 3);
    std::vector<std::vector<uint8_t>> files;                // três tamanhos, para as três sobras da base 64
    for (int w : {2, 3, 4, 5, 6, 7}) files.push_back(encode_png(std::vector<uint8_t>(size_t(w) * 4, 200).data(), w, 1, 4));
    std::string images;
    for (auto& f : files) images += ",{\"uri\":\"data:image/png;base64," + base64(f) + "\"}";
    save_file(folder + "/ao lado.png", files[1].data(), files[1].size()), save_file(folder + "/../fora.png", files[1].data(), files[1].size());
    const int inside = g.put(files[0], 0, nullptr, 1);
    const Mesh m = read(g, "\"meshes\":[{\"primitives\":[{\"material\":1,\"attributes\":{\"POSITION\":0,\"TEXCOORD_0\":2,\"COLOR_0\":3},\"indices\":1},{\"attributes\":{\"POSITION\":0},\"indices\":1}]}],\"nodes\":[{\"mesh\":0}],"
                           "\"images\":[{\"bufferView\":" + std::to_string(inside) + ",\"mimeType\":\"image/png\"},{\"uri\":\"ao%20lado.png\"},{\"uri\":\"../fora.png\"},{\"uri\":\"nao-existe.png\"}" + images + "],\"textures\":[{\"source\":0},{\"source\":1},{\"source\":3}],"
                           "\"materials\":[{\"name\":\"liso\"},{\"name\":\"Lat\u00e3o\",\"doubleSided\":true,\"alphaMode\":\"MASK\",\"alphaCutoff\":0.3,\"emissiveFactor\":[0,1,0.5],\"normalTexture\":{\"index\":1,\"scale\":0.5},"
                           "\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.1,0.2,0.3,0.4],\"metallicFactor\":0.6,\"roughnessFactor\":0.7,\"baseColorTexture\":{\"index\":0},\"metallicRoughnessTexture\":{\"index\":2}}}]");
    if (m.materials.size() != 3 || m.levels[0].parts.size() != 2 || m.images.size() != 10) return check(false, "os materiais e as imagens do arquivo");
    const Material& a = m.materials[1];
    check(a.name == "Latão" && a.two_sided && a.cut == .3f && a.color.x == .1f && a.color.w == .4f && a.metal == .6f && a.rough == .7f && a.glow.y == 1 && a.glow.z == .5f && a.bump == .5f, "os números do material");
    check(a.color_image == 0 && a.normal_image == 1 && a.surface_image == 3 && a.glow_image == -1, "as imagens do material");
    check(m.levels[0].parts[0].material == 2 && m.levels[0].parts[1].material == 1 && m.materials[2].name == "sem material", "cada trecho com o seu material");
    check(m.images[0].width == 2 && m.images[0].channels == 4 && m.images[1].width == 3 && m.images[3].data.empty(), "a imagem de dentro do arquivo e a do lado; a que falta fica vazia");
    check(m.images[2].data.empty(), "imagem de fora da pasta do modelo não se lê");
    for (size_t i = 0; i < files.size(); i++) check(m.images[4 + i].width == int(i) + 2 && m.images[4 + i].data[0] == 200, "a imagem escrita no JSON");
    const Point& p = m.points[m.indices[m.levels[0].parts[1].first]];
    check(p.color[0] == 255 && p.color[1] == 128 && p.color[2] == 0 && p.color[3] == 255 && p.uv.x + p.uv.y == 1, "a cor e o lugar na imagem de cada ponto");
}
// O lugar da imagem na malha, que o KHR_texture_transform muda. Conta conferida à mão: primeiro a escala, depois o giro, e por fim anda.
static void fits() {
    const std::vector<float> ends = {0, 0, 2, 0, 2, 4, 0, 4};
    const auto uv = [&](const std::string& texture, const std::string& where = "\"pbrMetallicRoughness\":{\"baseColorTexture\":") {
        Glb g;
        g.put(Corners, 5126, "VEC3", 3), g.put(Two, 5123, "SCALAR", 1), g.put(ends, 5126, "VEC2", 2), g.put(std::vector<float>{.5f, .5f, .5f, .5f, .5f, .5f, .5f, .5f}, 5126, "VEC2", 2);
        const Mesh m = read(g, "\"meshes\":[{\"primitives\":[{\"material\":0,\"attributes\":{\"POSITION\":0,\"TEXCOORD_0\":2,\"TEXCOORD_1\":3},\"indices\":1}]}],\"nodes\":[{\"mesh\":0}],\"images\":[{\"uri\":\"nada.png\"}],\"textures\":[{\"source\":0}],"
                               "\"materials\":[{" + where + "{\"index\":0" + texture + "}" + (where.starts_with("\"pbr") ? "}" : "") + "}]");
        for (const Point& p : m.points) if (near(p.p, {1, 0, 1})) return p.uv;  // a quina que tem 2, 4
        return Vec2{-99, -99};
    };
    const auto is = [](Vec2 a, float x, float y) { return std::fabs(a.x - x) + std::fabs(a.y - y) < 1e-5f; };
    const std::string change = ",\"extensions\":{\"KHR_texture_transform\":{\"offset\":[0.25,0.5],\"rotation\":1.5707963,\"scale\":[0.5,0.125]";
    check(is(uv(""), 2, 4) && is(uv(",\"texCoord\":1"), .5f, .5f), "sem mudança, o lugar é o do arquivo, no conjunto que a imagem pede");
    check(is(uv(change + "}}"), .25f + .5f, .5f - 1), "a escala, o giro e o passo da imagem");
    check(is(uv(change + "}}", "\"normalTexture\":"), .75f, -.5f), "também quando só há relevo");
    check(is(uv(change + ",\"texCoord\":1}}"), .25f + .0625f, .5f - .25f), "o conjunto dito junto da mudança vale mais");
}
// O mesmo quadrado, comprimido pelo meshoptimizer 1.3. Os bytes foram feitos uma vez, com as funções encode dele.
static const std::vector<uint8_t> PackedCorners = {160, 0, 0, 1, 51, 0, 0, 0, 255, 255, 1, 51, 0, 0, 0, 126, 125, 0, 0, 1, 12, 0, 0, 0, 255, 1, 12, 0, 0, 0, 126, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static const std::vector<uint8_t> PackedTwo = {225, 240, 0, 0, 118, 135, 86, 103, 120, 169, 134, 101, 137, 104, 152, 1, 105, 0, 0}, PackedRow = {209, 0, 4, 4, 6, 8, 4, 0, 0, 0, 0};
static const std::vector<uint8_t> PackedNormals = {160, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 64, 0, 127, 127};  // inclinada: o filtro a guarda em duas contas, e não em três
static void squeezed() {
    for (const bool row : {false, true}) for (const int broken : {0, 1, 2, 3, 4}) {
        std::string bytes, views, why;
        const auto put = [&](std::vector<uint8_t> v, size_t whole, size_t count, const std::string& how) {
            if (broken == 1 && how.find("TRIANGLES") + how.find("INDICES") != 2 * how.npos) v.resize(v.size() / 2);
            if (broken == 2 && !bytes.size()) v[0] = 7;
            views += std::string(views.empty() ? "" : ",") + "{\"buffer\":1,\"byteOffset\":" + std::to_string(views.size() ? 48 : 0) + ",\"byteLength\":" + std::to_string(whole - (broken == 4 ? 4 : 0)) + (whole == 16 ? ",\"byteStride\":4" : "") + ",\"extensions\":{\"EXT_meshopt_compression\":{\"buffer\":0,\"byteOffset\":" + std::to_string(bytes.size())
                     + ",\"byteLength\":" + std::to_string(v.size()) + ",\"byteStride\":" + std::to_string(whole / count) + ",\"count\":" + std::to_string(count) + ",\"mode\":" + how + "}}}";
            bytes.append(reinterpret_cast<const char*>(v.data()), v.size()), bytes.resize((bytes.size() + 3) / 4 * 4);
        };
        put(PackedCorners, 48, 4, "\"ATTRIBUTES\""), put(row ? PackedRow : PackedTwo, 12, 6, row ? "\"INDICES\"" : "\"TRIANGLES\""), put(PackedNormals, 16, 4, "\"ATTRIBUTES\",\"filter\":\"OCTAHEDRAL\"");
        std::vector<uint8_t> raw(bytes.begin(), bytes.end());
        const std::string json = "{\"asset\":{\"version\":\"2.0\"},\"extensionsUsed\":[\"EXT_meshopt_compression\",\"KHR_mesh_quantization\"],\"extensionsRequired\":[\"EXT_meshopt_compression\",\"KHR_mesh_quantization\"],"
            "\"buffers\":[{\"byteLength\":" + std::to_string(raw.size()) + ",\"uri\":\"data:application/octet-stream;base64," + base64(raw) + "\"},{\"byteLength\":64,\"extensions\":{\"EXT_meshopt_compression\":{\"fallback\":true}}}],\"bufferViews\":[" + views + "],"
            "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"type\":\"VEC3\",\"count\":" + (broken == 3 ? "3" : "4") + "},{\"bufferView\":1,\"componentType\":5123,\"type\":\"SCALAR\",\"count\":6},{\"bufferView\":2,\"componentType\":5120,\"normalized\":true,\"type\":\"VEC3\",\"count\":" + (broken == 3 ? "3" : "4") + "}],"
            "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":2},\"indices\":1}]}],\"nodes\":[{\"mesh\":0}]}";
        save_file(folder + "/apertado.gltf", json.data(), json.size());
        const auto m = load_mesh(folder + "/apertado.gltf", why);
        if (broken) { check(!m && !why.empty(), broken == 3 ? "face que aponta para ponto que não existe, vista só depois de abrir" : "lista comprimida estragada diz por quê"); continue; }
        if (!m) { check(false, "não abriu o comprimido: " + why); continue; }
        check(m->points.size() == 4 && m->indices.size() == 6 && near(m->middle, {.5f, 0, .5f}) && near(facing(*m, 0), {0, -1, 0}) && near(facing(*m, 3), {0, -1, 0}) && near(leaning(*m, 0), normalize(Vec3{64, -63, 0}), .02f), "a malha comprimida abre igual à outra");
    }
}
static void refused() {
    std::string why;
    check(!load_mesh(folder + "/nada.glb", why) && !why.empty(), "arquivo que não existe diz por quê");
    Glb g;
    g.put(Corners, 5126, "VEC3", 3);
    g.save(folder + "/linhas.glb", "\"meshes\":[{\"primitives\":[{\"mode\":1,\"attributes\":{\"POSITION\":0}}]}],\"nodes\":[{\"mesh\":0}]");
    why.clear();
    check(!load_mesh(folder + "/linhas.glb", why) && why.find("nenhuma face") != why.npos, "modelo sem face diz por quê: " + why);

    Glb k;
    k.put(Corners, 5126, "VEC3", 3), k.put(Two, 5123, "SCALAR", 1);
    const std::string mesh = "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1}]}],";
    const auto says = [&](const std::string& rest, const std::string& word) {
        why.clear(), k.save(folder + "/k.glb", mesh + rest);
        return !load_mesh(folder + "/k.glb", why) && why.find(word) != why.npos;
    };
    const std::string node = "\"nodes\":[{\"mesh\":0}],\"images\":[{\"uri\":\"a.webp\"}],";
    check(says(node + "\"textures\":[{\"extensions\":{\"EXT_texture_webp\":{\"source\":0}}}]", "WebP") && says(node + "\"textures\":[{\"extensions\":{\"KHR_texture_basisu\":{\"source\":0}}}]", "KTX2"), "imagem que não se abre é dita, e não vira branco: " + why);
    check(!says(node + "\"textures\":[{\"source\":0,\"extensions\":{\"EXT_texture_webp\":{\"source\":0}}}]", ""), "com a PNG ao lado da WebP, abre");
    check(says("\"nodes\":[{\"mesh\":0,\"children\":[1]},{\"mesh\":0}],\"scenes\":[{\"nodes\":[0,0]}]", "repete"), "a mesma peça duas vezes na cena");
    check(!says("\"nodes\":[{\"mesh\":0}],\"images\":[{\"uri\":\".\"},{\"uri\":\"%2e%2e/fora.png\"},{\"uri\":\"/etc/hostname\"}]", ""), "a imagem que é uma pasta, ou de fora, fica vazia, e o modelo abre");
    Glb bones;                                              // dois ossos e um lugar de osso só: ler o segundo seria ler fora da lista
    bones.put(Corners, 5126, "VEC3", 3), bones.put(Two, 5123, "SCALAR", 1), bones.put(std::vector<float>(16, 1), 5126, "MAT4", 16);
    why.clear(), bones.save(folder + "/ossos.glb", mesh + "\"nodes\":[{\"mesh\":0,\"skin\":0},{\"children\":[2]},{}],\"skins\":[{\"joints\":[1,2],\"inverseBindMatrices\":2}],\"scenes\":[{\"nodes\":[0,1]}]");
    check(!load_mesh(folder + "/ossos.glb", why) && why.find("ossos") != why.npos, "mais ossos do que lugares de osso: " + why);
    const auto big = encode_png(std::vector<uint8_t>(size_t(8192) * 8192).data(), 8192, 8192, 1);
    save_file(folder + "/grande.png", big.data(), big.size());
    std::string many;
    for (int i = 0; i < 40; i++) many += std::string(i ? "," : "") + "{\"uri\":\"grande.png\"}";
    check(says("\"nodes\":[{\"mesh\":0}],\"images\":[" + many + "]", "4 GB"), "imagens demais para a memória");

    Mesh bare;
    for (const Vec3 p : {Vec3{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}) bare.indices.push_back(uint32_t(bare.points.size())), bare.points.push_back({.p = p});
    bare.levels.push_back({{{0, 0, 3}}}), finish(bare);
    check(bare.materials.size() == 1 && bare.levels[0].parts[0].material == 0, "malha feita por código sem material ganha um liso");
}

int main(int count, char** words) {                         // a pasta vem de quem chama: na memória, pasta aberta como arquivo não falha como no disco
    const auto here = (count > 1 ? std::filesystem::path(words[1]) : std::filesystem::temp_directory_path()) / ("atelie-malha-" + std::to_string(std::filesystem::file_time_type::clock::now().time_since_epoch().count()));
    folder = (here / "modelos").string();
    std::filesystem::create_directories(folder);
    far_away(), places(), looks(), fits(), squeezed(), refused(), figures();
    std::filesystem::remove_all(here);
    printf("%d conferências, %d erros\n", done, errors);
    return errors != 0;
}
