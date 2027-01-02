// SPDX-License-Identifier: MIT
// A conferência de peça: um módulo de parede feito aqui passa em tudo, e cada cópia com um defeito só é recusada pela regra dele, que diz quantos são e onde; duas rodadas iguais, e o tempo. Com --blender, a mesma seed no Blender de verdade.
#include <chrono>
#include <cstdio>
#include <fstream>

#include "atelie/workpiece.h"
#include "atelie/sidecar.h"

using namespace atelie;
using Clock = std::chrono::steady_clock;
constexpr int Skip = 77;                                    // o código que o ctest lê como pulado
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool has(const std::string& text, std::string_view part) { return text.find(part) != text.npos; }
static std::string read_all(const std::string& path) { std::ifstream file(path, std::ios::binary); return {std::istreambuf_iterator<char>(file), {}}; }

// Uma caixa com cada lado dividido em n × n quadrados. Cada lado tem os seus pontos, com a normal para fora e o UV de 0 a 1, como sai de uma ferramenta:
// a peça só fecha para quem junta os pontos que estão no mesmo lugar. Os lados vêm na ordem -x, +x, -y, +y, -z, +z.
// Com n = 1, o lado f tem os pontos 4f a 4f+3 e os triângulos 2f, com os pontos 4f, 4f+1 e 4f+3, e 2f+1, com 4f, 4f+3 e 4f+2.
static Workpiece box(Vec3 from, Vec3 to, int n = 1) {
    Workpiece s;
    const auto along = [&](int axis, int i) { return i == 0 ? from[axis] : i == n ? to[axis] : from[axis] + (to[axis] - from[axis]) * float(i) / float(n); };  // a mesma conta em todos os lados: os pontos coincidem bit a bit
    for (int axis = 0; axis < 3; axis++) for (int side = 0; side < 2; side++) {
        const int u = (axis + (side ? 1 : 2)) % 3, v = (axis + (side ? 2 : 1)) % 3;  // u × v aponta para fora
        const uint32_t first = uint32_t(s.positions.size());
        Vec3 normal;
        normal[axis] = side ? 1.f : -1.f;
        for (int j = 0; j <= n; j++) for (int i = 0; i <= n; i++) {
            Vec3 p;
            p[axis] = side ? to[axis] : from[axis], p[u] = along(u, i), p[v] = along(v, j);
            s.positions.push_back(p), s.normals.push_back(normal), s.uvs.push_back({float(i) / float(n), float(j) / float(n)});
        }
        for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
            const uint32_t a = first + uint32_t(j * (n + 1) + i), b = a + 1, c = a + uint32_t(n) + 2, d = a + uint32_t(n) + 1;
            s.indices.insert(s.indices.end(), {a, b, c, a, c, d});
        }
    }
    return s;
}
// A peça sem estes triângulos, e sem os pontos que ficaram sem uso: quem tira um lado não deixa ponto solto. Os que ficam seguem na mesma ordem.
static Workpiece without(const Workpiece& s, std::initializer_list<size_t> triangles) {
    Workpiece out;
    std::vector<long> moved(s.positions.size(), -1);
    for (size_t t = 0; t < s.triangles(); t++) if (std::find(triangles.begin(), triangles.end(), t) == triangles.end()) for (size_t k = 0; k < 3; k++) moved[s.indices[t * 3 + k]] = 0, out.indices.push_back(s.indices[t * 3 + k]);
    for (size_t i = 0; i < moved.size(); i++) if (moved[i] == 0) moved[i] = long(out.positions.size()), out.positions.push_back(s.positions[i]), out.normals.push_back(s.normals[i]), out.uvs.push_back(s.uvs[i]);
    for (uint32_t& i : out.indices) i = uint32_t(moved[i]);
    return out;
}
static uint32_t add(Workpiece& s, Vec3 p, Vec3 normal, Vec2 uv) { return s.positions.push_back(p), s.normals.push_back(normal), s.uvs.push_back(uv), uint32_t(s.positions.size() - 1); }

