// SPDX-License-Identifier: MIT
// Escolher, mover e alinhar, sem janela nem placa de vídeo: a câmera e o raio, a peça em que ele bate, as alças, a grade, os pontos de encaixe, os
// números e o desfazer. O ponteiro aqui é um par de números, como o que a janela entrega.
#include <cstdio>
#include <cstring>
#include <filesystem>

#include "atelie/arrange.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool near(float a, float b, float slack = 1e-3f) { return std::fabs(a - b) <= slack; }
static bool near(Vec3 a, Vec3 b, float slack = 1e-3f) { return length(a - b) <= slack; }
static bool near(Vec2 a, Vec2 b, float slack = .05f) { return std::hypot(a.x - b.x, a.y - b.y) <= slack; }
static bool same(Vec3 a, Vec3 b) { return !memcmp(&a, &b, sizeof a); }
constexpr Rect View{100, 50, 800, 600};                    // a vista não começa no canto da janela

static void sight() {
    Viewpoint s;
    const Vec2 middle{View.x + View.w / 2, View.y + View.h / 2};
    check(near(length(s.eye() - s.target), s.distance) && near(dot(s.front(), s.right()), 0) && near(dot(s.front(), s.up()), 0) && s.up().z > 0, "a câmera olha para o alvo, de pé");
    check(near(*s.project(s.target, View), middle) && near(s.ray(middle.x, middle.y, View).way, s.front()), "o alvo aparece no meio da vista, e o raio do meio vai para ele");
    bool back = true;
    for (const Vec2 p : {Vec2{100, 50}, {899, 649}, {333, 444}, {500, 61}}) {
        const Ray r = s.ray(p.x, p.y, View);
        back &= near(length(r.way), 1) && near(*s.project(r.at(7), View), p) && near(*s.project(r.at(90), View), p, .5f);
    }
    check(back, "o raio de um ponto da vista passa por lugares que aparecem nesse mesmo ponto");
    check(!s.project(s.eye() - s.front() * 2, View), "o que está atrás da câmera não aparece");
    const Vec3 aside = s.target + s.right();
    check(near(s.project(aside, View)->x - middle.x, s.per_metre(s.target, View), .05f) && near(s.project(aside, View)->y, middle.y), "um metro para o lado, na distância do alvo, vale o que per_metre diz");

    Viewpoint turned = s;
    turned.orbit(100, 40);
    check(near(turned.yaw, s.yaw + 30) && near(turned.pitch, s.pitch - 12) && same(turned.target, s.target) && near(length(turned.eye() - turned.target), s.distance), "girar muda os ângulos, e o alvo e a distância ficam");
    turned.orbit(0, 100000), check(turned.pitch == -89, "olhando de cima, a câmera para antes de virar de ponta-cabeça");
    turned.orbit(0, -100000), check(turned.pitch == 89, "e de baixo também");
    Viewpoint close = s;
    close.zoom(1), check(near(close.distance, s.distance * .85f) && same(close.target, s.target), "um passo da roda chega 15% mais perto");
    close.zoom(-1), check(near(close.distance, s.distance), "e o passo contrário volta");
    close.zoom(1000), check(close.distance == .2f, "aproximar tem fim");
    close.zoom(-1000), check(close.distance == 5000, "e afastar também");
    Viewpoint walked = s;
    walked.pan(60, -25, View);
    check(near(*walked.project(s.target, View), Vec2{middle.x + 60, middle.y - 25}, .2f) && near(walked.distance, s.distance), "andar com o ponteiro leva junto o que estava no meio da vista");
    walked = s, walked.walk(2, 0, 0);
    check(near(walked.target.z, s.target.z) && near(length(walked.target - s.target), 2) && dot(walked.target - s.target, s.front()) > 0, "andar para a frente é pelo chão");
    walked.walk(0, 0, 3), check(near(walked.target.z, s.target.z + 3), "e subir é para cima");
    Viewpoint framed = s;
    framed.frame({10, 20, 3}, 2);
    const auto edge = framed.project(Vec3{10, 20, 3} + framed.up() * 2, View);
    check(same(framed.target, {10, 20, 3}) && edge && edge->y > View.y && edge->y < View.y + View.h / 2, "enquadrar põe a bola inteira na vista");
}

