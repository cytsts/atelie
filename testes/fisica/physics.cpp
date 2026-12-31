// SPDX-License-Identifier: MIT
// A física, só pela nossa interface: o que cai, o que segura, o que se acha com raio, e o mesmo resultado sempre.
#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>

#include "atelie/physics.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool near(float a, float b, float by = .01f) { return std::fabs(a - b) <= by; }
static bool near(Vec3 a, Vec3 b, float by = .01f) { return near(a.x, b.x, by) && near(a.y, b.y, by) && near(a.z, b.z, by); }
static void run(World& w, float seconds) { for (int i = int(seconds / World::Tick + .5f); i > 0; i--) check(w.step(), "o passo dá conta de tudo"); }
template <class Error> static void refuses(const std::function<void()>& f, const std::string& what) {
    try { f(); } catch (const Error&) { done++; return; } catch (...) {}
    check(false, "recusa " + what);
}
static Rigid at(float x, float y, float z) { return {{}, {x, y, z}}; }
static Quat around(Vec3 axis, float degrees) { const float h = degrees * float(M_PI) / 360, s = std::sin(h); return {axis.x * s, axis.y * s, axis.z * s, std::cos(h)}; }
static const Vec3 Down{0, 0, -100};

static void falls() {
    World w;
    const Body floor = w.add(Shape::box({20, 20, 1}), {at(0, 0, -.5f)});
    const Body ball = w.add(Shape::ball(.5f), {.at = at(0, 0, 10), .motion = Motion::Free});
    run(w, 1);
    check(near(w.place(ball).t, {0, 0, 10 - 9.81f / 2}, .1f) && near(w.speed(ball).z, -9.81f), "em um segundo cai 4,9 m");
    run(w, 5);
    check(near(w.place(ball).t, {0, 0, .5f}, .02f) && w.resting(ball), "a bola para em cima do chão, e descansa");
    w.place(ball, at(3, 0, 2));
    check(near(w.place(ball).t, {3, 0, 2}, 0) && !w.resting(ball), "posta noutro lugar, acorda");
    run(w, 4);
    check(near(w.place(ball).t.z, .5f, .025f) && w.resting(ball), "e cai de novo");
    w.remove(floor), run(w, 1);
    check(w.place(ball).t.z < -3, "sem o chão, quem dormia nele cai");

    const Body tower = w.add(Shape::box({4, 4, 1}), {at(50, 0, -.5f)});
    std::vector<Body> pile;
    for (int i = 0; i < 10; i++) pile.push_back(w.add(Shape::box({1, 1, 1}), {.at = at(50, 0, .5f + float(i)), .motion = Motion::Free}));
    run(w, 5);
    check(near(w.place(pile[9]).t, {50, 0, 9.5f}, .05f), "dez caixas empilhadas ficam em pé");
    w.place(tower, at(50, 0, -5.5f)), run(w, .5f);
    check(w.place(pile[0]).t.z < .2f, "o chão que sai de baixo também acorda quem dormia");

    World space({0, 0, 0});
    const Body still = space.add(Shape::ball(1), {.at = at(0, 0, 0), .motion = Motion::Free});
    const Body thrown = space.add(Shape::ball(1), {.at = at(5, 0, 0), .motion = Motion::Free, .speed = {0, 2, 0}});
    run(space, 1);
    check(near(space.place(still).t, {}, 0) && near(space.place(thrown).t, {5, 2, 0}, .1f), "sem peso ninguém cai, e quem entra andando segue");
}