static std::string said(const std::vector<Defect>& all) {
    std::string out;
    for (const Defect& d : all) out += "\n    " + d.what;
    return out.empty() ? "\n    nenhum defeito" : out;
}
constexpr long Any = -2;
// Recusada só por esta regra, e um dos defeitos dela diz isto, com esta conta e com o primeiro neste triângulo e neste ponto.
static void refused(const Workpiece& s, const Promise& promise, DefectRule rule, std::string_view says, size_t count, long triangle, long point, const std::string& what) {
    const auto all = inspect(s, promise);
    const bool alone = !all.empty() && std::all_of(all.begin(), all.end(), [&](const Defect& d) { return d.rule == rule && d.what.starts_with(std::string(rule_name(rule)) + ": "); });
    const bool told = std::any_of(all.begin(), all.end(), [&](const Defect& d) { return has(d.what, says) && d.count == count && (triangle == Any || d.triangle == triangle) && (point == Any || d.point == point); });
    check(alone && told, what + ": esperava só a regra '" + std::string(rule_name(rule)) + "', " + std::to_string(count) + " vez(es), com '" + std::string(says) + "', e veio:" + said(all));
}
static void accepted(const Workpiece& s, const Promise& promise, const std::string& what) {
    const auto all = inspect(s, promise);
    check(all.empty(), what + ", e veio:" + said(all));
}

// O módulo de parede: 2 m de largura, 0,5 de espessura e 3 de altura, com o canto na origem.
static Workpiece wall() { return box({0, 0, 0}, {2, .5f, 3}); }
static Promise strict() {                                   // o contrato mais exigente: fechada, na grade e com o UV dentro
    Promise p;
    p.closed = true, p.uv_inside = true, p.grid[0] = .5, p.grid[1] = .25, p.grid[2] = .5;
    return p;
}
static Promise open() { Promise p = strict(); p.closed = false; return p; }

static void good() {
    const Workpiece s = wall();
    check(s.triangles() == 12 && s.positions.size() == 24 && s.normals.size() == 24 && s.uvs.size() == 24, "a caixa do teste tem 12 triângulos e 24 pontos");
    accepted(s, strict(), "a peça boa passa em todas as regras, com o contrato mais exigente");
    accepted(s, {}, "e com o contrato que não promete nada");
    accepted(box({0, 0, 0}, {2, .5f, 3}, 5), strict(), "também com cada lado dividido");
    accepted(box({1000, -2000, 500}, {1002, -1999.5f, 503}), strict(), "e longe da origem");
    Workpiece zero = s;
    for (Vec3& p : zero.positions) if (p.x == 0) p.x = -0.f;
    zero.positions[0].x = 0;
    accepted(zero, strict(), "o zero negativo é o mesmo lugar que o zero");
    check(rule_name(DefectRule::Hole) == "furo" && rule_name(DefectRule::Flipped) == "face virada" && rule_name(DefectRule::Uv) == "uv" && rule_name(DefectRule::Normal) == "normal" && rule_name(DefectRule::Grid) == "grade" && rule_name(DefectRule::Size) == "tamanho" &&
          rule_name(DefectRule::Point) == "ponto" && rule_name(DefectRule::Triangle) == "triângulo", "cada regra tem o nome do guia");
}

static void holes() {
    const Workpiece s = wall();
    const Workpiece holed = without(s, {11});                   // metade do lado de cima
    refused(holed, strict(), DefectRule::Hole, "3 arestas de borda, com um triângulo só, numa peça que o contrato diz fechada; a primeira é do triângulo 0, entre os pontos 1 e 3, em (0, 0.25, 3) m", 3, 0, 1, "o furo de um triângulo que falta");
    accepted(holed, open(), "a mesma abertura, na peça que o contrato não diz fechada, é de propósito");
    refused(without(s, {10, 11}), strict(), DefectRule::Hole, "4 arestas de borda", 4, 0, Any, "o lado que falta inteiro");
    Workpiece fin = s;                                          // uma aba a mais, presa na aresta de cima do lado +x: a aresta fica com três triângulos
    const uint32_t tip = add(fin, {2.5f, 0, 3}, {0, 0, 1}, {.5f, .5f});
    fin.indices.insert(fin.indices.end(), {21, tip, 23});
    refused(fin, open(), DefectRule::Hole, "1 aresta com mais de dois triângulos: ali a peça não tem dentro e fora; a primeira tem 3, a começar do triângulo 3, entre os pontos 7 e 6, em (2, 0.25, 3) m", 1, 3, 7, "a aresta com três triângulos, mesmo na peça aberta");
    refused(fin, strict(), DefectRule::Hole, "2 arestas de borda", 2, 12, Any, "e na fechada a aba ainda tem borda");
}

