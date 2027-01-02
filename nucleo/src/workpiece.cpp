// SPDX-License-Identifier: MIT
#include "atelie/workpiece.h"

#include <array>
#include <cstdio>

namespace atelie {
constexpr double NoArea = 1e-12;                            // em metros quadrados, e em UV ao quadrado: menos que isto não é triângulo
constexpr float Against = -1e-3f;                           // o cosseno entre a normal e a face: abaixo disto, ela aponta para dentro
constexpr float UvSlack = 1e-6f;                            // quanto um UV pode passar de 0 ou de 1 na peça que promete ficar dentro
constexpr std::array<std::string_view, 8> Rules{"tamanho", "ponto", "triângulo", "furo", "face virada", "uv", "normal", "grade"};  // na ordem de DefectRule

std::string_view rule_name(DefectRule r) { return Rules[size_t(r)]; }

static std::string plain(double v) { return Value(v).write(); }
static std::string plain(float v) { return Value(v).write(); }
static std::string place(Vec3 p) { return "(" + plain(p.x) + ", " + plain(p.y) + ", " + plain(p.z) + ") m"; }
static std::string many(size_t n, const char* one, const char* more) { return std::to_string(n) + " " + (n == 1 ? one : more); }
static bool number(Vec3 p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }
static std::string first_point(size_t i) { return "o primeiro é o ponto " + std::to_string(i); }
static std::string first_triangle(size_t t) { return "o primeiro é o triângulo " + std::to_string(t); }
static double nearest(double v, double step) { return std::fabs(v - std::round(v / step) * step); }  // quanto falta para o múltiplo mais perto

namespace {
struct Found { size_t count = 0; long triangle = -1, point = -1; Vec3 at; std::string more; };  // um tipo de defeito, enquanto se conta; `more` é do primeiro
struct Edge { uint64_t ends; uint32_t corner; };            // os dois pontos, o menor na frente, e o canto do triângulo de onde ela sai: triângulo * 3 + canto
}  // namespace

std::vector<Defect> inspect(const Workpiece& s, const Promise& promise) {
    std::vector<Defect> out;
    const size_t points = s.positions.size(), triangles = s.triangles();
    // O primeiro de cada tipo é o que fica; os outros só entram na conta.
    const auto note = [](Found& f, long triangle, long point, Vec3 at, std::string more = {}) { if (!f.count++) f.triangle = triangle, f.point = point, f.at = at, f.more = std::move(more); };
    const auto refuse = [&](DefectRule rule, const Found& f, const std::string& what, bool somewhere = true) {
        if (!f.count) return;
        std::string where = f.more;
        if (somewhere) where += std::string(where.empty() ? "" : ", ") + "em " + place(f.at);
        out.push_back({rule, std::string(rule_name(rule)) + ": " + what + (where.empty() ? "" : "; " + where), f.count, f.triangle, f.point, f.at});
    };
    const auto corner_of = [&](size_t t) { return std::array<uint32_t, 3>{s.indices[t * 3], s.indices[t * 3 + 1], s.indices[t * 3 + 2]}; };

    // ---- tamanho: as listas batem umas com as outras? ----
    std::string why;
    if (triangles > MostTriangles || points > MostTriangles * 3) why = "a peça tem " + many(triangles, "triângulo", "triângulos") + " e " + many(points, "ponto", "pontos") + ", e o teto é de " + std::to_string(MostTriangles) + " triângulos, com três pontos cada";
    else if (s.indices.empty()) why = "a peça não tem nenhum triângulo";
    else if (s.indices.size() % 3) why = "os índices são " + std::to_string(s.indices.size()) + ", e três fazem um triângulo: " + (s.indices.size() % 3 == 1 ? "sobra 1" : "sobram 2");
    else if (!s.normals.empty() && s.normals.size() != points) why = "há " + many(s.normals.size(), "normal", "normais") + " para " + many(points, "ponto", "pontos") + ": é uma por ponto";
    else if (!s.uvs.empty() && s.uvs.size() != points) why = "há " + std::to_string(s.uvs.size()) + " UV para " + many(points, "ponto", "pontos") + ": é um por ponto";
    if (!why.empty()) return out.push_back({DefectRule::Size, std::string(rule_name(DefectRule::Size)) + ": " + why, 1, -1, -1, {}}), out;
    Found beyond;
    for (size_t i = 0; i < s.indices.size(); i++) if (s.indices[i] >= points) note(beyond, long(i / 3), -1, {}, "o primeiro é o triângulo " + std::to_string(i / 3) + ", que pede o ponto " + std::to_string(s.indices[i]));
    refuse(DefectRule::Size, beyond, many(beyond.count, "índice aponta", "índices apontam") + " para ponto que não existe: a peça tem " + many(points, "ponto", "pontos"), false);
    if (!out.empty()) return out;

    // ---- ponto: é número, e algum triângulo o usa? ----
    std::vector<uint8_t> used(points);
    for (const uint32_t i : s.indices) used[i] = 1;
    Found lost, loose;
    for (size_t i = 0; i < points; i++) {
        if (!number(s.positions[i])) note(lost, -1, long(i), {}, first_point(i));
        else if (!used[i]) note(loose, -1, long(i), s.positions[i], first_point(i));
    }
    refuse(DefectRule::Point, lost, many(lost.count, "ponto com posição", "pontos com posição") + " que não é número", false);
    if (!out.empty()) return out;
    refuse(DefectRule::Point, loose, many(loose.count, "ponto solto", "pontos soltos") + ", que nenhum triângulo usa");

    // ---- os pontos que estão no mesmo lugar são um só: é por eles que se vê o que encosta em quê ----
    std::vector<uint32_t> order(points), same(points);
    for (uint32_t i = 0; i < points; i++) order[i] = i;
    const auto key = [&](uint32_t i) { const Vec3 p = s.positions[i]; return std::array<float, 3>{p.x, p.y, p.z}; };  // comparados como números: o zero negativo é o mesmo lugar
    std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) { const auto ka = key(a), kb = key(b); return ka != kb ? ka < kb : a < b; });
    for (size_t i = 0; i < points; i++) same[order[i]] = i && key(order[i]) == key(order[i - 1]) ? same[order[i - 1]] : order[i];  // o de menor índice responde por todos

    // ---- triângulo: tem área? ----
    std::vector<uint8_t> flat(triangles);                   // sem área: fica fora das regras seguintes
    std::vector<Vec3> facing(triangles);                    // para onde a face olha, de tamanho um
    Found twice, thin;
    double volume = 0;
    const Vec3 from = s.positions[s.indices[0]];            // o volume a partir de um ponto da peça: longe da origem, a conta não perde casas
    for (size_t t = 0; t < triangles; t++) {
        const auto [a, b, c] = corner_of(t);
        const Vec3 pa = s.positions[a], pb = s.positions[b], pc = s.positions[c];
        const Vec3 middle = (pa + pb + pc) * (1 / 3.f);
        const double ux = double(pb.x) - pa.x, uy = double(pb.y) - pa.y, uz = double(pb.z) - pa.z, vx = double(pc.x) - pa.x, vy = double(pc.y) - pa.y, vz = double(pc.z) - pa.z;
        const double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx, twice_area = std::sqrt(nx * nx + ny * ny + nz * nz);
        if (a == b || b == c || c == a) flat[t] = 1, note(twice, long(t), -1, middle, first_triangle(t) + ", com os pontos " + std::to_string(a) + ", " + std::to_string(b) + " e " + std::to_string(c));
        else if (!(twice_area > NoArea * 2)) flat[t] = 1, note(thin, long(t), -1, middle, first_triangle(t));
        if (flat[t]) continue;
        facing[t] = {float(nx / twice_area), float(ny / twice_area), float(nz / twice_area)};
        const double o[3] = {double(pa.x) - from.x, double(pa.y) - from.y, double(pa.z) - from.z};
        volume += (o[0] * nx + o[1] * ny + o[2] * nz) / 6;
    }
    refuse(DefectRule::Triangle, twice, many(twice.count, "triângulo repete", "triângulos repetem") + " um ponto, e não " + (twice.count == 1 ? "tem" : "têm") + " área");
    refuse(DefectRule::Triangle, thin, many(thin.count, "triângulo", "triângulos") + " com área zero: os três pontos estão em linha, ou no mesmo lugar");

    // ---- furo e face virada: cada aresta tem dois triângulos, e cada um passa por ela num sentido ----
    std::vector<Edge> edges;
    edges.reserve(triangles * 3);
    for (size_t t = 0; t < triangles; t++) if (!flat[t]) for (uint32_t k = 0; k < 3; k++) {
        const uint32_t from = same[s.indices[t * 3 + k]], to = same[s.indices[t * 3 + (k + 1) % 3]];
        edges.push_back({uint64_t(std::min(from, to)) << 32 | std::max(from, to), uint32_t(t * 3 + k)});
    }
    std::sort(edges.begin(), edges.end(), [](const Edge& a, const Edge& b) { return a.ends != b.ends ? a.ends < b.ends : a.corner < b.corner; });
    const auto from_of = [&](const Edge& e) { return s.indices[e.corner]; };
    const auto to_of = [&](const Edge& e) { return s.indices[e.corner / 3 * 3 + (e.corner % 3 + 1) % 3]; };
    const auto middle_of = [&](const Edge& e) { return (s.positions[from_of(e)] + s.positions[to_of(e)]) * .5f; };
    const auto between = [&](const Edge& e) { return "entre os pontos " + std::to_string(from_of(e)) + " e " + std::to_string(to_of(e)); };
    Found open, crowded, turned;
    std::vector<uint32_t> rim;                              // os pontos de borda, cada lugar uma vez
    // O primeiro é o do triângulo de menor índice: a ordem das arestas é a dos pontos, que a pessoa não vê.
    const auto earlier = [&](Found& f, const Edge& e, std::string more) {
        f.count++;
        if (f.triangle < 0 || long(e.corner / 3) < f.triangle) f.triangle = long(e.corner / 3), f.point = long(from_of(e)), f.at = middle_of(e), f.more = std::move(more);
    };
    for (size_t i = 0, j = 0; i < edges.size(); i = j) {
        while (j < edges.size() && edges[j].ends == edges[i].ends) j++;
        const Edge& e = edges[i];
        if (j - i == 1) {
            rim.push_back(uint32_t(e.ends >> 32)), rim.push_back(uint32_t(e.ends));
            earlier(open, e, "a primeira é do triângulo " + std::to_string(e.corner / 3) + ", " + between(e));
        } else if (j - i > 2) {
            earlier(crowded, e, "a primeira tem " + std::to_string(j - i) + ", a começar do triângulo " + std::to_string(e.corner / 3) + ", " + between(e));
        } else if ((same[from_of(e)] == uint32_t(e.ends >> 32)) == (same[from_of(edges[i + 1])] == uint32_t(e.ends >> 32))) {  // os dois vão no mesmo sentido: um deles está virado
            earlier(turned, e, "a primeira é a dos triângulos " + std::to_string(e.corner / 3) + " e " + std::to_string(edges[i + 1].corner / 3) + ", " + between(e));
        }
    }
    if (promise.closed) refuse(DefectRule::Hole, open, many(open.count, "aresta de borda", "arestas de borda") + ", com um triângulo só, numa peça que o contrato diz fechada");
    refuse(DefectRule::Hole, crowded, many(crowded.count, "aresta", "arestas") + " com mais de dois triângulos: ali a peça não tem dentro e fora");
    refuse(DefectRule::Flipped, turned, many(turned.count, "aresta", "arestas") + " em que os dois triângulos vizinhos giram ao contrário um do outro: um deles está virado");
    if (!edges.empty() && !open.count && !crowded.count && !turned.count && volume < 0) {  // fechada e toda no mesmo sentido: o sinal do volume diz qual
        Found inside;
        inside.count = edges.size() / 3, inside.triangle = long(edges[0].corner / 3), inside.at = middle_of(edges[0]);
        refuse(DefectRule::Flipped, inside, "a peça inteira está do avesso: o volume dela dá " + plain(float(volume)) + " m³, e os " + std::to_string(inside.count) + " triângulos giram no sentido do relógio para quem olha de fora", false);
    }

    // ---- uv ----
    Found no_uv, lost_uv, outside, flat_uv;
    if (s.uvs.empty()) note(no_uv, -1, 0, s.positions[0]), no_uv.count = points;
    else {
        std::vector<uint8_t> good(points);
        for (size_t i = 0; i < points; i++) {
            const Vec2 uv = s.uvs[i];
            good[i] = std::isfinite(uv.x) && std::isfinite(uv.y);
            if (!good[i]) note(lost_uv, -1, long(i), s.positions[i], first_point(i));
            else if (promise.uv_inside && (std::min(uv.x, uv.y) < -UvSlack || std::max(uv.x, uv.y) > 1 + UvSlack)) note(outside, -1, long(i), s.positions[i], first_point(i) + ", com UV (" + plain(uv.x) + ", " + plain(uv.y) + ")");
        }
        for (size_t t = 0; t < triangles; t++) if (!flat[t]) {
            const auto [a, b, c] = corner_of(t);
            if (!good[a] || !good[b] || !good[c]) continue;
            const double area = (double(s.uvs[b].x) - s.uvs[a].x) * (double(s.uvs[c].y) - s.uvs[a].y) - (double(s.uvs[b].y) - s.uvs[a].y) * (double(s.uvs[c].x) - s.uvs[a].x);
            if (!(std::fabs(area) > NoArea * 2)) note(flat_uv, long(t), -1, (s.positions[a] + s.positions[b] + s.positions[c]) * (1 / 3.f), first_triangle(t));
        }
    }
    refuse(DefectRule::Uv, no_uv, "a peça não tem UV: falta " + std::string(points == 1 ? "no" : "nos") + " " + many(points, "ponto", "pontos") + " dela", false);
    refuse(DefectRule::Uv, lost_uv, many(lost_uv.count, "ponto com UV", "pontos com UV") + " que não é número");
    refuse(DefectRule::Uv, outside, many(outside.count, "ponto com UV", "pontos com UV") + " fora do intervalo de 0 a 1, que o contrato promete");
    refuse(DefectRule::Uv, flat_uv, many(flat_uv.count, "triângulo", "triângulos") + " com área zero no UV: a imagem não tem o que mostrar ali");

    // ---- normal ----
    Found no_normal, lost_normal, sized, against;
    if (s.normals.empty()) note(no_normal, -1, 0, s.positions[0]), no_normal.count = points;
    else {
        std::vector<uint8_t> good(points);
        for (size_t i = 0; i < points; i++) {
            const float size_of = length(s.normals[i]);
            if (!number(s.normals[i]) || !std::isfinite(size_of)) note(lost_normal, -1, long(i), s.positions[i], first_point(i));
            else if (std::fabs(size_of - 1) > NormalSlack) note(sized, -1, long(i), s.positions[i], first_point(i) + ", com tamanho " + plain(size_of));
            good[i] = size_of > 0 && std::isfinite(size_of);
        }
        for (size_t t = 0; t < triangles; t++) if (!flat[t]) for (const uint32_t i : corner_of(t)) if (good[i] && dot(s.normals[i], facing[t]) < Against * length(s.normals[i])) {
            note(against, long(t), long(i), s.positions[i], first_triangle(t) + ", no ponto " + std::to_string(i));
            break;
        }
    }
    refuse(DefectRule::Normal, no_normal, "a peça não tem normais: falta " + std::string(points == 1 ? "no" : "nos") + " " + many(points, "ponto", "pontos") + " dela", false);
    refuse(DefectRule::Normal, lost_normal, many(lost_normal.count, "ponto com normal", "pontos com normal") + " que não é número");
    refuse(DefectRule::Normal, sized, many(sized.count, "ponto com normal", "pontos com normal") + " de tamanho diferente de 1, além da folga de " + plain(NormalSlack));
    refuse(DefectRule::Normal, against, many(against.count, "triângulo", "triângulos") + " com normal que aponta contra a face");

    // ---- grade: a caixa e os pontos de borda caem nos múltiplos do passo ----
    if (promise.gridded()) {
        constexpr const char* Axes = "xyz";
        const std::string step_said = "a grade é de " + plain(promise.grid[0]) + " x " + plain(promise.grid[1]) + " x " + plain(promise.grid[2]) + " m, com folga de " + plain(promise.grid_slack) + " m";
        const auto off = [&](Vec3 p, int axis) { return promise.grid[axis] > 0 ? nearest(double(p[axis]), promise.grid[axis]) : 0; };
        const auto said = [&](uint32_t i, int axis) { return std::string(1, Axes[axis]) + " = " + plain(s.positions[i][axis]) + " no ponto " + std::to_string(i) + ", a " + plain(std::round(off(s.positions[i], axis) * 1e6) / 1e6) + " m da grade"; };
        Found box, border;
        for (int axis = 0; axis < 3; axis++) if (promise.grid[axis] > 0) {
            long least = -1, most = -1;                     // os pontos que fazem os dois lados da caixa neste eixo
            for (size_t i = 0; i < points; i++) if (used[i]) {
                if (least < 0 || s.positions[i][axis] < s.positions[size_t(least)][axis]) least = long(i);
                if (most < 0 || s.positions[i][axis] > s.positions[size_t(most)][axis]) most = long(i);
            }
            for (const long i : {least, most}) if (off(s.positions[size_t(i)], axis) > promise.grid_slack) note(box, -1, i, s.positions[size_t(i)], "o primeiro é " + said(uint32_t(i), axis));
        }
        std::sort(rim.begin(), rim.end());
        rim.erase(std::unique(rim.begin(), rim.end()), rim.end());
        if (!promise.closed) for (const uint32_t i : rim) for (int axis = 0; axis < 3; axis++) if (off(s.positions[i], axis) > promise.grid_slack) {  // na fechada, a borda já é furo
            note(border, -1, long(i), s.positions[i], "o primeiro é " + said(i, axis));
            break;
        }
        refuse(DefectRule::Grid, box, many(box.count, "lado da caixa da peça", "lados da caixa da peça") + " fora da grade: " + step_said);
        refuse(DefectRule::Grid, border, many(border.count, "ponto de borda", "pontos de borda") + " fora da grade, onde a peça encosta na vizinha: " + step_said);
    }
    return out;
}