static void weighs() {
    World w({0, 0, 0});
    const Body water = w.add(Shape::box({1, 1, 1}), {.at = at(0, 0, 0), .motion = Motion::Free}), light = w.add(Shape::box({1, 1, 1}), {.at = at(5, 0, 0), .motion = Motion::Free, .mass = 10});
    w.push(water, {1000, 0, 0}), w.push(light, {0, 10, 0});
    check(near(w.speed(water), {1, 0, 0}) && near(w.speed(light), {0, 1, 0}), "sem massa, o metro cúbico pesa uma tonelada; com ela, o que se disse");
    World slope;
    const Quat tilt = around({0, 1, 0}, 20);
    slope.add(Shape::box({40, 10, 1}), {.at = {tilt, {}}, .friction = 1});
    const auto on = [&](float y, float friction) { return slope.add(Shape::box({1, 1, 1}), {.at = {tilt, tilt.rotate({0, y, 1.01f})}, .motion = Motion::Free, .friction = friction}); };
    const Body rough = on(-3, 1), smooth = on(3, 0);
    const Vec3 was = slope.place(rough).t;
    run(slope, 2);
    check(near(slope.place(rough).t, was, .05f) && slope.place(smooth).t.x > was.x + 3, "na rampa, a áspera fica e a lisa desce");
    World jump;
    jump.add(Shape::box({40, 10, 1}), {.at = at(0, 0, -.5f), .bounce = 1});
    const Body rubber = jump.add(Shape::ball(.5f), {.at = at(-3, 0, 3), .motion = Motion::Free, .bounce = 1}), lead = jump.add(Shape::ball(.5f), {.at = at(3, 0, 3), .motion = Motion::Free});
    jump.add(Shape::box({4, 4, .1f}), {.at = at(3, 0, .05f)});
    float highest = 0, dead = 0;
    for (int i = 0; i < 90; i++) if (jump.step(); i > 45) highest = std::max(highest, jump.place(rubber).t.z), dead = std::max(dead, jump.place(lead).t.z);
    check(highest > 2 && dead < .7f, "a borracha pula, e o chumbo não");
}

static void shapes() {
    World w;
    const Vec3 far{100, 0, 0};
    const Body pole = w.add(Shape::capsule(.3f, 1.8f), {at(0, 0, .9f)}), crate = w.add(Shape::box({1, 2, 3}), {at(10, 0, 0)}), ball = w.add(Shape::ball(2), {at(20, 0, 0)});
    const auto top = w.ray({0, 0, 50}, Down), side = w.ray({-5, 0, .9f}, far);
    check(top && top->body == pole && near(top->at, {0, 0, 1.8f}) && near(top->normal, {0, 0, 1}) && near(top->far, 48.2f), "a cápsula fica em pé, com a altura pedida");
    check(side && side->body == pole && near(side->at, {-.3f, 0, .9f}) && near(side->normal, {-1, 0, 0}), "e com o raio pedido");
    const auto high = w.ray({10.4f, .9f, 50}, Down), low = w.ray({10.4f, .9f, -50}, {0, 0, 100}), past = w.ray({10.6f, 0, 50}, Down);
    check(high && high->body == crate && near(high->at.z, 1.5f) && low && near(low->at.z, -1.5f) && near(low->normal, {0, 0, -1}) && !past, "a caixa tem a largura, a fundura e a altura pedidas");
    check(near(w.ray({20, 0, 50}, Down)->at.z, 2) && w.ray({20, 0, 50}, Down)->body == ball, "a bola tem o raio pedido");
    check(!w.ray({0, 0, 50}, {0, 0, -48}) && w.ray({0, 0, 50}, {0, 0, -48.3f}), "o raio acaba onde se disse");
    w.place(crate, {around({0, 0, 1}, 90), {10, 0, 0}});
    check(w.ray({10.9f, 0, 50}, Down) && !w.ray({10, .9f, 50}, Down), "a forma gira com o corpo");
    w.place(crate, {{0, 0, 7, 7}, {10, 0, 0}});
    check(w.ray({10.9f, 0, 50}, Down) && !w.ray({10, .9f, 50}, Down) && near(w.place(crate).r.w, std::sqrt(.5f), 1e-4f), "e um giro de tamanho qualquer serve");

    // Uma escada de dois degraus, com um dos triângulos virado ao contrário.
    const std::vector<Vec3> p{{0, 0, 0}, {2, 0, 0}, {2, 2, 0}, {0, 2, 0}, {2, 0, 1}, {4, 0, 1}, {4, 2, 1}, {2, 2, 1}};
    const std::vector<uint32_t> t{0, 1, 2, 0, 3, 2, 4, 5, 6, 4, 6, 7};
    const Body stairs = w.add(Shape::mesh(p, t), {at(0, 30, 5)});
    for (const auto& [x, y, z] : {Vec3{1.5f, .5f, 5}, Vec3{.5f, 1.5f, 5}, Vec3{3.5f, .5f, 6}, Vec3{2.5f, 1.5f, 6}}) {
        const auto above = w.ray({x, 30 + y, 50}, Down), below = w.ray({x, 30 + y, -50}, {0, 0, 100});
        check(above && above->body == stairs && near(above->at.z, z) && near(above->normal, {0, 0, 1}), "a malha se acha por cima");
        check(below && near(below->at.z, z) && near(below->normal, {0, 0, -1}), "e por baixo");
    }
    const Body drop = w.add(Shape::box({.4f, .4f, .4f}), {.at = at(3, 31, 8), .motion = Motion::Free});
    run(w, 3);
    check(near(w.place(drop).t, {3, 31, 6.2f}, .02f), "e segura o que cai nela");
}