static void flipped() {
    const Workpiece s = wall();
    Workpiece one = s;                                          // o triângulo 11 virado, com pontos só dele e a normal virada junto: só o sentido o denuncia
    one.normals[22] = -one.normals[22];
    const uint32_t a = add(one, s.positions[20], -s.normals[20], s.uvs[20]), c = add(one, s.positions[23], -s.normals[23], s.uvs[23]);
    one.indices[33] = a, one.indices[34] = 22, one.indices[35] = c;
    refused(one, strict(), DefectRule::Flipped, "3 arestas em que os dois triângulos vizinhos giram ao contrário um do outro: um deles está virado; a primeira é a dos triângulos 0 e 11, entre os pontos 1 e 3, em (0, 0.25, 3) m", 3, 0, 1, "um triângulo virado entre os vizinhos");
    refused(one, open(), DefectRule::Flipped, "3 arestas", 3, 0, 1, "também na peça aberta");
    Workpiece inside = s;                                       // todos virados, e as normais junto: nenhum vizinho discorda, e só o volume diz
    for (size_t t = 0; t < inside.triangles(); t++) std::swap(inside.indices[t * 3 + 1], inside.indices[t * 3 + 2]);
    for (Vec3& n : inside.normals) n = -n;
    refused(inside, strict(), DefectRule::Flipped, "a peça inteira está do avesso: o volume dela dá -3 m³, e os 12 triângulos giram no sentido do relógio para quem olha de fora", 12, Any, Any, "a peça fechada inteira do avesso");
    refused(inside, {}, DefectRule::Flipped, "do avesso", 12, Any, Any, "e quem fecha de fato é conferido mesmo sem prometer");
}

static void uvs() {
    const Workpiece s = wall();
    Workpiece none = s;
    none.uvs.clear();
    refused(none, strict(), DefectRule::Uv, "a peça não tem UV: falta nos 24 pontos dela", 24, Any, Any, "a peça sem UV");
    Workpiece lost = s;
    lost.uvs[5].x = NAN;
    refused(lost, strict(), DefectRule::Uv, "1 ponto com UV que não é número; o primeiro é o ponto 5, em (2, 0.5, 0) m", 1, -1, 5, "o UV que não é número");
    lost.uvs[5].x = INFINITY, lost.uvs[9].y = NAN;
    refused(lost, {}, DefectRule::Uv, "2 pontos com UV que não é número; o primeiro é o ponto 5", 2, -1, 5, "dois deles, e o infinito também não é número");
    Workpiece out = s;
    out.uvs[7] = {1.5f, .5f};
    refused(out, strict(), DefectRule::Uv, "1 ponto com UV fora do intervalo de 0 a 1, que o contrato promete; o primeiro é o ponto 7, com UV (1.5, 0.5), em (2, 0.5, 3) m", 1, -1, 7, "o UV fora de 0 a 1");
    accepted(out, {}, "que só é defeito na peça que promete ficar dentro");
    out.uvs[7] = {-.25f, .5f};
    refused(out, strict(), DefectRule::Uv, "com UV (-0.25, 0.5)", 1, -1, 7, "abaixo de zero também");
    Workpiece flat = s;
    for (size_t i = 8; i < 12; i++) flat.uvs[i] = {.5f, .5f};  // o lado -y inteiro num ponto só da imagem
    refused(flat, strict(), DefectRule::Uv, "2 triângulos com área zero no UV: a imagem não tem o que mostrar ali; o primeiro é o triângulo 4, em", 2, 4, -1, "o triângulo sem área no UV");
}

