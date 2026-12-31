// SPDX-License-Identifier: MIT
// A cena que vira colisão: cada peça para onde se vê, girada, esticada ou espelhada; o que não serve é dito, e o resto entra.
#include <cstdio>

#include "atelie/solids.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool near(float a, float b, float by = .002f) { return std::fabs(a - b) <= by; }
static bool near(Vec3 a, Vec3 b, float by = .002f) { return near(a.x, b.x, by) && near(a.y, b.y, by) && near(a.z, b.z, by); }

static Mesh made(const std::vector<Vec3>& points, const std::vector<uint32_t>& indices, float cut = 0) {
    Mesh m;
    for (const Vec3 p : points) m.points.push_back({.p = p});
    m.indices = indices, m.materials.push_back({.cut = cut}), m.levels.push_back({{{0, 0, uint32_t(indices.size())}}});
    finish(m);
    return m;
}
// Uma cunha, que não é igual de nenhum lado: 4 m em x, 2 em y e 1 de altura no lado de x = 0, com a quina em cima da origem.
static const std::vector<Vec3> Wedge = {{0, 0, 0}, {4, 0, 0}, {4, 2, 0}, {0, 2, 0}, {0, 0, 1}, {0, 2, 1}};
static const std::vector<uint32_t> WedgeFaces = {0, 2, 1, 0, 3, 2, 0, 1, 4, 1, 2, 5, 1, 5, 4, 2, 3, 5, 0, 4, 5, 0, 5, 3};
static std::vector<Vec3> ball_points;
static Mesh ball() {                                        // uma bola de 1 m de raio, com faces de sobra
    constexpr int Around = 128, Up = 64;
    std::vector<uint32_t> faces;
    ball_points.clear();
    for (int i = 0; i <= Up; i++) for (int j = 0; j <= Around; j++) {
        const float a = float(M_PI) * float(i) / Up, b = 2 * float(M_PI) * float(j % Around) / Around;
        ball_points.push_back({std::sin(a) * std::cos(b), std::sin(a) * std::sin(b), std::cos(a)});
        if (const uint32_t k = uint32_t(i * (Around + 1) + j); i < Up && j < Around) faces.insert(faces.end(), {k, k + Around + 1, k + 1, k + 1, k + Around + 1, k + Around + 2});
    }
    return made(ball_points, faces);
}
static int opened = 0;
static std::optional<Mesh> supply(const std::string& file, std::string& why) {
    opened++;
    if (file == "cunha.glb") return made(Wedge, WedgeFaces);
    if (file == "arvore.glb") {                             // copa e tronco com o mesmo material recortado: a imagem é furada só à esquerda
        Mesh m = made({}, {}, .5f);
        for (const float x : {0.f, 10.f}) for (const Vec3 p : {Vec3{0, 0, 0}, {2, 0, 0}, {0, 0, 2}}) m.indices.push_back(uint32_t(m.points.size())), m.points.push_back({.p = p + Vec3{x, 0, 0}, .uv = {x == 0 ? p.x * .2f : 1.55f + p.x * .2f, p.z * .5f}});
        for (const Vec3 p : {Vec3{2, 0, 0}, {2, 0, 2}, {0, 0, 2}}) m.indices.push_back(uint32_t(m.points.size())), m.points.push_back({.p = p, .uv = {1.7f, .1f}});  // a outra metade da folha, em que a imagem é inteira
        m.levels[0].parts[0].count = 9, m.materials[0].color_image = 0;
        m.images.push_back({8, 2, 4, std::vector<uint8_t>(64, 255)});
        for (const int x : {1, 3, 8, 9, 10, 11}) m.images[0].data[size_t(x) * 4 + 3] = 0;
        return finish(m), m;
    }
    if (file == "grade.glb") {                              // um pano de 2 m todo furado pela imagem: não há face que pare alguém
        Mesh m = made({}, {}, .5f);
        for (const Vec3 p : {Vec3{0, 0, 0}, {2, 0, 0}, {0, 0, 2}, {2, 0, 0}, {2, 0, 2}, {0, 0, 2}}) m.indices.push_back(uint32_t(m.points.size())), m.points.push_back({.p = p, .uv = {p.x * .2f, .5f + p.z * .25f}});
        m.levels[0].parts[0].count = 6, m.materials[0].color_image = 0;
        m.images.push_back({8, 2, 4, std::vector<uint8_t>(64, 255)});
        for (const int x : {8, 9, 10, 11}) m.images[0].data[size_t(x) * 4 + 3] = 0;
        return finish(m), m;
    }
    if (file == "bola.glb") return ball();
    return why = file + ": não existe", std::nullopt;
}