static void terrain() {
    World w;
    constexpr int Columns = 7, Rows = 12;
    constexpr float Step = .5f;
    std::vector<float> h(size_t(Columns * Rows));
    const auto height = [](float x, float y) { return 2 + .3f * x - .2f * y; };
    for (int r = 0; r < Rows; r++) for (int c = 0; c < Columns; c++) h[size_t(r * Columns + c)] = height(float(c) * Step, float(r) * Step);
    const Body hill = w.add(Shape::terrain(h, Columns, Step), {at(100, 0, 0)});
    bool right = true, facing = true;
    for (float x = .1f; x < 3; x += .27f) for (float y = .1f; y < 5.5f; y += .27f) {
        const auto hit = w.ray({100 + x, y, 50}, Down);
        right &= hit && hit->body == hill && near(hit->at.z, height(x, y), .005f), facing &= hit && near(hit->normal, normalize(Vec3{-.3f, .2f, 1}), .02f);
    }
    check(right, "o terreno está na altura certa em toda parte, com x nas colunas e y nas linhas"), check(facing, "e a superfície olha para cima");
    check(!w.ray({99.9f, 1, 50}, Down) && !w.ray({103.1f, 1, 50}, Down) && !w.ray({101, -.1f, 50}, Down) && !w.ray({101, 5.6f, 50}, Down), "e acaba onde os pontos acabam");
    const Body drop = w.add(Shape::ball(.3f), {.at = at(101.5f, 2.5f, 5), .motion = Motion::Free});
    run(w, 1);
    const Vec3 on = w.place(drop).t;
    check(on.z > height(on.x - 100, on.y) + .25f, "e segura o que cai nele");

    std::vector<float> small{0, 0, 0, 0, 0, 0, 0, 0, NAN};
    small[4] = 1;
    w.add(Shape::terrain(small, 3, 1), {at(200, 0, 0)});
    check(w.ray({200.5f, .5f, 50}, Down) && near(w.ray({200.99f, .99f, 50}, Down)->at.z, .99f, .02f) && !w.ray({201.6f, 1.6f, 50}, Down) && w.ray({201.4f, .5f, 50}, Down), "onde não há ponto é buraco, e um terreno pequeno serve");
    const std::vector<float> corner{0, 0, 0, 1};
    w.add(Shape::terrain(corner, 2, 1), {at(300, 0, 0)});
    check(near(w.ray({300.5f, .49f, 50}, Down)->at.z, 0) && near(w.ray({300.75f, .75f, 50}, Down)->at.z, .5f), "o quadrado se parte da quina (1, 0) à (0, 1)");
}

static void groups() {
    World w;
    enum { Ground, Hero, Ghost };
    const Body floor = w.add(Shape::box({20, 20, 1}), {.at = at(0, 0, -.5f), .group = Ground});
    const Body hero = w.add(Shape::ball(.5f), {.at = at(0, 0, .5f), .motion = Motion::Free, .group = Hero});
    const Body ghost = w.add(Shape::ball(.5f), {.at = at(0, 0, 3), .motion = Motion::Free, .group = Ghost, .meets = Groups(1 << Ground)});
    const Body fallen = w.add(Shape::ball(.5f), {.at = at(5, 0, 3), .motion = Motion::Free, .group = 15, .meets = 0});
    // O grupo 5 aceita todos, mas o 4 não o aceita: basta um não querer, entre quem entrou antes ou depois.
    const auto loose = [&](float z, int group, Groups meets) { return w.add(Shape::ball(.5f), {.at = at(-5, 0, z), .motion = Motion::Free, .group = group, .meets = meets}); };
    const Body picky = loose(.5f, 4, 1 << Ground), open = loose(3, 5, Everyone), late = loose(5, 4, 1 << Ground);
    run(w, 3);
    check(near(w.place(picky).t.z, .5f, .025f) && near(w.place(open).t.z, .5f, .025f) && near(w.place(late).t.z, .5f, .025f), "basta um não querer");
    check(near(w.place(hero).t, {0, 0, .5f}, .025f) && near(w.place(ghost).t, {0, 0, .5f}, .025f), "quem não se encontra passa por dentro, e os dois param no chão");
    check(w.place(fallen).t.z < -20, "quem não encontra ninguém atravessa tudo");
    const auto first = w.ray({0, 0, 50}, Down, 1 << Ground);
    check(first && first->body == floor && !w.ray({0, 0, 50}, Down, 1 << 7), "o raio só vê os grupos pedidos");
    check(w.touching(Shape::ball(.4f), at(0, 0, .5f), 1 << Ghost) == std::vector{ghost}, "e a pergunta também");
}