// Uma malha em L, deitada: dois braços de 2 por 1, com meio metro de altura. O canto que falta é caixa, mas não é malha.
static Mesh ell() {
    Mesh m;
    m.materials.emplace_back(), m.levels.emplace_back();
    const auto block = [&](Vec3 low, Vec3 high) {
        const uint32_t first = uint32_t(m.points.size());
        for (int i = 0; i < 8; i++) { Point p; p.p = {i & 1 ? high.x : low.x, i & 2 ? high.y : low.y, i & 4 ? high.z : low.z}; m.points.push_back(p); }
        for (const int i : {0, 2, 1, 1, 2, 3, 4, 5, 6, 5, 7, 6, 0, 1, 4, 1, 5, 4, 2, 6, 3, 3, 6, 7, 0, 4, 2, 2, 4, 6, 1, 3, 5, 3, 7, 5}) m.indices.push_back(first + uint32_t(i));
    };
    block({0, 0, 0}, {2, 1, .5f}), block({0, 1, 0}, {1, 2, .5f});
    m.levels[0].parts.push_back({0, 0, uint32_t(m.indices.size())});
    finish(m);
    return m;
}

static void picking() {
    const Ray down{{.5f, .5f, 10}, {0, 0, -1}};
    check(near(*hit_box(down, {}, {0, 0, 0}, {1, 1, 2}), 8) && !hit_box({{1.5f, .5f, 10}, {0, 0, -1}}, {}, {0, 0, 0}, {1, 1, 2}), "o raio acha a caixa, e a distância até ela");
    check(!hit_box({{.5f, .5f, 10}, {0, 0, 1}}, {}, {0, 0, 0}, {1, 1, 2}), "o que está para trás do raio não conta");
    const Affine placed{{0, 2, 0}, {-1, 0, 0}, {0, 0, 3}, {10, 0, 0}};  // virada 90 graus, dobrada em y e triplicada em z
    check(near(*hit_box({{9.5f, 1, 10}, {0, 0, -1}}, placed, {0, 0, 0}, {1, 1, 2}), 4) && !hit_box({{10.5f, 1, 10}, {0, 0, -1}}, placed, {0, 0, 0}, {1, 1, 2}), "a caixa vale no lugar, no giro e no tamanho da peça");
    check(!hit_box(down, {{0, 0, 0}, {0, 1, 0}, {0, 0, 1}, {}}, {0, 0, 0}, {1, 1, 2}), "peça achatada não se acerta, e não quebra");

    const Mesh mesh = ell();
    const auto from_above = [](float x, float y) { return Ray{{x, y, 10}, {0, 0, -1}}; };
    check(near(*hit_mesh(from_above(1.5f, .5f), {}, mesh), 9.5f) && near(*hit_mesh(from_above(.5f, 1.5f), {}, mesh), 9.5f), "o raio acha a malha");
    check(!hit_mesh(from_above(1.5f, 1.5f), {}, mesh), "e passa pelo canto em que a caixa tem ar");
    check(near(*hit_mesh({{1.5f, .5f, -10}, {0, 0, 1}}, {}, mesh), 10), "por baixo também: os dois lados da face valem");

    std::vector<Target> targets{{"longe", {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0, 0, -5}}, {0, 0, 0}, {2, 2, 1}, nullptr}, {"ele", {}, {0, 0, 0}, {2, 2, .5f}, &mesh}, {"fora", {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {50, 0, 0}}, {0, 0, 0}, {1, 1, 1}, nullptr}};
    const auto over = pick(from_above(1.5f, .5f), targets), through = pick(from_above(1.5f, 1.5f), targets);
    check(over && targets[size_t(over->target)].id == "ele" && near(over->far, 9.5f), "de duas peças no caminho, vale a mais perto da câmera");
    check(through && targets[size_t(through->target)].id == "longe" && near(through->far, 14), "pelo vão da malha se escolhe a peça de trás");
    check(!pick(from_above(30, 30), targets) && !pick(down, {}), "no vazio não se escolhe nada");
}

// ---- a cena de prova: duas paredes de 4 m, com um ponto de encaixe em cada ponta ----
static Scene walls(Vec3 second, float turn) {
    Scene s;
    Piece wall;
    wall.name = "Parede";
    wall.fields = {{"colisao.medida", Vec3{4, .2f, 3}}, {"encaixe.leste", Value::Numbers{2, 0, 0, 1, 0, 0}}, {"encaixe.oeste", Value::Numbers{-2, 0, 0, -1, 0, 0}}, {"lugar.em", Vec3{0, 0, 1.5f}}};
    s.pieces["a"] = wall;
    wall.fields.insert_or_assign("lugar.em", second), wall.fields.insert_or_assign("lugar.giro", Vec3{0, 0, turn});
    s.pieces["b"] = wall;
    return s;
}
static Vec2 shows(const Arrange& a, Vec3 p) { return *a.sight.project(p, View); }
static Vec3 at(const Scene& s, const std::string& id) { return s.place(id).at; }
// Aperta num ponto da cena e leva até outro, em passos, sem soltar.
static void carry(Arrange& a, Vec3 from, Vec3 to, bool loose = false, int steps = 6) {
    const Vec2 start = shows(a, from), end = shows(a, to);
    for (int i = 0; i <= steps; i++) a.drag(true, start, {start.x + (end.x - start.x) * float(i) / float(steps), start.y + (end.y - start.y) * float(i) / float(steps)}, View, false, loose);
}
static bool let_go(Arrange& a) { return a.drag(false, {}, {}, View); }