using Fields = std::map<std::string, Value, std::less<>>;
static Value list(double x, double y, double z) { return Value::Numbers{x, y, z}; }
static Piece piece(Fields fields, const std::string& parent = "") { Piece p; p.fields = std::move(fields), p.parent = parent; return p; }

// Bate de todo lado em cada peça e confere, com a conta feita à mão, onde a malha posta no lugar dela está.
static bool matches(const World& w, const Solids& s, const std::string& id, const Affine& at, const std::vector<Vec3>& points, const std::vector<uint32_t>& faces, float by) {
    const auto body = s.bodies.find(id);
    if (body == s.bodies.end()) return false;
    int hits = 0;
    for (size_t f = 0; f < faces.size(); f += 3) {          // contra o meio de cada face, vindo de fora
        const Vec3 a = at.apply(points[faces[f]]), b = at.apply(points[faces[f + 1]]), c = at.apply(points[faces[f + 2]]), middle = (a + b + c) * (1 / 3.f);
        Vec3 out = cross(b - a, c - a);
        if (length(out) < 1e-7f) continue;
        out = normalize(out) * (dot(cross(at.x, at.y), at.z) < 0 ? -1.f : 1.f);
        const auto hit = w.ray(middle + out * .3f, out * -.6f);
        if (!hit || hit->body.id != body->second.id || !near(hit->at, middle, by)) return false;
        hits++;
    }
    return hits > 0;
}

// Solta uma caixa pequena sobre a rampa da cunha e vê se ela fica. O raio bate nos dois lados de uma face; o que cai só é parado pelo lado de fora.
static bool holds(World& w, const Affine& at) {
    const Vec3 on = at.apply({2, 1, .5f});
    const Body box = w.add(Shape::box({.3f, .3f, .3f}), {.at = {{}, on + Vec3{0, 0, .5f}}, .motion = Motion::Free, .friction = 1});
    for (int i = 0; i < 120; i++) w.step();
    const float z = w.place(box).t.z;
    w.remove(box);
    return z > on.z - .05f && z < on.z + .5f;
}