static void moves() {
    World w;
    w.add(Shape::box({40, 40, 1}), {at(0, 0, -.5f)});
    const Body plate = w.add(Shape::box({4, 4, .2f}), {.at = at(0, 0, 1), .motion = Motion::Driven, .friction = 1});
    const Body rider = w.add(Shape::box({1, 1, 1}), {.at = at(0, 0, 1.6f), .motion = Motion::Free, .friction = 1});
    run(w, .5f);
    check(near(w.place(plate).t, {0, 0, 1}, 0), "o levado não cai");
    for (int i = 1; i <= 120; i++) w.drive(plate, at(float(i) / 60, 0, 1)), w.step();
    check(near(w.place(plate).t, {2, 0, 1}, .001f) && near(w.place(rider).t, {2, 0, 1.6f}, .1f), "e leva quem está em cima");
    w.drive(rider, at(50, 0, 0)), w.push(plate, {1e6f, 0, 0}), w.step();
    check(w.place(rider).t.x < 3 && near(w.speed(plate), {}, 0) && near(w.place(plate).t, {2, 0, 1}, .001f), "quem chegou para; só se leva quem entrou para isso, e nele a pancada não faz nada");
    for (const float bad : {0.f, -1.f, NAN}) {
        w.drive(plate, at(2.01f, 0, 1), bad), w.step();
        check(near(w.place(plate).t, {2.01f, 0, 1}, .001f), "tempo que não é maior que zero vale um passo, e o levado chega");
        w.drive(plate, at(2, 0, 1)), w.step();
    }
    w.drive(plate, {around({0, 0, 1}, 90), {2, 0, 3}}, .5f), run(w, .25f);
    check(near(w.place(plate).t, {2, 0, 2}, .01f) && near(w.speed(plate), {0, 0, 4}, .01f), "o caminho leva o tempo pedido");
    run(w, 2);
    check(near(w.place(plate).t, {2, 0, 3}, .001f) && near(w.place(plate).r.rotate({1, 0, 0}), {0, 1, 0}) && near(w.place(rider).t.z, 3.6f, .1f), "e acaba no lugar, com o giro pedido");
    w.drive(plate, at(2, 0, 4)), w.step(.2f);
    check(near(w.place(plate).t, {2, 0, 4}, .001f), "num passo maior que o tempo dele, também não passa do lugar");
    w.drive(plate, at(9, 0, 4), 5), w.step(), w.place(plate, at(-9, 0, 1)), run(w, .5f);
    check(near(w.place(plate).t, {-9, 0, 1}, 0), "posto noutro lugar, esquece para onde ia");
    w.drive(plate, at(NAN, 0, 1)), w.step(), w.drive(plate, {{NAN, 0, 0, 1}, {}}), w.step(), w.place(plate, at(0, NAN, 0));
    check(near(w.place(plate).t, {-9, 0, 1}, 0), "lugar que não é número não leva ninguém");

    World range({0, 0, 0});
    range.add(Shape::box({.05f, 10, 10}), {at(0, 0, 0)});
    const auto shot = [&](float y, bool fast) { return range.add(Shape::ball(.05f), {.at = at(-5, y, 0), .motion = Motion::Free, .speed = {300, 0, 0}, .fast = fast}); };
    const Body slow = shot(-2, false), quick = shot(2, true);
    for (int i = 0; i < 30; i++) range.step();
    check(range.place(slow).t.x > 1 && range.place(quick).t.x < 0, "o veloz para na parede fina quando se pede");

    World slab;
    slab.add(Shape::box({10, 10, 1}), {at(0, 0, -.5f)});
    const Body stone = slab.add(Shape::box({1, 1, 1}), {.at = at(0, 0, 1.5f), .motion = Motion::Free});
    for (int i = 0; i < 20; i++) slab.step(.25f);
    check(near(slab.place(stone).t, {0, 0, .5f}, .025f), "um passo comprido vai em pedaços, e ninguém atravessa o chão");
    const Vec3 rests = slab.place(stone).t;
    check(slab.step(0) && slab.step(-1) && slab.step(NAN) && near(slab.place(stone).t, rests, 0), "tempo que não anda não muda nada");
}