static void choosing() {
    Arrange a(walls({9, 0, 1.5f}, 0));
    a.sight.zoom(-3);                                       // de mais longe, para as duas caberem na vista
    check(a.targets().size() == 2 && a.chosen.empty() && !a.handles(View), "a cena abre com as duas paredes à vista e nada escolhido");
    check(a.tap(shows(a, {0, 0, 1.5f}).x, shows(a, {0, 0, 1.5f}).y, View) && a.chosen == "a", "um clique em cima da peça a escolhe");
    check(!a.tap(shows(a, {1, 0, 2}).x, shows(a, {1, 0, 2}).y, View) && a.chosen == "a", "outro clique nela não muda nada");
    check(a.tap(shows(a, {9, 0, 1}).x, shows(a, {9, 0, 1}).y, View) && a.chosen == "b", "um clique em outra troca a escolha");
    check(!a.tap(20, 20, View) && a.chosen == "b", "clique fora da vista não é com ela");
    const Vec2 empty = shows(a, {0, 30, 0});
    check(a.tap(empty.x, empty.y, View) && a.chosen.empty(), "um clique no vazio larga a escolha");
    check(a.scene() == walls({9, 0, 1.5f}, 0) && a.changes == 0 && !a.undo(), "escolher não muda a cena");

    // A alça é da peça escolhida, e tem o mesmo tamanho na vista de perto e de longe.
    a.chosen = "a";
    const Handles h = *a.handles(View);
    check(same(h.origin, {0, 0, 1.5f}) && same(h.move[0], {1, 0, 0}) && same(h.move[1], {0, 1, 0}) && same(h.move[2], {0, 0, 1}) && same(h.turn[2], {0, 0, 1}), "as setas seguem os eixos da cena, a partir do lugar da peça");
    Arrange far_away(walls({9, 0, 1.5f}, 0));
    far_away.chosen = "a", far_away.sight = a.sight, far_away.sight.zoom(-6);
    check(near(h.reach * a.sight.per_metre(h.origin, View), 110, .01f) && near(far_away.handles(View)->reach * far_away.sight.per_metre(h.origin, View), 110, .01f) && far_away.handles(View)->reach > h.reach * 2, "de longe a seta cresce em metros, para ficar igual na vista");
    const auto under = [&](Vec3 p) { const Vec2 s = shows(a, p); return h.at(a.sight, View, s.x, s.y); };
    check(under(h.origin + h.move[0] * (h.reach * .6f)) == Grip::MoveX && under(h.origin + h.move[1] * (h.reach * .6f)) == Grip::MoveY && under(h.tip(2)) == Grip::MoveZ, "o ponteiro em cima de cada seta pega a dela");
    check(under(h.arc(2, a.sight.eye())[6]) == Grip::TurnZ && under(h.arc(0, a.sight.eye())[6]) == Grip::TurnX && under(h.arc(1, a.sight.eye())[6]) == Grip::TurnY, "e em cima de cada arco, o giro dele");
    const Vec2 tip = shows(a, h.tip(2));
    check(!pick(a.sight.ray(tip.x, tip.y, View), a.targets()) && !a.tap(tip.x, tip.y, View) && a.chosen == "a", "um clique na ponta da seta, com o vazio atrás, não larga a escolha");
    check(under(h.origin) == Grip::None && under(h.origin + Vec3{-1, -1, 2} * h.reach) == Grip::None, "no meio, onde as três se encontram, e longe delas, não pega nenhuma");
    for (int k = 0; k < 3; k++) for (const Vec3 p : h.arc(k, a.sight.eye())) check(near(dot(p - h.origin, h.turn[k]), 0) && near(length(p - h.origin), h.reach * .72f) && dot(p - h.origin, a.sight.eye() - h.origin) > -1e-3f, "o arco fica em esquadro com o eixo do giro, do lado de quem olha");

    const auto through = [&](Vec3 p) { const Vec2 s = shows(a, p); return a.sight.ray(s.x, s.y, View); };
    check(near(slide(through(h.origin + Vec3{.5f, 0, 0}), through(h.origin + Vec3{2.5f, 0, 0}), h.origin, h.move[0]), 2) && near(slide(through(h.origin), through(h.origin - Vec3{0, 0, 1.25f}), h.origin, h.move[2]), -1.25f), "a seta leva a peça tanto quanto o ponteiro andou ao longo dela");
    const auto round = [&](float degrees) { const float r = degrees * 3.14159265f / 180; return h.origin + Vec3{std::cos(r), std::sin(r), 0} * 1.5f; };
    check(near(swing(through(round(10)), through(round(50)), h.origin, h.turn[2]), 40, .01f) && near(swing(through(round(50)), through(round(-20)), h.origin, h.turn[2]), -70, .01f), "o arco vira a peça tantos graus quanto o ponteiro deu em volta");
    const Vec3 sideways = normalize(Vec3{-1, 0, .02f});     // quase deitado no plano do giro: o ponto em que fura o plano não diz nada
    check(swing({{5, 0, 1.6f}, sideways}, {{5, 1, 1.6f}, sideways}, h.origin, h.turn[2]) == 0 && swing({{5, 0, 1.5f}, {-1, 0, 0}}, {{5, 1, 1.5f}, {-1, 0, 0}}, h.origin, h.turn[2]) == 0, "com a vista de lado para o plano do giro, o arco não inventa um ângulo");

    // Dentro de um pai virado e esticado, as setas são as dele, e cada número do giro tem o seu eixo.
    Scene nested = walls({9, 0, 1.5f}, 0);
    nested.pieces["grupo"].fields = {{"lugar.giro", Vec3{0, 0, 90}}, {"lugar.escala", 2.}, {"lugar.em", Vec3{1, 1, 0}}};
    nested.pieces["a"].parent = "grupo", nested.pieces["a"].fields.insert_or_assign("lugar.giro", Vec3{0, 90, 90});
    Arrange inner(nested);
    inner.chosen = "a";
    const Handles in = *inner.handles(View);
    check(same(in.origin, {1, 1, 3}) && same(in.move[0], {0, 1, 0}) && same(in.move[1], {-1, 0, 0}) && in.stretch[0] == 2, "com pai virado e esticado, a seta de x anda no x dele, e vale o dobro");
    check(same(in.turn[2], {0, 0, 1}) && same(in.turn[1], {0, -1, 0}) && same(in.turn[0], {0, 0, -1}), "o giro de z é em torno do z do pai; o de y já vem virado por z; o de x, pelos dois");
}