static void places() {
    Scene s;
    s.pieces["reta"] = piece({{"malha.arquivo", "cunha.glb"}});
    s.pieces["girada"] = piece({{"malha.arquivo", "cunha.glb"}, {"lugar.em", list(20, 0, 3)}, {"lugar.giro", list(30, -50, 110)}});
    s.pieces["esticada"] = piece({{"malha.arquivo", "cunha.glb"}, {"lugar.em", list(40, 0, 0)}, {"lugar.giro", list(10, 20, 200)}, {"lugar.escala", list(.5, 3, 2)}});
    s.pieces["espelhada"] = piece({{"malha.arquivo", "cunha.glb"}, {"lugar.em", list(60, 0, 0)}, {"lugar.giro", list(0, 40, 70)}, {"lugar.escala", list(-1, 1, 2)}});
    s.pieces["pai"] = piece({{"lugar.em", list(80, 0, 0)}, {"lugar.escala", list(1, 3, 1)}});
    s.pieces["torta"] = piece({{"malha.arquivo", "cunha.glb"}, {"lugar.giro", list(0, 0, 35)}}, "pai");  // girada dentro de um pai esticado: os eixos deixam de ser retos
    s.pieces["filha"] = piece({{"malha.arquivo", "cunha.glb"}, {"lugar.em", list(0, 20, 0)}}, "girada");
    s.pieces["virada"] = piece({{"malha.arquivo", "cunha.glb"}, {"lugar.em", list(100, 0, 0)}, {"lugar.escala", list(-1, 1, 1)}});
    s.pieces["pai virado"] = piece({{"lugar.em", list(120, 0, 0)}, {"lugar.escala", list(1, 3, 1)}});
    s.pieces["torta virada"] = piece({{"malha.arquivo", "cunha.glb"}, {"lugar.giro", list(0, 0, 35)}, {"lugar.escala", list(-1, 1, 1)}}, "pai virado");  // torta e espelhada: as faces trocam de lado
    World w;
    Flaws flaws;
    opened = 0;
    const Solids solids(w, s, supply, flaws);
    for (const auto& f : flaws) check(false, "sem defeito: " + f.say());
    check(solids.bodies.size() == 8 && w.size() == 8, "oito peças, oito corpos; quem não tem malha não vira nada");
    for (const char* id : {"reta", "girada", "esticada", "espelhada", "torta", "filha", "virada", "torta virada"}) check(matches(w, solids, id, s.place(id), Wedge, WedgeFaces, .002f), std::string(id) + ": para onde se vê, face por face");
    check(opened == 1 && solids.shapes == 3, "um arquivo se lê uma vez, e a forma se divide; só as tortas precisam da delas");
    for (const char* id : {"reta", "torta", "virada", "torta virada"}) check(holds(w, s.place(id)), std::string(id) + ": o que cai em cima fica em cima");
    const auto hit = w.ray({1, 1, 5}, {0, 0, -10});
    check(hit && solids.piece(hit->body) && *solids.piece(hit->body) == "reta", "e se sabe em que peça bateu");
    check(!solids.piece(Body{}), "um corpo que não é da cena não tem peça");
    bool in = true;
    for (const auto& [id, body] : solids.bodies) for (const Vec3 p : Wedge) for (int k = 0; k < 3; k++) { const float v = s.place(id).apply(p)[k]; in &= v >= solids.low[k] - .001f && v <= solids.high[k] + .001f; }
    std::erase_if(s.pieces, [](const auto& p) { return p.first != "reta"; });
    World one;
    const Solids alone(one, s, supply, flaws);
    check(in && near(alone.low, {0, 0, 0}) && near(alone.high, {4, 2, 1}), "a caixa em que tudo cabe");
}

static void light() {
    Scene s;
    s.pieces["bola"] = piece({{"malha.arquivo", "bola.glb"}});
    World w;
    Flaws flaws;
    const Solids few(w, s, supply, flaws);
    const size_t all = ball().indices.size() / 3;
    check(few.triangles * 4 < all && few.triangles > 20, "a forma fica leve: de " + std::to_string(all) + " triângulos para " + std::to_string(few.triangles));
    const auto far = [](const World& in, Vec3 middle, float radius) {  // quanto a bola se afasta da de verdade, no pior lugar
        float worst = 0;
        for (const Vec3 p : ball_points) {
            std::optional<Hit> hit;
            for (const float aside : {.0001f, .0003f, .0007f}) if (!hit) hit = in.ray(middle + (p * 1.5f + Vec3{aside, aside * 2, aside * 1.5f}) * radius, p * (-1.5f * radius));  // o raio que passa bem na emenda de duas faces pode escapar
            worst = std::max(worst, hit ? std::fabs(length(hit->at - middle) - radius) : 99);
        }
        return worst;
    };
    float worst = far(w, {}, 1);
    check(worst <= .02f, "e não se afasta mais de 2 cm da que se vê: " + std::to_string(worst));

    s.pieces["enorme"] = piece({{"malha.arquivo", "bola.glb"}, {"lugar.em", list(100, 0, 0)}, {"lugar.escala", list(20, 20, 20)}});
    World big;
    const Solids more(big, s, supply, flaws);
    worst = far(big, {100, 0, 0}, 20);
    check(more.shapes == 1 && more.triangles > few.triangles && worst <= .03f, "vinte vezes maior, os 2 cm continuam: " + std::to_string(worst));
    check(flaws.empty(), "sem defeito");
}