static void asks() {
    World w;
    const Body wall = w.add(Shape::box({1, 10, 10}), {at(5, 0, 0)}), post = w.add(Shape::box({1, 1, 1}), {at(0, 5, 0)});
    const auto hit = w.sweep(Shape::ball(.5f), at(0, 0, 0), {10, 0, 0});
    check(hit && hit->body == wall && near(hit->far, 4) && near(hit->at, {4.5f, 0, 0}) && near(hit->normal, {-1, 0, 0}), "a bola anda até encostar");
    check(!w.sweep(Shape::ball(.5f), at(0, 0, 0), {3.9f, 0, 0}) && !w.sweep(Shape::ball(.5f), at(0, 0, 0), {-10, 0, 0}) && !w.sweep(Shape::ball(.5f), at(0, 0, 0), {10, 0, 0}, 1 << 3), "e não acha o que não alcança, nem o grupo que não se pediu");
    const auto tall = w.sweep(Shape::box({1, 1, 4}), {around({0, 1, 0}, 90), {0, 0, 0}}, {10, 0, 0});
    check(tall && near(tall->far, 2.5f), "a forma gira antes de andar");
    const auto inside = w.sweep(Shape::ball(.5f), at(4.4f, 0, 0), {10, 0, 0});
    check(inside && inside->far == 0, "quem já começa encostado não anda");
    check(w.touching(Shape::box({12, 12, 1}), at(0, 0, 0)) == std::vector{wall, post} && w.touching(Shape::ball(1), at(-5, -5, 0)).empty(), "quem encosta aparece uma vez, na ordem em que entrou");
    check(!w.ray({}, {}) && !w.ray({NAN, 0, 0}, Down) && !w.sweep(Shape::ball(1), at(0, 0, 0), {}) && !w.ray({4, 0, 0}, {0, 0, 100}), "pergunta sem sentido não acha nada");
}

static void numbers() {
    World w({0, 0, -9.81f}, 8);
    const Shape ball = Shape::ball(1);
    const Body old = w.add(ball, {at(0, 0, 0)});
    w.remove(old), w.remove(old);
    bool mixed = false;
    for (int i = 0; i < 1000; i++) {
        const Body b = w.add(ball, {at(1, 2, 3)});
        mixed |= w.has(old) || b == old || !w.has(b), w.remove(b);
    }
    check(!mixed && w.size() == 0, "o número de quem saiu nunca vale para outro");
    w.place(old, at(1, 1, 1)), w.push(old, {1, 1, 1}), w.drive(old, at(1, 1, 1)), w.place(Body{}, at(1, 1, 1));
    check(near(w.place(old).t, {}, 0) && near(w.speed(old), {}, 0) && !w.resting(old) && !w.has(Body{}), "e com ele nada acontece");
    for (int i = 0; i < 8; i++) w.add(ball, {at(float(i) * 3, 0, 0)});
    refuses<std::length_error>([&] { w.add(ball, {}); }, "corpo a mais do que cabe");
    check(w.size() == 8, "e os que estavam continuam");

    World crowd;
    for (int i = 0; i < 600; i++) crowd.add(ball, {.at = at(float(i) * .0001f, 0, 0), .motion = Motion::Free});
    check(!crowd.step(), "batida demais para um passo é avisada");
}