static const Value& field(const Arrange& a, const std::string& id, const char* name) { static const Value none(false); const Value* v = a.scene().pieces.at(id).find(name); return v ? *v : none; }

static void moving() {
    const Scene start = walls({9, 0, 1.5f}, 0);
    Arrange a(start);
    a.chosen = "a";
    const Handles h = *a.handles(View);
    const Vec3 grab = h.origin + h.move[0] * (h.reach * .6f);

    carry(a, grab, grab + Vec3{1.3f, 0, 0});
    check(a.holding() == Grip::MoveX && a.scene() == start && same(at(a.shown(), "a"), {1.5f, 0, 1.5f}) && same(a.targets()[0].place.at, {1.5f, 0, 1.5f}), "enquanto se arrasta, a peça anda na vista, de meio em meio metro, e a cena ainda é a de antes");
    check(let_go(a) && field(a, "a", "lugar.em") == Value(Vec3{1.5f, 0, 1.5f}) && a.changes == 1 && a.holding() == Grip::None, "ao soltar, o lugar novo entra na cena, na grade");
    check(a.undo() && a.scene() == start && same(a.targets()[0].place.at, {0, 0, 1.5f}) && a.changes == 2, "um desfazer devolve a cena de antes, e a vista acompanha");
    check(a.redo() && field(a, "a", "lugar.em") == Value(Vec3{1.5f, 0, 1.5f}) && !a.redo(), "e refazer a traz de volta");
    check(a.undo() && !a.undo(), "o arrasto inteiro é um passo só");

    carry(a, grab, grab + Vec3{1.3f, 0, 0}, true);
    check(let_go(a) && near(at(a.scene(), "a"), {1.3f, 0, 1.5f}, .02f) && at(a.scene(), "a").x != 1.5f, "solta da grade, a peça fica onde o ponteiro a deixou");
    a.undo();

    const Vec2 click = shows(a, grab);
    const int changes = a.changes;
    a.drag(true, click, click, View), a.drag(true, click, {click.x + 2, click.y + 1}, View);
    check(a.carrying() && !let_go(a) && a.scene() == start && a.changes == changes && !a.undo(), "um clique na alça, sem arrastar, não mexe na peça nem vira passo");

    carry(a, grab, grab + Vec3{2.2f, 0, 0});
    a.cancel();
    check(a.shown().pieces.at("a") == start.pieces.at("a") && same(a.targets()[0].place.at, {0, 0, 1.5f}) && !a.carrying(), "Esc no meio do arrasto põe a peça de volta");
    carry(a, grab, grab + Vec3{3, 0, 0});
    check(!let_go(a) && a.scene() == start, "e o resto desse arrasto não vale mais");

    const Vec3 up = h.tip(2);
    carry(a, up, up + Vec3{0, 0, -.8f});
    check(let_go(a) && field(a, "a", "lugar.em") == Value(Vec3{0, 0, .5f}), "a seta de z sobe e desce a peça");
    a.undo();

    // Girar pelo arco: em passos de 15 graus, ou solto.
    const Vec3 on_arc = h.arc(2, a.sight.eye())[6] - h.origin;
    const auto turned = [&](float degrees) { const float r = degrees * 3.14159265f / 180; return h.origin + Vec3{on_arc.x * std::cos(r) - on_arc.y * std::sin(r), on_arc.x * std::sin(r) + on_arc.y * std::cos(r), 0}; };
    carry(a, turned(0), turned(40));
    check(a.holding() == Grip::TurnZ && let_go(a) && field(a, "a", "lugar.giro") == Value(Vec3{0, 0, 45}) && field(a, "a", "lugar.em") == *start.pieces.at("a").find("lugar.em"), "o arco de z gira a peça, de 15 em 15 graus, sem tirá-la do lugar");
    check(a.undo() && a.scene() == start, "e o giro também se desfaz");
    carry(a, turned(0), turned(-40), true);
    const auto loose = a.numbers("giro");
    check(let_go(a) && near(float(loose[2]), -40, .2f) && loose[2] != -45 && loose[0] == 0 && loose[1] == 0, "solto da grade, o giro é o que o ponteiro deu");
    a.undo();

    // Solta onde o comando não aceita, a peça volta, e o motivo não se perde.
    Scene wound = start;
    wound.pieces["a"].fields.insert_or_assign("lugar.giro", Vec3{0, 0, 36000});  // cem voltas: o limite do giro
    Arrange c(wound);
    c.chosen = "a";
    carry(c, turned(0), turned(40));
    check(c.refused.empty() && !let_go(c) && c.refused.find("girar: giro: 36045 passa do limite") != std::string::npos, "solta além do limite, o arrasto não entra, e diz por quê: " + c.refused);
    check(c.scene() == wound && c.shown().pieces.at("a") == wound.pieces.at("a") && c.changes == 0 && !c.undo(), "e a peça volta para onde estava, sem virar passo");
    carry(c, turned(0), turned(-40));
    check(c.refused.empty() && let_go(c) && c.refused.empty() && field(c, "a", "lugar.giro") == Value(Vec3{0, 0, 35955}), "o arrasto seguinte começa sem o motivo do anterior");

    // O projeto diz o passo.
    Scene fine = start;
    fine.self.fields.insert_or_assign("grade.passo", .25), fine.self.fields.insert_or_assign("grade.giro", 90);
    Arrange b(fine);
    b.chosen = "a";
    carry(b, grab, grab + Vec3{1.3f, 0, 0}), let_go(b);
    carry(b, turned(0) + Vec3{1.25f, 0, 0}, turned(50) + Vec3{1.25f, 0, 0}), let_go(b);
    check(b.grid.step == .25 && field(b, "a", "lugar.em") == Value(Vec3{1.25f, 0, 1.5f}) && field(b, "a", "lugar.giro") == Value(Vec3{0, 0, 90}), "com grade.passo e grade.giro na cena, o arrasto segue o passo do projeto");
}