static void chosen() {
    Scene s;
    s.pieces["arvore"] = piece({{"malha.arquivo", "arvore.glb"}, {"lugar.em", list(60, 0, 0)}});
    s.pieces["fantasma"] = piece({{"malha.arquivo", "cunha.glb"}, {"lugar.em", list(10, 0, 0)}, {"colisao.forma", "nenhuma"}});
    s.pieces["caixa"] = piece({{"malha.arquivo", "cunha.glb"}, {"lugar.em", list(20, 0, 0)}, {"lugar.giro", list(0, 0, 90)}, {"lugar.escala", list(1, 1, -2)}, {"colisao.forma", "caixa"}});
    s.pieces["parede"] = piece({{"lugar.em", list(30, 0, 1)}, {"colisao.medida", list(4, .2, 2)}});  // invisível, sem modelo nenhum
    s.pieces["luz"] = piece({{"luz.forca", 3.}, {"lugar.em", list(40, 0, 0)}});
    s.pieces["sebe"] = piece({{"malha.arquivo", "grade.glb"}, {"lugar.em", list(80, 0, 0)}});
    s.pieces["grade"] = piece({{"malha.arquivo", "grade.glb"}, {"lugar.em", list(90, 0, 0)}, {"colisao.forma", "caixa"}});
    s.pieces["copa"] = piece({{"malha.arquivo", "arvore.glb"}, {"lugar.em", list(100, 0, 0)}, {"colisao.forma", "caixa"}});
    World w;
    Flaws flaws;
    const Solids solids(w, s, supply, flaws, {.friction = .9f, .group = 3});
    for (const auto& f : flaws) check(false, "sem defeito: " + f.say());
    check(solids.bodies.size() == 5 && !solids.bodies.contains("fantasma") && !solids.bodies.contains("luz") && !solids.bodies.contains("sebe"), "peça sem colisão, luz e modelo todo furado não param ninguém");
    check(!w.ray({81, -1, 1}, {0, 2, 0}) && w.ray({91, -1, 1}, {0, 2, 0}) && w.ray({90.1f, -1, 1.9f}, {0, 2, 0}) && !w.ray({92.1f, -1, 1}, {0, 2, 0}), "pedida a caixa, o modelo todo furado para: é a caixa em volta do que se vê");
    check(w.ray({100.5f, -1, .5f}, {0, 2, 0}) && w.ray({111, -1, 1}, {0, 2, 0}) && w.ray({105, -1, 1}, {0, 2, 0}), "e a da árvore pega a copa furada também");
    check(!w.ray({60.5f, -1, .5f}, {0, 2, 0}) && !w.ray({61.5f, -1, 1.5f}, {0, 2, 0}) && w.ray({70.5f, -1, .5f}, {0, 2, 0}), "da árvore, passa-se pela folha e se bate no tronco, com o mesmo material");
    auto hit = w.ray({19, 3.5f, -5}, {0, 0, 10});           // a cunha teria ali 12 cm; a caixa, a altura toda, e virada para baixo
    check(hit && near(hit->at.z, -2), "a caixa é a do modelo, girada e virada com ele");
    check(!w.ray({21, 1, -5}, {0, 0, 10}), "e só ali");
    hit = w.ray({30, -5, 1.9f}, {0, 10, 0});
    check(hit && near(hit->at.y, -.1f) && !w.ray({30, -5, 2.1f}, {0, 10, 0}) && !w.ray({32.1f, -5, 1}, {0, 10, 0}), "a parede invisível tem a medida dita");
    check(w.ray({30, -5, 1}, {0, 10, 0}, 1 << 3) && !w.ray({30, -5, 1}, {0, 10, 0}, 1), "e o grupo pedido");
}