static void normals() {
    const Workpiece s = wall();
    Workpiece none = s;
    none.normals.clear();
    refused(none, strict(), DefectRule::Normal, "a peça não tem normais: falta nos 24 pontos dela", 24, Any, Any, "a peça sem normal");
    Workpiece lost = s;
    lost.normals[9].y = NAN;
    refused(lost, strict(), DefectRule::Normal, "1 ponto com normal que não é número; o primeiro é o ponto 9, em (2, 0, 0) m", 1, -1, 9, "a normal que não é número");
    Workpiece sized = s;
    sized.normals[9] = sized.normals[9] * .5f;
    refused(sized, strict(), DefectRule::Normal, "1 ponto com normal de tamanho diferente de 1, além da folga de 0.02; o primeiro é o ponto 9, com tamanho 0.5, em (2, 0, 0) m", 1, -1, 9, "a normal de tamanho 0,5");
    sized.normals[9] = s.normals[9] * 1.03f;
    refused(sized, strict(), DefectRule::Normal, "com tamanho 1.03", 1, -1, 9, "a comprida demais");
    sized.normals[9] = {};
    refused(sized, strict(), DefectRule::Normal, "com tamanho 0", 1, -1, 9, "a de tamanho zero");
    sized.normals[9] = s.normals[9] * 1.015f;
    accepted(sized, strict(), "dentro da folga, o tamanho passa");
    Workpiece back = s;
    back.normals[9] = -back.normals[9];                     // o ponto 9 é só do triângulo 4
    refused(back, strict(), DefectRule::Normal, "1 triângulo com normal que aponta contra a face; o primeiro é o triângulo 4, no ponto 9, em (2, 0, 0) m", 1, 4, 9, "a normal que aponta para dentro");
    back.normals[8] = -back.normals[8];                     // o 8 é dos dois triângulos do lado
    refused(back, strict(), DefectRule::Normal, "2 triângulos com normal que aponta contra a face; o primeiro é o triângulo 4, no ponto 8", 2, 4, 8, "cada triângulo conta uma vez");
    Workpiece leaning = s;
    leaning.normals[9] = normalize(Vec3{.9f, -.1f, 0});     // quase deitada na face, mas do lado de fora
    accepted(leaning, strict(), "a normal inclinada, como a de uma quina arredondada, passa");
}

static void grid() {
    const Workpiece s = wall();
    Workpiece moved = s;
    for (Vec3& p : moved.positions) p.x += .1f;
    refused(moved, strict(), DefectRule::Grid, "2 lados da caixa da peça fora da grade: a grade é de 0.5 x 0.25 x 0.5 m, com folga de 0.0001 m; o primeiro é x = 0.1 no ponto 0, a 0.1 m da grade, em (0.1, 0, 0) m", 2, -1, 0, "a peça fora da grade");
    Promise only_z;
    only_z.closed = true, only_z.grid[2] = .5;
    accepted(moved, only_z, "o eixo sem passo fica livre");
    accepted(moved, {}, "e sem grade no contrato não há o que cobrar");
    Workpiece near = s;
    for (Vec3& p : near.positions) p.y += .00005f;
    accepted(near, strict(), "dentro da folga, passa");
    Workpiece tall = box({0, 0, 0}, {2, .5f, 2.8f});
    refused(tall, strict(), DefectRule::Grid, "1 lado da caixa da peça fora da grade", 1, -1, Any, "a altura que não é múltiplo do passo");

    Workpiece cup = without(s, {10, 11});                       // sem o lado de cima: a boca é por onde ela encosta na vizinha
    accepted(cup, open(), "a peça aberta com a borda na grade passa");
    for (Vec3& p : cup.positions) if (p.x == 2 && p.y == .5f && p.z == 3) p.x = 1.9f;  // um canto da boca para dentro: a caixa continua a mesma
    refused(cup, open(), DefectRule::Grid, "1 ponto de borda fora da grade, onde a peça encosta na vizinha: a grade é de 0.5 x 0.25 x 0.5 m, com folga de 0.0001 m; o primeiro é x = 1.9 no ponto 7, a 0.1 m da grade, em (1.9, 0.5, 3) m", 1, -1, 7, "o ponto de borda fora da grade");
    Promise free_x = open();
    free_x.grid[0] = 0;
    accepted(cup, free_x, "e no eixo livre ele passa");
}