static void refusals() {
    using Bad = std::invalid_argument;
    const std::vector<Vec3> p{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    const std::vector<float> flat(9);
    const std::vector<uint32_t> face{0, 1, 2}, beyond{0, 1, 3}, half{0, 1}, mixed{0, 1, 2, 0, 1, 3};
    refuses<Bad>([] { Shape::box({1, 0, 1}); }, "caixa sem largura"), refuses<Bad>([] { Shape::box({1, NAN, 1}); }, "caixa que não é número"), refuses<Bad>([] { Shape::ball(-1); }, "bola negativa");
    refuses<Bad>([] { Shape::ball(INFINITY); }, "bola sem fim"), refuses<Bad>([] { Shape::capsule(.5f, 1); }, "cápsula mais baixa que as pontas"), refuses<Bad>([] { Shape::capsule(-1, 1); }, "cápsula negativa");
    refuses<Bad>([&] { Shape::mesh(p, beyond); }, "triângulo com ponto que não há"), refuses<Bad>([&] { Shape::mesh(p, half); }, "triângulo de duas pontas"), refuses<Bad>([&] { Shape::mesh(p, {}); }, "malha vazia");
    refuses<Bad>([&] { Shape::mesh(p, mixed); }, "triângulo ruim no meio dos bons"), refuses<Bad>([&] { Shape::mesh(std::vector<Vec3>{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, NAN, 0}}, face); }, "ponto que não é número");
    refuses<Bad>([&] { Shape::terrain(flat, 4, 1); }, "terreno com linha quebrada"), refuses<Bad>([&] { Shape::terrain(flat, 9, 1); }, "terreno de uma linha"), refuses<Bad>([&] { Shape::terrain(flat, 3, 0); }, "terreno sem passo"), refuses<Bad>([&] { Shape::terrain(flat, 0, 1); }, "terreno sem coluna");
    World w;
    const Shape ground = Shape::terrain(flat, 3, 1), sheet = Shape::mesh(p, face);
    refuses<Bad>([&] { w.add(ground, {.motion = Motion::Free}); }, "terreno solto"), refuses<Bad>([&] { w.add(sheet, {.motion = Motion::Driven}); }, "malha levada");
    refuses<Bad>([&] { w.touching(sheet, {}); }, "perguntar com malha"), refuses<Bad>([&] { w.sweep(ground, {}, Down); }, "andar com terreno");
    refuses<Bad>([&] { w.add(Shape::ball(1), {.at = at(NAN, 0, 0)}); }, "lugar que não é número"), refuses<Bad>([&] { w.add(Shape::ball(1), {.motion = Motion::Free, .mass = -1}); }, "massa negativa");
    refuses<Bad>([&] { w.add(Shape::ball(1), {.friction = 1.5f}); }, "atrito acima de um"), refuses<Bad>([&] { w.add(Shape::ball(1), {.bounce = -.1f}); }, "quique negativo"), refuses<Bad>([&] { w.add(Shape::ball(1), {.friction = NAN}); }, "atrito que não é número");
    refuses<Bad>([&] { w.add(Shape::ball(1), {.group = 16}); }, "grupo que não existe"), refuses<Bad>([&] { w.add(Shape::ball(1), {.group = -1}); }, "grupo negativo");
    check(w.size() == 0, "o que foi recusado não entra");
}

// Um monte de coisas caindo umas nas outras. O número que sai junta o lugar exato de cada uma.
static uint64_t mess(int threads) {
    World w({0, 0, -9.81f}, 4096, threads);
    std::vector<float> h(64 * 64);
    for (size_t i = 0; i < h.size(); i++) h[i] = float(i * 7 % 13) * .1f;
    w.add(Shape::terrain(h, 64, 1), {at(-32, -32, 0)});
    const Shape all[]{Shape::box({1, .5f, .7f}), Shape::ball(.4f), Shape::capsule(.3f, 1.2f)};
    std::vector<Body> bodies;
    for (int i = 0; i < 600; i++) bodies.push_back(w.add(all[i % 3], {.at = at(float(i % 10) - 5 + float(i % 7) * .0625f, float(i / 10 % 10) - 5, 3 + float(i / 100) * 1.5f), .motion = Motion::Free, .bounce = .2f}));
    for (int i = 0; i < 240; i++) w.step();
    uint64_t sum = 14695981039346656037u;
    for (const Body b : bodies) {
        const Rigid r = w.place(b);
        uint32_t bits[7];
        memcpy(bits, &r.t, 12), memcpy(bits + 3, &r.r, 16);
        for (const uint32_t v : bits) sum = (sum ^ v) * 1099511628211u;
    }
    return sum;
}

int main() {
    falls(), weighs(), shapes(), terrain(), groups(), moves(), asks(), numbers(), refusals();
    const uint64_t one = mess(1);
    check(one == mess(1) && one == mess(3) && one == mess(8), "o mesmo mundo dá o mesmo resultado, até a última casa, com uma thread ou oito");
    check(one == 0xf3755627a88b9c69u, "e em qualquer máquina: o número é o mesmo no PC e em ARM. Muda ao trocar a versão do Jolt, e aí se escreve o novo");
    printf("%d conferências, %d com erro; a bagunça deu %016llx\n", done, errors, static_cast<unsigned long long>(one));
    return errors != 0;
}