// Os quatro cantos da face de uma ponta da parede, na cena, em ordem.
static std::array<Vec3, 4> face(const Scene& s, const std::string& id, bool east) {
    std::array<Vec3, 4> corners;
    int n = 0;
    for (const float y : {-.1f, .1f}) for (const float z : {-1.5f, 1.5f}) corners[size_t(n++)] = s.place(id).apply({east ? 2.f : -2.f, y, z});
    std::sort(corners.begin(), corners.end(), [](Vec3 p, Vec3 q) { return std::tie(p.x, p.y, p.z) < std::tie(q.x, q.y, q.z); });
    return corners;
}
static bool flush(const Scene& s, bool a_east, bool b_east) { const auto one = face(s, "a", a_east), other = face(s, "b", b_east); return !memcmp(one.data(), other.data(), sizeof one); }

static void snapping() {
    // A outra parede está fora da grade, um pouco para o lado e mais alta. Arrastada pela seta de x, a primeira gruda nela nos três eixos.
    const Scene start = walls({6.25f, .25f, 1.625f}, 0);
    Arrange a(start);
    a.chosen = "a";
    const Handles h = *a.handles(View);
    const Vec3 grab = h.origin + h.move[0] * (h.reach * .6f);
    carry(a, grab, grab + Vec3{1.1f, 0, 0});
    check(!a.joined() && same(at(a.shown(), "a"), {1, 0, 1.5f}), "longe do ponto de encaixe, a peça só segue a grade");
    carry(a, grab, grab + Vec3{2.1f, 0, 0});
    check(a.joined() && a.joined()->mine.name == "leste" && a.joined()->other.piece == "b" && a.joined()->other.name == "oeste" && a.joined()->exact && same(at(a.shown(), "a"), {2.25f, .25f, 1.625f}), "perto do ponto da outra, ela gruda: o ponto dela em cima do outro");
    check(a.scene() == start && let_go(a) && !a.joined() && field(a, "a", "lugar.em") == Value(Vec3{2.25f, .25f, 1.625f}) && !a.scene().pieces.at("a").find("lugar.giro"), "solta ali, fica grudada, e quem não precisou virar não ganha giro");
    check(flush(a.scene(), true, false), "e as duas faces ficam no mesmo plano, canto por canto, bit a bit");
    check(a.undo() && a.scene() == start, "um desfazer a solta");

    carry(a, grab, grab + Vec3{2.1f, 0, 0}, true);
    check(!a.joined() && let_go(a) && near(at(a.scene(), "a"), {2.1f, 0, 1.5f}, .02f), "com a grade solta, o ponto de encaixe também não puxa");
    a.undo();
    carry(a, grab, grab + Vec3{2.1f, 0, 0}), carry(a, grab, grab + Vec3{3.4f, 0, 0});
    check(!a.joined() && same(at(a.shown(), "a"), {3.5f, 0, 1.5f}), "arrastando para longe, ela desgruda e volta à grade");
    a.cancel(), let_go(a);

    // A outra está virada: a peça vira junto ao grudar, e lugar e giro entram num passo só.
    const Scene crossed = walls({4.25f, 2.25f, 1.5f}, 90);  // a ponta oeste dela fica em (4,25; 0,25)
    Arrange b(crossed);
    b.chosen = "a";
    carry(b, grab, grab + Vec3{2.1f, 0, 0});
    check(b.joined() && b.joined()->turn && let_go(b) && field(b, "a", "lugar.giro") == Value(Vec3{0, 0, 90}) && field(b, "a", "lugar.em") == Value(Vec3{4.25f, -1.75f, 1.5f}) && flush(b.scene(), true, false), "com a outra virada, a peça vira para as direções ficarem opostas, e fecha sem fresta");
    check(b.undo() && b.scene() == crossed && !b.undo(), "e um desfazer só devolve lugar e giro");
    Arrange far(crossed);
    far.chosen = "a", far.reach = .1f;
    carry(far, grab, grab + Vec3{2.1f, 0, 0});
    check(!far.joined(), "o alcance do encaixe é um ajuste");
}