static void refused() {
    const auto says = [](Fields fields, const std::string& field, const std::string& word) {
        Scene s;
        s.pieces["boa"] = piece({{"malha.arquivo", "cunha.glb"}, {"lugar.em", list(50, 0, 0)}});
        s.pieces["ruim"] = piece(std::move(fields));
        World w;
        Flaws flaws;
        const Solids solids(w, s, supply, flaws);
        const bool ok = flaws.size() == 1 && flaws[0].piece == "ruim" && flaws[0].field == field && flaws[0].what.find(word) != std::string::npos && solids.bodies.size() == 1 && w.size() == 1;
        check(ok, "diz o que há com a peça, e o resto entra: " + word + (flaws.empty() ? ", e não disse nada" : ", e disse " + flaws[0].say()));
    };
    says({{"malha.arquivo", "sumiu.glb"}}, "malha.arquivo", "não existe");
    says({{"malha.arquivo", "cunha.glb"}, {"colisao.forma", "bola"}}, "colisao.forma", "nenhuma");
    says({{"colisao.forma", "caixa"}}, "colisao.forma", "medida");
    says({{"colisao.medida", list(1, 0, 1)}}, "colisao.medida", "maiores que zero");
    says({{"colisao.medida", 3.}}, "colisao.medida", "três números");
    says({{"malha.arquivo", "cunha.glb"}, {"colisao.forma", "malha"}, {"colisao.medida", list(1, 1, 1)}}, "colisao.medida", "caixa");
    says({{"malha.arquivo", "cunha.glb"}, {"lugar.escala", list(1, 0, 1)}, {"colisao.forma", "caixa"}}, "colisao.forma", "zero");

    Scene s;
    s.pieces["pai"] = piece({{"lugar.escala", list(1, 3, 1)}});
    s.pieces["torta"] = piece({{"malha.arquivo", "cunha.glb"}, {"lugar.giro", list(0, 0, 35)}, {"colisao.forma", "caixa"}}, "pai");
    World w;
    Flaws flaws;
    check(Solids(w, s, supply, flaws).bodies.empty() && flaws.size() == 1 && flaws[0].what.find("entortaria") != std::string::npos, "caixa torta não existe");
    s.flat = true, flaws.clear();
    check(Solids(w, s, supply, flaws).bodies.empty() && flaws.size() == 1 && flaws[0].what.find("2D") != std::string::npos, "cena 2D não é desta física");
}

static void scales() {
    const Shape small = Shape::mesh(Wedge, WedgeFaces);
    World w;
    w.add(small.scaled({2, 2, 2}).scaled({1, 1, 3}), {});
    const auto hit = w.ray({.004f, 1, 20}, {0, 0, -20});
    check(hit && near(hit->at.z, 6, .01f), "escala sobre escala se multiplica");
    for (const Vec3 bad : {Vec3{0, 1, 1}, {1, NAN, 1}, {1, INFINITY, 1}}) {
        bool no = false;
        try { small.scaled(bad); } catch (const std::invalid_argument&) { no = true; }
        check(no, "recusa escala impossível");
    }
    bool no = false;
    try { Shape::ball(1).scaled({1, 2, 1}); } catch (const std::invalid_argument&) { no = true; }
    check(no, "bola esticada deixaria de ser bola");
}

static void ground() {                                      // um quilômetro de chão com morros, feito como modelo: o tempo que se espera ao abrir o jogo
    constexpr int Side = 501;
    const auto height = [](float x, float y) { return 12 * std::sin(x * .013f) * std::cos(y * .017f) + 2 * std::sin(x * .11f + y * .07f); };
    std::vector<Vec3> points;
    std::vector<uint32_t> faces;
    for (int y = 0; y < Side; y++) for (int x = 0; x < Side; x++) {
        points.push_back({float(x) * 2, float(y) * 2, height(float(x) * 2, float(y) * 2)});
        if (const uint32_t k = uint32_t(y * Side + x); x + 1 < Side && y + 1 < Side) faces.insert(faces.end(), {k, k + 1, k + Side, k + 1, k + Side + 1, k + Side});
    }
    Scene s;
    s.pieces["chao"] = piece({{"malha.arquivo", "chao.glb"}});
    World w;
    Flaws flaws;
    const Solids solids(w, s, [&](const std::string&, std::string&) { return made(points, faces); }, flaws);
    float worst = 0;
    for (int i = 0; i < 2000; i++) {
        const Vec3 p = points[size_t(i) * 7919 % points.size()];
        const auto hit = w.ray({p.x, p.y, 100}, {0, 0, -200});
        if (p.x > 0 && p.y > 0 && p.x < 1000 && p.y < 1000) worst = std::max(worst, hit ? std::fabs(hit->at.z - p.z) : 99);
    }
    check(flaws.empty() && worst < .002f, "o chão de um quilômetro segura onde se vê: " + std::to_string(worst));
    printf("chão de 1 km, %zu triângulos, que viram %zu: %.0f ms para fazer a forma, %.0f ms para pôr no mundo\n", faces.size() / 3, solids.triangles, double(solids.making * 1000), double(solids.placing * 1000));
}

int main() {
    places(), light(), chosen(), refused(), scales(), ground();
    printf("%d conferências, %d com erro\n", done, errors);
    return errors != 0;
}