static void degenerate() {
    const Workpiece s = wall();
    Workpiece twice = s;
    twice.indices.insert(twice.indices.end(), {0, 0, 1});
    refused(twice, strict(), DefectRule::Triangle, "1 triângulo repete um ponto, e não tem área; o primeiro é o triângulo 12, com os pontos 0, 0 e 1, em (0, 0, 1) m", 1, 12, -1, "o triângulo com índice repetido");
    Workpiece thin = s;                                         // três pontos em linha, na aresta do lado -x
    const uint32_t middle = add(thin, {0, 0, 1.5f}, s.normals[0], {.5f, 0});
    thin.indices.insert(thin.indices.end(), {0, middle, 1});
    refused(thin, strict(), DefectRule::Triangle, "1 triângulo com área zero: os três pontos estão em linha, ou no mesmo lugar; o primeiro é o triângulo 12, em (0, 0, 1.5) m", 1, 12, -1, "o triângulo com área zero");

    Workpiece lost = s;
    lost.positions[3].z = NAN;
    refused(lost, strict(), DefectRule::Point, "1 ponto com posição que não é número; o primeiro é o ponto 3", 1, -1, 3, "o ponto que não é número");
    lost.positions[3].z = INFINITY, lost.positions[20].x = NAN;
    refused(lost, strict(), DefectRule::Point, "2 pontos com posição que não é número; o primeiro é o ponto 3", 2, -1, 3, "dois deles, e o infinito");
    Workpiece loose = s;
    add(loose, {1, .25f, 1.5f}, {0, 0, 1}, {.5f, .5f});
    refused(loose, strict(), DefectRule::Point, "1 ponto solto, que nenhum triângulo usa; o primeiro é o ponto 24, em (1, 0.25, 1.5) m", 1, -1, 24, "o ponto solto");
    add(loose, {9.1f, 9.1f, 9.1f}, {0, 0, 1}, {.5f, .5f});
    refused(loose, strict(), DefectRule::Point, "2 pontos soltos", 2, -1, 24, "que não entra na caixa da peça, nem fora da grade");
}

static void sizes() {
    const Workpiece s = wall();
    refused({}, strict(), DefectRule::Size, "a peça não tem nenhum triângulo", 1, -1, -1, "a peça vazia");
    Workpiece odd = s;
    odd.indices.push_back(0);
    refused(odd, strict(), DefectRule::Size, "os índices são 37, e três fazem um triângulo: sobra 1", 1, -1, -1, "índices que não fecham triângulos");
    Workpiece beyond = s;
    beyond.indices[5] = 99;
    refused(beyond, strict(), DefectRule::Size, "1 índice aponta para ponto que não existe: a peça tem 24 pontos; o primeiro é o triângulo 1, que pede o ponto 99", 1, 1, -1, "o índice além dos pontos");
    Workpiece fewer = s;
    fewer.normals.pop_back();
    refused(fewer, strict(), DefectRule::Size, "há 23 normais para 24 pontos: é uma por ponto", 1, -1, -1, "normais a menos");
    fewer = s, fewer.uvs.push_back({});
    refused(fewer, strict(), DefectRule::Size, "há 25 UV para 24 pontos: é um por ponto", 1, -1, -1, "UV a mais");
    Workpiece huge;
    huge.positions.resize(3), huge.indices.resize((MostTriangles + 1) * 3);
    refused(huge, strict(), DefectRule::Size, "a peça tem 2000001 triângulos e 3 pontos, e o teto é de 2000000 triângulos", 1, -1, -1, "a peça acima do teto");

    Workpiece both = without(s, {11});                          // dois defeitos de regras diferentes: os dois são ditos
    both.uvs.clear();
    const auto all = inspect(both, strict());
    check(all.size() == 2 && all[0].rule == DefectRule::Hole && all[1].rule == DefectRule::Uv, "cada regra quebrada é dita, na ordem do guia:" + said(all));
}