static void by_number() {
    const Scene start = walls({9, 0, 1.5f}, 0);
    Arrange a(start);
    check(a.set("em", 0, "2") == "escolha uma peça primeiro", "sem peça escolhida, o número não tem para onde ir");
    a.chosen = "b";
    check(a.set("em", 0, "2,5").empty() && a.set("em", 2, " -0.75 ").empty() && field(a, "b", "lugar.em") == Value(Vec3{2.5f, 0, -.75f}), "o lugar por número, com vírgula ou com ponto");
    check(a.set("giro", 2, "90").empty() && a.set("giro", 0, "+33.3").empty() && field(a, "b", "lugar.giro") == Value(Value::Numbers{33.3, 0, 90}) && a.numbers("giro")[2] == 90 && a.numbers("em")[0] == 2.5, "e o giro, fora dos passos de 15 graus se quiser");
    check(a.changes == 4 && a.undo() && a.undo() && a.undo() && a.undo() && a.scene() == start, "cada número é um comando, e se desfaz");
    const int changes = a.changes;
    check(a.set("em", 1, "").empty() && a.set("giro", 0, " \t").empty() && a.scene() == start && a.changes == changes && !a.undo(), "texto vazio mantém o valor, sem aviso e sem virar passo");
    check(a.redo() && a.undo() && a.scene() == start, "e não apaga o que se podia refazer");
    const std::pair<const char*, const char*> bad[] = {{"+", "não é um número"}, {"dois", "não é um número"}, {"1.2.3", "não é um número"}, {"1e999", "não é um número"}, {"3 m", "não é um número"}, {"2000000", "passa do limite"}};
    for (const auto& [text, said] : bad) check(a.set("em", 1, text).find(said) != std::string::npos && a.scene() == start, std::string("número que não serve é recusado com o motivo: ") + text);
    check(!a.set("escala", 0, "2").empty() && !a.set("em", 3, "2").empty() && a.scene() == start, "só há em e giro, em três eixos");
    check(a.run({"mover peca=\"a\" em=[0, 4, 1.5]"}).ok && same(a.targets()[0].place.at, {0, 4, 1.5f}) && !a.run({"voar"}).ok, "qualquer comando do núcleo passa, e a vista acompanha");
    a.run({"apagar peca=\"b\""});
    check(a.chosen.empty() && a.targets().size() == 1, "se a peça escolhida some, a escolha some junto");
}