// ---- a mesma peça ----
static std::string exact(float v) { char text[32]; snprintf(text, sizeof text, "%.9g", double(v)); return text; }  // com todas as casas: a diferença pode estar na última
static bool differ(float a, float b, double slack) { return slack > 0 ? !(std::fabs(double(a) - b) <= slack) : std::memcmp(&a, &b, sizeof a) != 0; }

std::string first_difference(const Workpiece& a, const Workpiece& b, double slack) {
    const auto counts = [](const char* what, size_t one, size_t other) { return one == other ? std::string() : "uma tem " + std::to_string(one) + " " + what + ", e a outra, " + std::to_string(other); };
    for (const std::string& why : {counts("pontos", a.positions.size(), b.positions.size()), counts("índices", a.indices.size(), b.indices.size()), counts("normais", a.normals.size(), b.normals.size()), counts("UV", a.uvs.size(), b.uvs.size())})
        if (!why.empty()) return why;
    const std::string within = slack > 0 ? ", e a folga é de " + plain(slack) : std::string(", e não há folga: têm de ser iguais bit a bit");
    const auto lists = [&](const char* what, const float* one, const float* other, size_t count, size_t each) -> std::string {
        for (size_t i = 0; i < count * each; i++) if (differ(one[i], other[i], slack)) {
            std::string said = std::string(what) + " do ponto " + std::to_string(i / each) + " é (", second;
            for (size_t k = i / each * each; k < (i / each + 1) * each; k++) said += (k % each ? ", " : "") + exact(one[k]), second += (k % each ? ", " : "") + exact(other[k]);
            return said + ") numa e (" + second + ") na outra" + within;
        }
        return {};
    };
    const auto floats = [](const auto& list) { return reinterpret_cast<const float*>(list.data()); };  // Vec2 e Vec3 são só os números, um depois do outro
    if (std::string why = lists("a posição", floats(a.positions), floats(b.positions), a.positions.size(), 3); !why.empty()) return why;
    if (std::string why = lists("a normal", floats(a.normals), floats(b.normals), a.normals.size(), 3); !why.empty()) return why;
    if (std::string why = lists("o UV", floats(a.uvs), floats(b.uvs), a.uvs.size(), 2); !why.empty()) return why;
    for (size_t i = 0; i < a.indices.size(); i++) if (a.indices[i] != b.indices[i])
        return "o triângulo " + std::to_string(i / 3) + " usa o ponto " + std::to_string(a.indices[i]) + " numa e o " + std::to_string(b.indices[i]) + " na outra, no canto " + std::to_string(i % 3);
    return {};
}

}  // namespace atelie