static void same() {
    const Workpiece s = wall();
    check(first_difference(s, wall()).empty(), "a mesma peça, feita duas vezes, é igual bit a bit");
    Workpiece b = s;
    b.positions[5].y += 1e-6f;
    std::string why = first_difference(s, b);
    check(why == "a posição do ponto 5 é (2, 0.5, 0) numa e (2, 0.500001013, 0) na outra, e não há folga: têm de ser iguais bit a bit", "um milésimo de milímetro de diferença é dito, com o ponto e os dois valores: " + why);
    check(first_difference(s, b, 1e-5).empty(), "e cabe na folga de um centésimo de milímetro");
    why = first_difference(s, b, 1e-7);
    check(has(why, "a posição do ponto 5") && has(why, "e a folga é de "), "mas não na de um décimo de milésimo: " + why);
    b = s, b.positions[0].x = -0.f;
    check(has(first_difference(s, b), "a posição do ponto 0") && first_difference(s, b, 1e-9).empty(), "bit a bit, até o zero negativo é outro; com folga, não");
    b = s, b.normals[7].z = .5f;
    check(has(first_difference(s, b), "a normal do ponto 7 é (1, 0, 0) numa e (1, 0, 0.5) na outra"), "a normal também é comparada: " + first_difference(s, b));
    b = s, b.uvs[2].x = .25f;
    check(has(first_difference(s, b), "o UV do ponto 2 é (0, 1) numa e (0.25, 1) na outra"), "e o UV: " + first_difference(s, b));
    b = s, std::swap(b.indices[9], b.indices[10]);
    check(first_difference(s, b, 1) == "o triângulo 3 usa o ponto 4 numa e o 7 na outra, no canto 0", "os índices não têm folga: " + first_difference(s, b, 1));
    b = s, add(b, {}, {}, {});
    check(first_difference(s, b) == "uma tem 24 pontos, e a outra, 25", "o tamanho vem antes: " + first_difference(s, b));
    b = s, b.indices.resize(33);
    check(first_difference(s, b) == "uma tem 36 índices, e a outra, 33", "dos índices também");
    b = s, b.uvs.clear();
    check(first_difference(s, b) == "uma tem 24 UV, e a outra, 0" && !first_difference(b, s).empty(), "e o do UV, de qualquer lado");
    b = s, b.positions[5].y = NAN;
    check(!first_difference(s, b, 1).empty() && first_difference(b, b).empty(), "o que não é número nunca cabe na folga");
}

// O tempo, para o guia. O teto do teste é folgado, porque a validação roda com prioridade baixa e ao lado de outros testes: o que ele pega é a conta quadrática.
static void time() {
    for (const auto& [n, ceiling] : {std::pair{32, .5}, {130, 5.}}) {
        const Workpiece s = box({0, 0, 0}, {2, .5f, 3}, n);
        double best = 1e9;
        std::vector<Defect> all;
        for (int i = 0; i < 3; i++) {
            const auto start = Clock::now();
            all = inspect(s, strict());
            best = std::min(best, std::chrono::duration<double>(Clock::now() - start).count());
        }
        check(all.empty() && best < ceiling, "a peça de " + std::to_string(s.triangles()) + " triângulos passa, em menos de " + std::to_string(ceiling) + " s:" + said(all));
        Workpiece b = s;
        const auto start = Clock::now();
        const bool equal = first_difference(s, b).empty();
        const double compared = std::chrono::duration<double>(Clock::now() - start).count();
        check(equal, "e é igual à cópia dela");
        printf("%zu triângulos e %zu pontos: conferida em %.1f ms, comparada em %.2f ms\n", s.triangles(), s.positions.size(), best * 1000, compared * 1000);
    }
}