static void shapes(const std::filesystem::path& folder) {
    // A peça pronta: clica-se no que está dentro, escolhe-se a peça inteira. Quem guarda outras não ganha caixa; quem não tem forma ganha uma de marca.
    std::filesystem::create_directories(folder / "pecas");
    Scene module;
    module.pieces["corpo"].fields = {{"colisao.medida", Vec3{4, .2f, 3}}, {"lugar.em", Vec3{0, 0, 1.5f}}, {"encaixe.leste", Value::Numbers{2, 0, 0, 1, 0, 0}}, {"encaixe.oeste", Value::Numbers{-2, 0, 0, -1, 0, 0}}};
    Flaws why;
    check(module.save((folder / "pecas" / "parede.cena.toml").string(), why), "a parede pronta foi gravada");
    Scene street;
    street.pieces["um"].fields = {{"cena.arquivo", "pecas/parede.cena.toml"}};
    street.pieces["dois"].fields = {{"cena.arquivo", "pecas/parede.cena.toml"}, {"lugar.em", Vec3{6.25f, .5f, 0}}};
    street.pieces["marca"].fields = {{"lugar.em", Vec3{0, 5, 0}}};
    street.pieces["grupo"], street.pieces["dentro"].parent = "grupo", street.pieces["dentro"].fields = {{"lugar.em", Vec3{0, -5, 0}}};
    street.pieces["modelo"].fields = {{"malha.arquivo", "ele.glb"}, {"lugar.em", Vec3{-8, 0, 0}}};
    street.pieces["perdido"].fields = {{"malha.arquivo", "nao-ha.glb"}, {"lugar.em", Vec3{-8, 6, 0}}};
    int reads = 0;
    Arrange a(street, folder.string(), "rua.cena.toml", [&](const std::string& file, std::string& said) -> std::optional<Mesh> { reads++; if (file == "ele.glb") return ell(); said = "não há este arquivo"; return std::nullopt; });
    std::string list;
    for (const Target& t : a.targets()) list += t.id + (t.mesh ? "* " : " ");
    check(list == "dentro dois/corpo marca modelo* perdido um/corpo ", "cada peça aparece pela malha, pela caixa da medida ou pela caixa de marca: " + list);
    check(a.flaws.size() == 1 && a.flaws[0].piece == "perdido" && a.flaws[0].what.find("não há este arquivo") != std::string::npos && reads == 2, "o modelo que não abre é dito uma vez, e a peça fica com a caixa de marca");
    a.sight.frame({3, 0, 1.5f}, 6);
    const Vec2 body = shows(a, {6.25f, .5f, 2});
    check(a.tap(body.x, body.y, View) && a.chosen == "dois", "clicar no que está dentro da peça pronta escolhe a peça inteira");
    a.chosen = "dois/corpo";                                // o de dentro não é desta cena: não há o que mover nele
    check(!a.handles(View) && a.set("em", 0, "1") == "escolha uma peça primeiro" && !a.drag(true, body, {body.x + 30, body.y}, View) && !let_go(a) && a.changes == 0, "o que está dentro de uma peça pronta não se move por aqui, e nada quebra");
    a.chosen = "dois";
    const Handles h = *a.handles(View);
    carry(a, h.origin + h.move[0] * (h.reach * .6f), h.origin + h.move[0] * (h.reach * .6f) + Vec3{-2.1f, 0, 0});
    check(a.joined() && a.joined()->mine.piece == "dois/corpo" && let_go(a) && *a.scene().pieces.at("dois").find("lugar.em") == Value(Vec3{4, 0, 0}) && a.scene().pieces.size() == street.pieces.size(), "e ela gruda pelos pontos que a original declara, sem escrever nada dentro da cópia");
    a.sight.frame({-7, 1, 0}, 3);
    a.sight.pitch = -89, a.sight.yaw = 0;
    const Vec2 arm_above = shows(a, {-6.5f, .5f, .5f}), gap_above = shows(a, {-6.5f, 1.5f, .5f});
    check(a.tap(arm_above.x, arm_above.y, View) && a.chosen == "modelo" && a.tap(gap_above.x, gap_above.y, View) && a.chosen.empty(), "a peça com malha se escolhe pelo triângulo: no vão do L, o clique passa");
    a.run({"mover peca=\"modelo\" em=[-8, 1, 0]"});
    check(reads == 2, "mexer na cena não lê os modelos de novo");

    // Gravar, e o que a vista 3D não faz.
    const std::string path = (folder / "rua.cena.toml").string();
    check(a.save(path, why) && Scene::load(path, why) && *Scene::load(path, why) == a.scene(), "a cena montada se grava e se lê igual");
    Scene flat;
    flat.flat = true, flat.pieces["azulejo"].fields = {{"lugar.em", Vec2{10, 10}}};
    Arrange two(flat);
    two.chosen = "azulejo";
    check(!two.tap(500, 300, View) && !two.handles(View) && !two.drag(true, {500, 300}, {600, 300}, View) && !two.drag(false, {}, {}, View) && two.grid.step == 0, "cena 2D ainda não se monta por aqui, e nada quebra");
}

static void looking() {
    const Scene start = walls({9, 0, 1.5f}, 0);
    Arrange a(start);
    a.chosen = "a";
    const Viewpoint before = a.sight;
    const Vec2 empty{160, 110};                             // um canto da vista, longe da peça e das alças
    a.drag(true, empty, empty, View), a.drag(true, empty, {empty.x + 50, empty.y + 20}, View);
    check(near(a.sight.yaw, before.yaw + 15) && near(a.sight.pitch, before.pitch - 6) && !a.carrying() && !let_go(a) && a.scene() == start, "arrastar fora das alças gira a câmera, e não mexe na cena");
    Viewpoint turned = a.sight;
    a.drag(true, empty, empty, View, true), a.drag(true, empty, {empty.x + 40, empty.y}, View, true);
    check(near(a.sight.yaw, turned.yaw) && !same(a.sight.target, turned.target), "com a tecla de andar, o mesmo arrasto leva a câmera de lado");
    a.cancel();
    check(same(a.sight.target, turned.target) && !let_go(a), "Esc devolve a câmera");
    // Enquadrar: a cena toda, ou uma peça, cabe na vista de onde quer que esteja.
    Arrange far(walls({900, -400, 31.5f}, 45));
    const auto fits = [&](const char* id) {
        bool all = true;
        for (const Target& t : far.targets()) if (!id || t.id == id) for (int i = 0; i < 8; i++) {
            const auto p = far.sight.project(t.place.apply({i & 1 ? t.high.x : t.low.x, i & 2 ? t.high.y : t.low.y, i & 4 ? t.high.z : t.low.z}), View);
            all &= p && View.has(p->x, p->y);
        }
        return all;
    };
    check(!fits("b") && far.look_at("b") && fits("b") && !fits("a") && far.sight.distance < 12, "olhar para uma peça a põe inteira na vista, de perto");
    check(far.look_at() && fits(nullptr) && !far.look_at("não há") && !Arrange().look_at(), "olhar para a cena toda põe todas, por mais longe que estejam");
    turned = a.sight;
    a.drag(true, {20, 20}, {20, 20}, View), a.drag(true, {20, 20}, {400, 300}, View);
    check(near(a.sight.yaw, turned.yaw) && !let_go(a), "arrasto que começa fora da vista não é com ela");
    a.drag(true, empty, {empty.x + 1, empty.y + 1}, View);
    check(near(a.sight.yaw, turned.yaw) && !let_go(a), "e um clique parado não gira a câmera");
}

// As fichas do jogo no mesmo editor da cena: uma fila só de desfazer, e a vista só se refaz no passo que é dela.
static void with_cards() {
    Flaws flaws;
    auto cards = Cards::read({{"item.tipo.toml", "[tipo]\nformato = 1\nnome = \"Itens\"\n[campos.preco]\ntipo = \"inteiro\"\nde = 0\nate = 99\npadrao = 1\n"}, {"item.fichas.toml", "[fichas]\nformato = 1\n[anel]\n"}}, flaws);
    check(cards.has_value(), "as fichas do teste são lidas");
    if (!cards) return;
    Arrange a(walls({6, 0, 1.5f}, 0), {}, {}, {}, *cards);
    const Scene start = a.scene();
    const auto price = [&] { return *a.commands().cards().value("item", "anel", "preco"); };
    check(a.run({"mover peca=\"b\" em=[7, 0, 1.5]"}).ok && a.commands().run("mudar_ficha tipo=\"item\" nome=\"anel\" campo=\"preco\" valor=5").ok && a.undoable() == 2 && a.changes == 1, "a cena e as fichas mudam pelo mesmo editor, e contam na mesma fila");
    std::string what;
    check(a.undo(&what) && what.starts_with("mudar_ficha") && price() == Value(1) && a.changes == 1 && !(a.scene() == start), "o primeiro desfazer é o da ficha, que foi a última, e a cena fica");
    check(a.undo(&what) && what.starts_with("mover") && a.scene() == start && a.changes == 2 && near(a.shown().place("b").at, {6, 0, 1.5f}), "o segundo é o da cena, e a vista acompanha");
    check(!a.undo(&what) && what.empty() && a.redo() && a.redo(&what) && what.starts_with("mudar_ficha") && price() == Value(5) && !a.redo(), "refazer põe os dois de volta, na ordem em que vieram");
}

int main(int argc, char** argv) {
    const std::filesystem::path folder = std::filesystem::path(argc > 1 ? argv[1] : ".") / "montar";
    std::filesystem::remove_all(folder);
    sight(), picking(), choosing(), moving(), snapping(), by_number(), shapes(folder), looking(), with_cards();
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