// ---- com o Blender de verdade ----
// O que pontes/blender/testes/malha.py imprime: uma linha por lista, com o nome e os bytes em hexadecimal. Enquanto a malha não vem pela memória, é assim que o teste a recebe.
static std::optional<Workpiece> parse(const std::string& text) {
    Workpiece s;
    const auto bytes = [&](std::string_view name) {
        std::string raw;
        const size_t at = text.find(std::string(name) + " ");
        const size_t end = at == text.npos ? at : text.find('\n', at);
        if (end == text.npos) return raw;
        const std::string_view hex = std::string_view(text).substr(at + name.size() + 1, end - at - name.size() - 1);
        const auto digit = [](char c) { return c >= 'a' ? c - 'a' + 10 : c - '0'; };
        for (size_t i = 0; i + 1 < hex.size(); i += 2) raw += char(digit(hex[i]) * 16 + digit(hex[i + 1]));
        return raw;
    };
    const auto fill = [&](std::string_view name, auto& list) {
        const std::string raw = bytes(name);
        list.resize(raw.size() / sizeof list[0]);
        std::memcpy(static_cast<void*>(list.data()), raw.data(), list.size() * sizeof list[0]);
    };
    fill("posicoes", s.positions), fill("normais", s.normals), fill("uv", s.uvs), fill("indices", s.indices);
    if (s.positions.empty() || s.indices.empty()) return std::nullopt;
    return s;
}

static int blender(const std::string& folder) {
    std::string why;
    const auto setup = blender_setup(folder + "/espera.py", why);
    if (!setup) return printf("pulado: %s\n", why.c_str()), Skip;
    if (std::find(setup->command.begin(), setup->command.end(), "--background") == setup->command.end()) return printf("ERRO: o Blender seria aberto com janela, e o teste não o sobe\n"), 1;
    Flaws flaws;
    const auto tool = Tool::load(folder + "/exemplos/pedra.ferramenta.toml", flaws);
    check(tool && tool->promise.closed && tool->promise.repeat_slack == 0, "o contrato da pedra é aceito, e promete peça fechada e rodadas iguais bit a bit");
    if (!tool) return 1;
    const std::string script = read_all(folder + "/exemplos/" + tool->script) + "\n" + read_all(folder + "/testes/malha.py");
    Sidecar beside(*setup);
    const auto make = [&](int seed, const std::string& before = "") -> std::optional<Workpiece> {
        const auto values = tool->fill({{"semente", seed}}, flaws);
        const SidecarReply reply = values ? beside.run(before + script, tool->script, *values, 60) : SidecarReply{};
        check(reply.ok(), "a pedra de semente " + std::to_string(seed) + " é feita: " + reply.say());
        return reply.ok() ? parse(reply.output) : std::nullopt;
    };
    const auto a = make(7), b = make(7), c = make(8);
    check(a && b && c, "as três rodadas devolvem a malha");
    if (a && b && c) {
        why = first_difference(*a, *b, tool->promise.repeat_slack);
        check(why.empty(), "duas rodadas com as mesmas medidas e a mesma semente dão a mesma pedra, bit a bit: " + why);
        why = first_difference(*a, *c, tool->promise.repeat_slack);
        check(!why.empty() && a->positions.size() == c->positions.size(), "e outra semente dá outra pedra");
        printf("outra semente: %s\n", why.c_str());
        accepted(*a, tool->promise, "a pedra do exemplo passa na conferência");
        accepted(*c, tool->promise, "a de outra semente também");
        printf("a pedra tem %zu triângulos e %zu pontos\n", a->triangles(), a->positions.size());
    }
    // A ferramenta que sorteia sem olhar a semente: as mesmas medidas dão pedras diferentes, e a comparação percebe.
    const std::string careless = "import random\nmedidas = dict(medidas, semente=random.SystemRandom().getrandbits(30))\n";
    const auto d = make(7, careless), e = make(7, careless);
    check(d && e && !first_difference(*d, *e).empty(), "a ferramenta que não respeita a semente é percebida");
    check(beside.close(), "o Blender fecha");
    return 0;
}

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    int code = 0;
    if (mode == "--blender") code = blender(argc > 2 ? argv[2] : ".");
    else good(), holes(), flipped(), uvs(), normals(), grid(), degenerate(), sizes(), same(), time();
    if (code == Skip) return code;
    printf("%d conferências, %d erros\n", done, errors);
    return errors || done < (mode == "--blender" ? 8 : 60) ? 1 : code;
}
