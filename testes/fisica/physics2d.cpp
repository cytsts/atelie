// SPDX-License-Identifier: MIT
// A física em 2D, só pela nossa interface: o que cai, o que segura, a plataforma de um lado só, os avisos, o personagem e o mesmo percurso sempre.
#include <cstdio>
#include <cstring>
#include <functional>
#include <utility>

#include "atelie/physics2d_script.h"
#include "atelie/tilemap.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool near(float a, float b, float by = .01f) { return std::fabs(a - b) <= by; }
static bool near(Vec2 a, Vec2 b, float by = .01f) { return near(a.x, b.x, by) && near(a.y, b.y, by); }
static void run(World2D& w, float seconds) { for (int i = int(seconds / World2D::Tick + .5f); i > 0; i--) w.step(); }
template <class Error> static void refuses(const std::function<void()>& f, const std::string& what) {
    try { f(); } catch (const Error&) { done++; return; } catch (...) {}
    check(false, "recusa " + what);
}
static bool told(const World2D& w, Body a, Body b, bool began, bool sensor) {
    for (const Touch& t : w.touches()) if (t.began == began && t.sensor == sensor && ((t.a == a && t.b == b) || (!sensor && t.a == b && t.b == a))) return true;
    return false;
}
static const Vec2 Down{0, 100};
static const Shape2D Crate = Shape2D::box({1, 1}), Ball = Shape2D::ball(.5f);

static void falls() {
    World2D w;
    const Body floor = w.add(Shape2D::box({40, 1}), {.at = {{0, .5f}}});
    const Body ball = w.add(Ball, {.at = {{0, -10}}, .motion = Motion::Free});
    run(w, 1);
    check(near(w.place(ball).at, {0, -10 + 9.81f / 2}, .1f) && near(w.speed(ball).y, 9.81f), "y cresce para baixo, e em um segundo cai 4,9 m");
    run(w, 5);
    check(near(w.place(ball).at, {0, -.5f}, .02f) && w.resting(ball), "a bola para em cima do chão, e descansa");
    w.place(ball, {{3, -2}});
    check(near(w.place(ball).at, {3, -2}, 0) && !w.resting(ball), "posta noutro lugar, acorda");
    run(w, 4), w.remove(floor), run(w, 1);
    check(w.place(ball).at.y > 3, "sem o chão, quem dormia nele cai");

    const Body tower = w.add(Shape2D::box({4, 1}), {.at = {{50, .5f}}});
    std::vector<Body> pile;
    for (int i = 0; i < 10; i++) pile.push_back(w.add(Crate, {.at = {{50, -.5f - float(i)}}, .motion = Motion::Free}));
    run(w, 5);
    check(near(w.place(pile[9]).at, {50, -9.5f}, .06f) && w.resting(pile[9]), "dez caixas empilhadas ficam em pé");
    w.place(tower, {{50, 9}}), run(w, .5f);
    check(w.place(pile[0]).at.y > 0, "o chão que sai de baixo também acorda quem dormia");

    World2D space({0, 0});
    const Body water = space.add(Crate, {.motion = Motion::Free}), light = space.add(Crate, {.at = {{5, 0}}, .motion = Motion::Free, .mass = 10});
    space.push(water, {100, 0}), space.push(light, {0, 10});
    check(near(space.speed(water), {1, 0}) && near(space.speed(light), {0, 1}), "sem massa, o metro quadrado pesa 100 kg; com ela, o que se disse");
    space.speed(light, {0, -2}), run(space, 1);
    check(near(space.place(light).at, {5, -2}, .05f), "a velocidade se pode dizer");

    World2D green({0, 0});                                  // o minigolfe, visto de cima
    green.add(Shape2D::box({1, 10}), {.at = {{4, 0}}});
    const Body putt = green.add(Shape2D::ball(.1f), {.motion = Motion::Free, .speed = {0, 3}, .drag = 1.5f}), bank = green.add(Shape2D::ball(.1f), {.at = {{2, -3}}, .motion = Motion::Free, .bounce = 1, .speed = {6, 0}, .drag = 1.5f});
    const Body spun = green.add(Crate, {.at = {{-5, 0}}, .motion = Motion::Free, .spin_drag = 2}), hits = green.add(Shape2D::ball(.1f), {.at = {{-5.4f, 3}}, .motion = Motion::Free, .mass = 50, .speed = {0, -4}});
    run(green, 1);
    const float half = green.speed(putt).y, turned = green.place(spun).turn;
    run(green, 9);
    const float rests = green.place(spun).turn;
    run(green, 1);
    check(near(half, 3 * std::exp(-1.5f), .03f) && green.resting(putt) && near(green.place(putt).at, {0, 2}, .1f), "com amortecimento, a bola para sozinha, perto de velocidade sobre amortecimento");
    check(green.resting(bank) && near(green.place(bank).at.x, .8f, .2f), "e também depois de bater na tabela");
    check(turned != 0 && near(green.place(spun).turn, rests, .01f) && !green.resting(hits), "o giro também para, e quem não tem amortecimento segue");
    const Body cart = green.add(Crate, {.at = {{20, 0}}, .motion = Motion::Driven, .drag = 5, .spin_drag = 5});
    green.drive(cart, {{24, 0}, 90}, 1), run(green, .5f);
    check(near(green.place(cart).at, {22, 0}, .01f) && near(green.place(cart).turn, 45, .1f) && near(green.speed(cart), {4, 0}, .01f), "o levado não se amortece: vai no passo pedido");
    World2D plain;
    plain.add(Shape2D::box({80, 1}), {.at = {{0, .5f}}});
    const Body rolls = plain.add(Shape2D::ball(.1f), {.at = {{-30, -.1f}}, .motion = Motion::Free, .speed = {3, 0}}), stops = plain.add(Shape2D::ball(.1f), {.at = {{0, -.1f}}, .motion = Motion::Free, .speed = {3, 0}, .drag = 1, .spin_drag = 1});
    run(plain, 8);
    check(!plain.resting(rolls) && plain.resting(stops) && plain.place(stops).at.x > 1 && plain.place(stops).at.x < 3.5f, "no plano, com gravidade, também");
}

static void slopes() {
    World2D w;
    const Body up = w.add(Shape2D::ramp({4, 2}), {.at = {{0, 0}}}), back = w.add(Shape2D::ramp({4, 2}, true), {.at = {{10, 0}}});
    const auto at = [&](float x) { return w.ray({x, -50}, Down); };
    check(at(1) && at(1)->body == up && near(at(1)->at.y, -.5f) && near(at(-1)->at.y, .5f) && near(at(1)->normal, {-.447f, -.894f}), "a rampa sobe para a direita");
    check(at(11) && at(11)->body == back && near(at(11)->at.y, .5f) && near(at(9)->at.y, -.5f), "ou para a esquerda");
    World2D tilt;
    tilt.add(Shape2D::box({40, 1}), {.at = {{0, 0}, 20}, .friction = 1});
    const Body grips = tilt.add(Crate, {.at = {{0, -1.07f}, 20}, .motion = Motion::Free, .friction = .5f}), slips = tilt.add(Crate, {.at = {{5, .75f}, 20}, .motion = Motion::Free, .friction = .05f});
    run(tilt, 2);
    check(near(tilt.place(grips).at.x, 0, .1f) && tilt.place(slips).at.x > 7, "na mesma rampa, o áspero fica e o liso escorrega; giro positivo desce para a direita");
    for (const float turn : {0.f, 30.f, 90.f, -135.f, 179.f, 400.f}) {
        tilt.place(grips, {{0, -9}, turn});
        check(near(std::remainder(tilt.place(grips).turn - turn, 360.f), 0, 1e-4f), "o giro que se põe é o que se lê");
    }
}

static void groups() {
    World2D w;
    enum { Ground, Hero, Ghost };
    const Body floor = w.add(Shape2D::box({20, 1}), {.at = {{0, .5f}}, .group = Ground});
    w.add(Ball, {.at = {{0, -.5f}}, .motion = Motion::Free, .group = Hero});
    const Body ghost = w.add(Ball, {.at = {{0, -3}}, .motion = Motion::Free, .group = Ghost, .meets = Groups(1 << Ground)});
    const Body fallen = w.add(Ball, {.at = {{5, -3}}, .motion = Motion::Free, .group = 15, .meets = 0});
    run(w, 3);
    check(near(w.place(ghost).at.y, -.5f, .025f) && w.place(fallen).at.y > 20, "quem não se encontra passa por dentro, e o chão só segura quem o quer");
    const auto first = w.ray({0, -50}, Down, 1 << Ground);
    check(first && first->body == floor && !w.ray({0, -50}, Down, 1 << 7), "o raio só vê os grupos pedidos");
    check(w.touching(Shape2D::ball(.4f), {{0, -.5f}}, 1 << Ghost) == std::vector{ghost} && w.touching(Ball, w.place(fallen)) == std::vector{fallen}, "e a pergunta também, até quem não encontra ninguém");
}

static void moves() {
    World2D w;
    const Body plate = w.add(Shape2D::box({4, .2f}), {.at = {{0, -1}}, .motion = Motion::Driven, .friction = 1});
    const Body rider = w.add(Crate, {.at = {{0, -1.6f}}, .motion = Motion::Free, .friction = 1});
    run(w, 2);
    check(near(w.place(plate).at, {0, -1}, 0) && w.resting(rider), "o levado não cai");
    for (int i = 1; i <= 120; i++) w.drive(plate, {{float(i) / 60, -1}}), w.step();
    check(near(w.place(plate).at, {2, -1}, .001f) && near(w.place(rider).at, {2, -1.6f}, .1f), "e leva quem está em cima, que acorda");
    w.drive(rider, {{50, 0}}), w.push(plate, {1e6f, 0}), w.speed(plate, {9, 0}), w.step();
    check(w.place(rider).at.x < 3 && near(w.speed(plate), {}, 0) && near(w.place(plate).at, {2, -1}, 0), "quem chegou para no lugar exato; só se leva quem entrou para isso");
    w.drive(plate, {{2, -3}, 90}, .5f), run(w, .25f);
    check(near(w.place(plate).at, {2, -2}, .01f) && near(w.speed(plate), {0, -4}, .01f), "o caminho leva o tempo pedido");
    run(w, 1);
    check(near(w.place(plate).at, {2, -3}, 0) && near(w.place(plate).turn, 90, .001f), "e acaba no lugar, com o giro pedido");
    w.drive(plate, {{9, 0}}, 5), w.step(), w.place(plate, {{-9, 0}}), run(w, .5f);
    check(near(w.place(plate).at, {-9, 0}, 0), "posto noutro lugar, esquece para onde ia");
    w.drive(plate, {{NAN, 0}}), w.step(), w.place(plate, {{0, NAN}}), w.speed(rider, {NAN, 0}), w.push(rider, {0, NAN}), w.step();
    check(near(w.place(plate).at, {-9, 0}, 0) && std::isfinite(w.place(rider).at.x), "o que não é número não leva ninguém");

    World2D range({0, 0});
    range.add(Shape2D::box({.05f, 10}), {});
    const Body shot = range.add(Shape2D::ball(.05f), {.at = {{-5, 2}}, .motion = Motion::Free, .speed = {300, 0}});
    run(range, .5f);
    check(range.place(shot).at.x < 0, "o veloz para na parede fina");

    World2D slab;
    slab.add(Shape2D::box({10, 1}), {.at = {{0, .5f}}});
    const Body stone = slab.add(Crate, {.at = {{0, -1.5f}}, .motion = Motion::Free});
    for (int i = 0; i < 20; i++) slab.step(.25f);
    check(near(slab.place(stone).at, {0, -.5f}, .025f), "um passo comprido vai em pedaços, e ninguém atravessa o chão");
    const Vec2 rests = slab.place(stone).at;
    slab.step(0), slab.step(-1), slab.step(NAN), slab.step(INFINITY);
    check(near(slab.place(stone).at, rests, 0), "tempo que não anda não muda nada");
}

static void one_way() {
    World2D w;
    const auto deck = [&](float x, float turn = 0) { return w.add(Shape2D::box({6, .3f}), {.at = {{x, 0}, turn}, .one_way = true}); };
    deck(0), deck(20), deck(40, 180), deck(60);
    w.add(Shape2D::ramp({6, 3}), {.at = {{80, 0}}, .one_way = true});
    const auto crate = [&](float x, float y, Vec2 speed) { return w.add(Crate, {.at = {{x, y}}, .motion = Motion::Free, .speed = speed, .upright = true}); };
    const Body slow = crate(0, -2, {}), hard = crate(2, -.9f, {0, 40}), rises = crate(20, 3, {0, -12}), flipped = crate(40, -3, {}), side = crate(55, 0, {9, -4}), stuck = crate(60, .3f, {}), leans = crate(80, -3, {});
    float top = 9;
    for (int i = 0; i < 180; i++) w.step(), top = std::min(top, w.place(rises).at.y);
    check(near(w.place(slow).at.y, -.65f, .02f) && near(w.place(hard).at.y, -.65f, .02f), "a plataforma de um lado só segura quem cai nela, devagar ou depressa");
    check(top < -3 && near(w.place(rises).at.y, -.65f, .02f), "quem vem por baixo passa, e na volta fica em cima");
    check(w.place(flipped).at.y > 5, "virada, não segura quem vem do outro lado");
    check(w.place(side).at.x > 60 && w.place(side).at.y > 5 && w.place(stuck).at.y > 5, "pelo lado se passa, e quem já estava no meio dela cai");
    check(w.place(leans).at.y < 2 && w.place(leans).at.x < 80, "numa rampa de um lado só se escorrega por cima");
    World2D fast;
    fast.add(Shape2D::box({6, .1f}), {.one_way = true});
    const Body up = fast.add(Shape2D::ball(.1f), {.at = {{0, 2}}, .motion = Motion::Free, .speed = {0, -60}}), down = fast.add(Shape2D::ball(.1f), {.at = {{1, -2}}, .motion = Motion::Free, .speed = {0, 60}});
    run(fast, .5f);
    check(near(fast.place(up).at.y, 2 - 30 + 9.81f / 8, .2f) && near(fast.place(down).at.y, -.15f, .02f), "o veloz também: sobe através dela sem perder tempo, e não desce");
    World2D rain;                                            // de 1 a 20 m/s, a caixa entra até 15 cm antes de a física perceber, e leva alguns passos para sair
    rain.add(Shape2D::box({80, .3f}), {.one_way = true});
    std::vector<Body> drops;
    for (int i = 0; i < 60; i++) drops.push_back(rain.add(Crate, {.at = {{float(i) * 1.2f - 36, -2 - float(i % 7) * .03f}}, .motion = Motion::Free, .speed = {0, 1 + float(i) / 3}}));
    run(rain, 2);
    bool all = true;
    for (const Body b : drops) all &= near(rain.place(b).at.y, -.65f, .02f);
    check(all, "a qualquer velocidade de queda, ela segura");
}

static TileMap level() {
    TileMap m;
    m.tiles.columns = 64, m.terrains["terra"] = {.name = "Terra", .rule = Terrain::Sides, .first = 0, .solid = true}, m.terrains["mato"] = {.name = "Mato", .rule = Terrain::One, .first = 20};
    m.layers["chao"];
    const auto fill = [&](Cells c, const char* what = "terra") { m.paint_terrain("chao", c, what); };
    fill({-20, 0, 60, 2}), fill({-20, -12, -20, 0}), fill({60, -12, 60, 0}), fill({12, -2, 20, -1}), fill({24, -4, 30, -4}), fill({-10, -3, -5, -1}), fill({5, -1, 9, -1}, "mato");
    return m;
}

static void notices() {
    World2D w;
    const Body floor = w.add(Shape2D::box({20, 1}), {.at = {{0, .5f}}}), ball = w.add(Ball, {.at = {{0, -3}}, .motion = Motion::Free});
    const Body door = w.add(Shape2D::box({2, 1}), {.at = {{0, -2}}, .sensor = true}), zone = w.add(Shape2D::box({4, 4}), {.at = {{0, 0}}, .sensor = true});
    std::string story;
    for (int i = 0; i < 120; i++) {
        w.step();
        if (told(w, door, ball, true, true)) story += "entra ";
        if (told(w, door, ball, false, true)) story += "sai ";
        if (told(w, floor, ball, true, false)) story += "bate ";
        for (const Touch& t : w.touches()) check(t.sensor ? t.b == ball : t.a != door && t.b != door && t.a != zone && t.b != zone, "o sensor vem primeiro, e não avisa do chão parado nem de outro sensor");
    }
    check(story == "entra sai bate " && near(w.place(ball).at.y, -.5f, .02f), "o sensor avisa quem entrou e quem saiu, sem segurar, e o chão avisa a batida: " + story);
    w.step();
    check(w.touches().empty(), "aviso vem uma vez só");
    w.remove(ball), w.step();
    check(told(w, floor, ball, false, false) && told(w, zone, ball, false, true) && !w.has(ball), "quem foi tirado ainda avisa que largou, com o número dele");
    w.step();
    check(w.touches().empty(), "e depois some");
    const auto seen = w.ray({0, -50}, Down);
    check(seen && seen->body == floor && w.touching(Crate, {{0, -2}}).empty() && near(w.sweep(Crate, {{0, -5}}, Down)->at.y, 0), "nenhuma pergunta vê o sensor");

    const Body lift = w.add(Crate, {.at = {{0, -5}}, .motion = Motion::Driven});
    w.step(), w.place(lift, {{0, -2}}), w.step(.1f);
    check(told(w, door, lift, true, true), "o que foi posto lá de uma vez também é visto");
    World2D map;                                             // a zona parada encosta no chão, e disso não se avisa: nem ao tirar um, nem ao tirar o outro
    map.add(Shape2D::box({4, 4}), {.sensor = true});
    std::vector<Body> ground = add_solids(map, level(), 16);
    const auto quiet = [&](const std::string& when) { map.step(); check(map.touches().empty(), "ninguém larga quem nunca encostou: " + when); };
    quiet("ao entrar");
    for (const Body b : ground) map.remove(b);
    ground = add_solids(map, level(), 16);
    quiet("ao refazer o mapa"), quiet("depois dele");
    const Body zone2 = map.add(Shape2D::box({4, 4}), {.at = {{5, 0}}, .sensor = true});
    quiet("com mais um sensor"), map.remove(zone2), quiet("ao tirar o sensor");
}

static void asks() {
    World2D w;
    const Body wall = w.add(Shape2D::box({1, 10}), {.at = {{5, 0}}}), post = w.add(Crate, {.at = {{0, 5}}}), pole = w.add(Shape2D::capsule(.3f, 1.8f), {.at = {{20, 0}}});
    const auto hit = w.sweep(Ball, {}, {10, 0});
    check(hit && hit->body == wall && near(hit->far, 4) && near(hit->at, {4.5f, 0}) && near(hit->normal, {-1, 0}), "a bola anda até encostar");
    check(!w.sweep(Ball, {}, {3.9f, 0}) && !w.sweep(Ball, {}, {-10, 0}) && !w.sweep(Ball, {}, {10, 0}, 1 << 3), "e não acha o que não alcança, nem o grupo que não se pediu");
    check(near(w.sweep(Shape2D::box({1, 4}), {{0, 0}, 90}, {10, 0})->far, 2.5f), "a forma gira antes de andar");
    check(w.sweep(Ball, {{4.4f, 0}}, {10, 0})->far == 0, "quem já começa encostado não anda");
    check(w.touching(Shape2D::box({12, 12}), {}) == std::vector{wall, post} && w.touching(Shape2D::ball(1), {{-5, -5}}).empty(), "quem encosta vem na ordem em que entrou");
    const auto top = w.ray({20, -50}, Down);
    check(top && top->body == pole && near(top->at, {20, -.9f}) && near(top->normal, {0, -1}) && near(top->far, 49.1f) && !w.ray({20.31f, -50}, Down), "a cápsula fica em pé, com a altura e o raio pedidos");
    check(!w.ray({5, 0}, {0, 3}) && near(w.ray({5, 0}, {20, 0})->at.x, 19.7f), "o raio não vê aquele em que começa");
    check(!w.ray({}, {}) && !w.ray({NAN, 0}, Down) && !w.sweep(Ball, {}, {}) && !w.sweep(Ball, {{0, NAN}}, Down) && w.touching(Ball, {{NAN, 0}}).empty(), "pergunta sem sentido não acha nada");
}

static void numbers() {
    World2D w;
    const Body old = w.add(Ball, {});
    w.remove(old), w.remove(old);
    bool mixed = false;
    for (int i = 0; i < 70000; i++) {                       // o Box2D repete o número dele depois de 65536 trocas
        const Body b = w.add(Ball, {});
        mixed |= w.has(old) || b == old || !w.has(b), w.remove(b);
        if (i % 1000 == 0) w.step();
    }
    check(!mixed && w.size() == 0, "o número de quem saiu nunca vale para outro");
    w.place(old, {{1, 1}}), w.push(old, {1, 1}), w.drive(old, {{1, 1}}), w.place(Body{}, {{1, 1}}), w.speed(old, {1, 1}), w.step();
    check(near(w.place(old).at, {}, 0) && near(w.speed(old), {}, 0) && !w.resting(old) && !w.has(Body{}), "e com ele nada acontece");
    std::vector<std::unique_ptr<World2D>> many;
    refuses<std::length_error>([&] { for (int i = 0; i < 200; i++) many.push_back(std::make_unique<World2D>()); }, "mundo a mais do que cabe");

    using Bad = std::invalid_argument;
    refuses<Bad>([] { Shape2D::box({1, 0}); }, "caixa sem altura"), refuses<Bad>([] { Shape2D::box({NAN, 1}); }, "caixa que não é número"), refuses<Bad>([] { Shape2D::box({.001f, .001f}); }, "caixa pequena demais");
    refuses<Bad>([] { Shape2D::ball(-1); }, "bola negativa"), refuses<Bad>([] { Shape2D::ball(INFINITY); }, "bola sem fim"), refuses<Bad>([] { Shape2D::capsule(.5f, 1); }, "cápsula mais baixa que as pontas"), refuses<Bad>([] { Shape2D::ramp({-1, 1}); }, "rampa negativa");
    refuses<Bad>([] { Shape2D::convex(std::vector<Vec2>{{0, 0}, {1, 0}}); }, "forma de dois pontos"), refuses<Bad>([] { Shape2D::convex(std::vector<Vec2>(9)); }, "forma de nove"), refuses<Bad>([] { Shape2D::convex(std::vector<Vec2>{{0, 0}, {1, 0}, {2, 0}}); }, "forma sem miolo"), refuses<Bad>([] { Shape2D::convex(std::vector<Vec2>{{0, 0}, {1, 0}, {0, NAN}}); }, "ponto que não é número");
    refuses<Bad>([&] { w.add(Ball, {.at = {{NAN, 0}}}); }, "lugar que não é número"), refuses<Bad>([&] { w.add(Ball, {.mass = -1}); }, "massa negativa"), refuses<Bad>([&] { w.add(Ball, {.friction = 1.5f}); }, "atrito acima de um"), refuses<Bad>([&] { w.add(Ball, {.bounce = NAN}); }, "quique que não é número"), refuses<Bad>([&] { w.add(Ball, {.drag = -1}); }, "amortecimento negativo"), refuses<Bad>([&] { w.add(Ball, {.spin_drag = NAN}); }, "amortecimento que não é número");
    refuses<Bad>([&] { w.add(Ball, {.group = 16}); }, "grupo que não existe"), refuses<Bad>([] { World2D({NAN, 0}); }, "gravidade que não é número"), refuses<Bad>([&] { Character2D(w, {}, .01f); }, "personagem fino demais"), refuses<Bad>([&] { Character2D(w, {}, .3f, 1.6f, 99); }, "personagem em grupo que não há");
    check(w.size() == 0, "o que foi recusado não entra");
}

// ---- o personagem ----
struct Stage {
    World2D w;
    Character2D hero;
    explicit Stage(Vec2 at) : hero(w, at) {}
    Body block(float x0, float y0, float x1, float y1, Put2D put = {}) { put.at.at = {(x0 + x1) / 2, (y0 + y1) / 2}; return w.add(Shape2D::box({x1 - x0, y1 - y0}), put); }
    void go(const Intent& wants, float seconds, const std::function<void()>& each = {}) { for (int i = int(seconds * 60 + .5f); i > 0; i--) { w.step(), hero.step(wants); if (each) each(); } }
    float feet() const { return hero.at().y + .8f; }
};

static void walks() {
    Stage s({0, -2});
    for (int i = -5; i < 40; i++) s.block(float(i), 0, float(i + 1), 1);  // um bloco por azulejo, de propósito: cheio de emendas
    for (int i = -6; i < 0; i++) s.block(40, float(i), 41, float(i + 1));
    s.go({}, 1);
    check(s.hero.grounded() && near(s.feet(), 0) && near(s.hero.speed(), {}, 0), "cai e para em pé no chão");
    const Vec2 still = s.hero.at();
    s.go({}, 2);
    check(near(s.hero.at(), still, 0), "parado, não se mexe nem na última casa");
    s.go({.way = 1}, .5f);
    float slowest = 9, highest = 9, lowest = -9;
    bool always = true;
    float last = s.hero.at().x;
    s.go({.way = 1}, 5, [&] { slowest = std::min(slowest, s.hero.at().x - last), last = s.hero.at().x, highest = std::min(highest, s.feet()), lowest = std::max(lowest, s.feet()), always &= s.hero.grounded(); });
    check(near(slowest, .1f, .0005f) && always && lowest - highest < .001f, "anda por cima das emendas sem enganchar, sem pular e sem perder velocidade");
    s.go({.way = 1}, 3);
    check(near(s.hero.at().x, 39.7f, .02f) && s.hero.wall() == 1 && near(s.hero.speed(), {}, .001f) && s.hero.grounded(), "para na parede, e diz de que lado ela está");
    bool caught = false;
    s.go({.way = 1, .jump = true}, .2f);
    s.go({.way = 1, .jump = true}, 1.5f, [&] { caught |= s.hero.grounded() && s.feet() < -.1f; });
    check(!caught && s.hero.grounded() && near(s.feet(), 0), "na parede feita de blocos também não engancha, pulando e caindo encostado nela");
    s.go({.way = -1}, .1f);
    check(s.hero.wall() == 0 && s.hero.speed().x < 0, "e sai dela");

    const auto wrong = [&](float Skills::* what, float value, const std::string& name) {
        const float was = std::exchange(s.hero.skills.*what, value);
        bool why = false;
        try { s.hero.step({}); } catch (const std::invalid_argument& e) { why = std::string(e.what()).find(name) != std::string::npos; }
        check(why, "recusa o ajuste e diz qual: " + name + " " + std::to_string(value)), s.hero.skills.*what = was;
    };
    for (const auto& [what, name] : std::vector<std::pair<float Skills::*, std::string>>{{&Skills::speed, "speed"}, {&Skills::gain, "gain"}, {&Skills::air_gain, "air_gain"}, {&Skills::jump, "jump"}, {&Skills::fall, "fall"}, {&Skills::steep, "steep"}, {&Skills::late, "late"}, {&Skills::early, "early"}, {&Skills::strength, "strength"}})
        for (const float value : {NAN, INFINITY, -1.f}) wrong(what, value, name);
    wrong(&Skills::steep, 0, "steep"), wrong(&Skills::steep, 90, "steep");
}

static void climbs() {
    Stage s({-3, -1});
    s.block(-20, 0, 0, 1), s.block(4, -2, 12, 1);
    s.w.add(Shape2D::ramp({4, 2}), {.at = {{2, -1}}});
    s.w.add(Shape2D::ramp({1, 3}), {.at = {{11.5f, -3.5f}}});   // 72 graus
    s.go({.way = 1}, .3f);
    bool always = true;
    float fastest = 0, slowest = 99;
    Vec2 last = s.hero.at();
    const auto watch = [&] { const Vec2 now = s.hero.at(); const float went = std::hypot(now.x - last.x, now.y - last.y); if (now.x > .8f && now.x < 3.5f) fastest = std::max(fastest, went), slowest = std::min(slowest, went); last = now, always &= s.hero.grounded(); };
    while (s.hero.at().x < 2) s.go({.way = 1}, 1 / 60.f, watch);
    s.go({}, .3f, watch);
    const Vec2 still = s.hero.at();
    s.go({}, 3);
    check(near(s.hero.at(), still, 0) && near(s.hero.speed(), {}, 0), "parado na rampa, não escorrega");
    fastest = 0, slowest = 99, last = still;
    s.go({.way = 1}, .2f), last = s.hero.at();
    s.go({.way = 1}, 1.5f, watch);
    check(always && near(s.feet(), -2) && near(slowest, .1f, .004f) && near(fastest, .1f, .004f), "sobe a rampa na mesma velocidade, sem largar o chão");
    s.go({.way = 1}, 2);
    check(near(s.feet(), -2) && s.hero.at().x < 11.1f && s.hero.grounded(), "na rampa íngreme demais, para");
    always = true, slowest = 99, fastest = 0;
    s.go({.way = -1}, 2.5f, [&] { always &= s.hero.grounded(); });
    check(always && near(s.feet(), 0) && s.hero.at().x < 0, "e desce a outra colado nela, sem sair voando");

    Stage step({-2, -.8f});
    step.block(-9, 0, 9, 1), step.block(0, -.08f, 9, 0);
    step.go({.way = 1}, 1);
    check(near(step.feet(), -.08f) && step.hero.at().x > 2, "um degrau baixo se sobe andando");

    Stage trap({0, -3});
    trap.block(-3, 0, -.25f, 2), trap.block(.25f, 0, 3, 2);
    trap.go({}, 2);
    check(trap.hero.grounded(), "entalado num vão mais estreito que ele, está no chão");
    trap.go({.way = 1, .jump = true}, 1);
    check(trap.hero.at().x > .5f, "e sai pulando");
}

static void jumps() {
    const auto arena = [] { auto s = std::make_unique<Stage>(Vec2{0, -.8f}); s->block(-20, 0, 2, 1); s->go({}, .1f); return s; };
    const auto height = [&](float hold, float jump) {
        const auto s = arena();
        s->hero.skills.jump = jump;
        float top = 0;
        s->go({.jump = true}, hold, [&] { top = std::min(top, s->feet()); }), s->go({}, 2, [&] { top = std::min(top, s->feet()); });
        return -top;
    };
    check(near(height(1, 2.2f), 2.2f, .02f) && near(height(1, 4), 4, .02f), "o pulo tem a altura pedida");
    check(height(.1f, 2.2f) < 1.5f && height(.1f, 2.2f) > .4f, "soltando o botão, sobe menos");
    auto s = arena();
    int leaves = 0;
    bool was = true;
    s->go({.jump = true}, 4, [&] { leaves += was && !s->hero.grounded(), was = s->hero.grounded(); });
    check(leaves == 1, "botão seguro pula uma vez só");

    const auto edge = [&](float wait) {                     // anda até cair da beira, espera e pula
        auto e = arena();
        while (e->hero.grounded()) e->go({.way = 1}, 1 / 60.f);
        e->go({.way = 1}, wait);
        const float from = e->feet();
        e->go({.way = 1, .jump = true}, .1f);
        return e->feet() < from;
    };
    check(edge(.03f) && !edge(.15f), "ainda pula logo depois da beira, e só logo depois");
    const auto soon = [&](float before) {                   // aperta o botão ainda caindo
        auto e = arena();
        e->hero.at({0, -4});
        while (e->feet() < -before * 7.5f) e->go({}, 1 / 60.f);
        e->go({.jump = true}, .05f), e->go({.jump = true}, before + .1f);
        return e->feet() < -.1f;
    };
    check(soon(.08f) && !soon(.3f), "o botão apertado pouco antes do chão vale quando ele chega");

    s = arena(), s->block(-5, -2.5f, 5, -2);                // teto a 40 cm da cabeça
    float top = 0;
    int air = 0;
    s->go({.jump = true}, 1, [&] { top = std::min(top, s->feet()), air += !s->hero.grounded(); });
    check(near(top, -.4f, .02f) && air < 30, "bate no teto e volta logo");

    s = arena(), s->hero.skills.fall = 5, s->hero.at({0, -9}), s->go({}, 1);
    check(near(s->hero.speed(), {0, 5}, .001f), "a queda tem teto");
    s->hero.at({10, 0}), s->hero.skills.fall = 60, s->block(5, 30, 15, 30.05f), s->go({}, 4);
    check(s->hero.grounded() && near(s->feet(), 30), "e nem na maior queda atravessa chão fino");
    s->hero.speed({3, -8}), s->go({.way = .5f}, .1f);
    check(!s->hero.grounded() && near(s->hero.speed(), {3, -8 + .981f}, .01f), "uma mola ou um pulo no ar se fazem dizendo a velocidade");
}

static void dashes() {
    for (const float high : {.8f, 3.f}) for (const float way : {-1.f, 0.f, 1.f}) {
        Stage s({0, -high});
        s.block(-20, 0, 20, 1), s.go({}, high < 1 ? .1f : 0);
        const Vec2 from = s.hero.at();
        s.hero.dash({12, 0}, .2f);
        int lasts = 0;
        for (int i = 0; i < 30 && s.hero.dashing(); i++) s.go({.way = way}, 1 / 60.f), lasts++;
        check(lasts == 12 && near(s.hero.at(), {from.x + 2.4f, from.y}, .01f), "o arranco dura o que se pede, no chão e no ar, para qualquer lado que se ande: " + std::to_string(s.hero.at().x));
        s.go({.way = way}, 1);
        check(s.hero.grounded() && near(s.hero.speed(), {way * 6, 0}, .01f), "e depois ele volta a obedecer");
    }
    Stage s({0, -.8f});
    s.block(-20, 0, 20, 1), s.block(2, -4, 3, 0), s.go({}, .1f);
    s.hero.dash({12, 0}, 1), s.go({}, .3f);
    check(!s.hero.dashing() && near(s.hero.at().x, 1.7f, .02f), "a parede o acaba");
    s.hero.at({-5, -.8f}), s.go({}, .1f), s.hero.dash({12, 0}, 1), s.go({.jump = true}, 1 / 60.f);
    const float up = s.hero.speed().y;
    s.go({.jump = true}, .1f);
    check(!s.hero.dashing() && up < -6 && s.hero.speed().y > up, "o pulo também, e o peso volta");
    for (const float from : {-.8f, -1.2f}) for (const float aside : {0.f, 8.f}) {  // teto baixo, do chão e do ar, para cima e na diagonal
        Stage low({0, from});
        low.block(-20, 0, 20, 1), low.block(-20, -3, 20, -2.3f);
        if (from > -1) low.go({}, .1f);
        low.hero.dash({aside, -12}, 1), low.go({}, .15f);
        const bool over = !low.hero.dashing();
        low.go({}, .6f);
        check(over && low.hero.grounded() && near(low.hero.speed(), {}, .01f), "o teto também, e ele cai: " + std::to_string(from) + " " + std::to_string(aside));
    }
    Stage tunnel({0, -.8f});
    tunnel.block(-20, 0, 20, 1), tunnel.block(-20, -3, 20, -1.6f), tunnel.go({}, .1f), tunnel.hero.dash({12, 0}, .5f), tunnel.go({}, .5f);
    check(near(tunnel.hero.at().x, 6, .01f), "o teto em que só roça não");
    Stage wedge({0, -.8f});
    wedge.block(-20, 0, 20, 1), wedge.block(-20, -4, 20, -2), wedge.w.add(Shape2D::ramp({6, 3}), {.at = {{4, -1.5f}}}), wedge.go({}, .1f);
    wedge.hero.dash({12, 0}, 2), wedge.go({}, .5f);
    check(!wedge.hero.dashing(), "nem dura preso entre a rampa e o teto");

    for (const float aside : {0.f, 8.f}) {                  // para baixo, ao chegar no chão
        Stage dive({0, -4});
        dive.block(-20, 0, 20, 1), dive.hero.dash({aside, 12}, 1), dive.go({}, .4f);
        const bool over = !dive.hero.dashing() && dive.hero.grounded();
        dive.go({.way = -1}, .4f);
        check(over && near(dive.hero.speed(), {-6, 0}, .01f), "o chão em que ele bate também o acaba: " + std::to_string(aside));
    }
    for (const float high : {.8f, 1.5f}) {                  // contra rampa: a que se sobe, e a íngreme
        Stage hill({0, -high});
        hill.block(-20, 0, 20, 1), hill.w.add(Shape2D::ramp({8, 4}), {.at = {{6, -2}}}), hill.block(10, -4, 20, 0);
        if (high < 1) hill.go({}, .1f);
        hill.hero.dash({12, 0}, .5f);
        int lasts = 0;
        for (; lasts < 60 && hill.hero.dashing(); lasts++) hill.go({}, 1 / 60.f);
        check(lasts == 30 && hill.hero.at().x > 5 && hill.hero.grounded(), "pela rampa que se sobe ele vai, até o tempo acabar: " + std::to_string(hill.hero.at().x));
        Stage steep({0, -high});
        steep.block(-20, 0, 20, 1), steep.w.add(Shape2D::ramp({2, 4}), {.at = {{3, -2}}});
        if (high < 1) steep.go({}, .1f);
        steep.hero.dash({12, 0}, 1), steep.go({}, .3f);
        const bool over = !steep.hero.dashing();
        float top = 9;
        steep.go({}, 3, [&] { top = std::min(top, steep.feet()); });
        check(over && top > -high - .5f && steep.hero.grounded() && near(steep.feet(), 0), "a íngreme o acaba, e não o joga para cima: " + std::to_string(top));
    }
    Stage rocket({0, -.8f});
    rocket.block(-20, 0, 20, 1), rocket.go({}, .1f), rocket.hero.dash({0, -12}, .2f);
    float top = 9;
    rocket.go({}, 1.5f, [&] { top = std::min(top, rocket.feet()); });
    check(near(top, -2.4f, .01f) && rocket.hero.grounded(), "para cima, sobe o que se pediu e cai: " + std::to_string(top));
    Stage climb({0, -.8f});
    climb.block(-20, 0, 20, 1), climb.block(1, -20, 2, 0), climb.go({}, .1f), climb.hero.dash({9, -9}, .5f), top = 9;
    climb.go({}, 1.5f, [&] { top = std::min(top, climb.feet()); });
    check(top > -1.5f && climb.hero.grounded(), "na parede, a subida que sobrava acaba junto: " + std::to_string(top));
    s.hero.dash({NAN, 0}, 1), s.hero.dash({9, 0}, NAN), s.hero.dash({9, 0}, -1);
    check(!s.hero.dashing(), "arranco que não é número não começa");
}

static void platforms() {
    Stage s({0, -.8f});
    s.block(-9, 0, 9, 1);
    const Body deck = s.block(-2, -1.6f, 2, -1.4f, {.one_way = true});
    s.go({}, .1f);
    s.go({.jump = true}, 1.5f);
    check(s.hero.ground() == deck && near(s.feet(), -1.6f), "pula por baixo da plataforma e fica em cima dela");
    s.go({.drop = true}, 1 / 60.f);
    check(!s.hero.grounded(), "desce quando pede");
    s.go({}, 1);
    check(near(s.feet(), 0) && s.hero.ground() != deck, "e passa através dela até o chão");
    s.go({.drop = true}, .5f);
    check(s.hero.grounded() && near(s.feet(), 0), "pedir para descer no chão inteiro não faz nada");
    s.hero.at({-5, -1.3f});
    float y = 0;
    s.hero.speed({6, -4}), s.go({.way = 1}, .4f, [&] { y = s.hero.at().x; });
    check(y > -3, "de lado, também passa por ela");

    Stage low({0, -3.2f});                                   // duas plataformas perto uma da outra: descer de uma para na outra
    const Body first = low.block(-2, -2.4f, 2, -2.3f, {.one_way = true}), second = low.block(-2, -2, 2, -1.9f, {.one_way = true});
    low.go({}, .5f);
    const bool on = low.hero.ground() == first;
    low.go({.drop = true}, 1 / 60.f), low.go({}, .5f);
    check(on && low.hero.ground() == second, "e para na que está logo embaixo");

    Stage hill({-1, -2.5f});                                // 48 graus, de um lado só
    hill.block(-20, 0, 20, 1), hill.w.add(Shape2D::ramp({4, 4.4424f}), {.at = {{0, -2.2212f}}, .one_way = true});
    hill.go({}, .5f);
    const float from = hill.feet();
    hill.go({.way = 1}, .2f);
    check(from < -.9f && hill.hero.grounded() && hill.feet() < from - .5f, "a rampa de um lado só o segura até o mesmo ângulo da inteira: " + std::to_string(from));

    Stage ride({0, -1.8f});
    const Body lift = ride.block(-1, -1, 1, -.8f, {.motion = Motion::Driven});
    ride.go({}, .2f);
    bool always = true;
    float off = 0;
    for (int i = 1; i <= 240; i++) {
        const float a = float(i) / 60;
        ride.w.drive(lift, {{a * 2, -.9f - 2 * std::sin(a * 3)}}), ride.w.step(), ride.hero.step({});
        always &= ride.hero.ground() == lift, off = std::max(off, std::fabs(ride.hero.at().x - a * 2));
    }
    check(always && off < .01f, "a plataforma que anda, sobe e desce leva quem está nela");
    for (int i = 0; i < 20; i++) ride.w.drive(lift, {{8, ride.w.place(lift).at.y - .1f}}), ride.w.step(), ride.hero.step({.jump = i >= 10});
    check(ride.hero.speed().y < -8, "quem pula de um elevador subindo leva a velocidade dele");

    Stage gate({0, -.8f});
    gate.block(-9, 0, 9, 1);
    const Body ram = gate.block(-3, -2, -2, 0, {.motion = Motion::Driven});
    for (int i = 1; i <= 120; i++) gate.w.drive(ram, {{-2.5f + float(i) / 30, -1}}), gate.w.step(), gate.hero.step({});
    check(near(gate.hero.at().x, 2.3f, .03f) && gate.hero.grounded(), "a parede que anda empurra o personagem");
    gate.w.remove(ram), gate.go({}, .1f);
    check(gate.hero.grounded() && gate.w.size() == 2, "e tirar um corpo que ele tocava não atrapalha");
}

static void drops() {
    std::string caught;
    for (const float way : {-1.f, 0.f, 1.f}) for (int i = 0; i < 40; i++) {  // de cada lugar em volta da emenda de duas plataformas
        Stage s({-way * 2.5f + float(i) * .04f - .8f, -4.2f});
        s.block(-20, 0, 20, 1);
        s.block(-8, -3, 0, -2.8f, {.one_way = true}), s.block(0, -3, 8, -2.8f, {.one_way = true});
        s.go({}, .3f), s.go({.way = way}, .4f);
        const bool on = near(s.feet(), -3) && near(std::fabs(s.hero.speed().x), way ? 6.f : 0, .01f);
        float highest = 9, last = s.feet();
        s.go({.way = way, .drop = true}, 1 / 60.f), s.go({.way = way}, .9f, [&] { highest = std::min(highest, s.feet() - last), last = s.feet(); });
        if (!on || highest < -.001f || !near(s.feet(), 0)) caught += " " + std::to_string(int(way)) + "/" + std::to_string(i);
    }
    check(caught.empty(), "desce andando e parado, também na emenda; ficou preso em (lado/lugar)" + caught), caught.clear();
    for (int i = 0; i < 30; i++) {                          // desce já na beira, e a quina não o segura
        Stage s({float(i) * .05f, -3.8f});
        s.block(-20, 0, 20, 1), s.block(-3, -3, 4, -2.8f, {.one_way = true});
        s.go({}, .1f), s.go({.way = 1}, .4f);
        const float from = s.hero.at().x;
        s.go({.way = 1, .drop = true}, 1 / 60.f);
        bool back = false;
        s.go({.way = 1}, .5f, [&] { back |= s.hero.grounded() && s.feet() < -.1f; });
        if (back) caught += " " + std::to_string(from);
    }
    check(caught.empty(), "perto da beira, nem a quina o devolve; devolveu em" + caught);
    for (const float turn : {-30.f, 30.f}) for (const float way : {-1.f, 0.f, 1.f}) {
        Stage s({0, -6.2f});
        s.block(-20, 0, 20, 1), s.w.add(Shape2D::box({10, .2f}), {.at = {{0, -5}, turn}, .one_way = true});
        s.go({}, .3f), s.go({.way = way}, .2f);
        const bool on = s.hero.grounded();
        s.go({.way = way, .drop = true}, 1 / 60.f);
        bool back = false;
        s.go({.way = way}, .4f, [&] { back |= s.hero.grounded() && s.feet() < -.1f; });
        check(on && !back, "da inclinada também, subindo ou descendo nela: " + std::to_string(turn) + " " + std::to_string(way));
    }
    Stage keen({0, -3.2f});                                  // quem sobe quase tudo também para na que está 20 cm abaixo
    keen.hero.skills.steep = 89;
    const Body upper = keen.block(-2, -2.4f, 2, -2.35f, {.one_way = true}), under = keen.block(-2, -2.2f, 2, -2.15f, {.one_way = true});
    keen.go({}, .2f);
    const bool stood = keen.hero.ground() == upper;
    keen.go({.drop = true}, 1 / 60.f), keen.go({}, .5f);
    check(stood && keen.hero.ground() == under, "com steep perto de 90, a plataforma logo abaixo ainda segura");
    Stage s({0, -10.8f});                                    // e da que desce com ele
    const Body lift = s.block(-2, -10, 2, -9.8f, {.motion = Motion::Driven, .one_way = true});
    s.go({}, .2f);
    const auto sink = [&](const Intent& wants) { s.w.drive(lift, {{0, s.w.place(lift).at.y + .05f}}), s.w.step(), s.hero.step(wants); };
    for (int i = 0; i < 20; i++) sink({});
    const bool on = s.hero.ground() == lift;
    sink({.drop = true});
    bool back = false;
    for (int i = 0; i < 40; i++) sink({}), back |= s.hero.grounded();
    check(on && !back, "da que desce também");
}

static void carries() {
    Stage s({0, -.9f});
    const Body bar = s.w.add(Shape2D::box({6, .2f}), {.motion = Motion::Driven});
    s.go({}, .2f);
    bool always = s.hero.ground() == bar;
    float off = 0;
    for (int i = 1; i <= 240; i++) s.w.drive(bar, {{0, 0}, 40 * std::sin(float(i) / 20)}), s.w.step(), s.hero.step({}), always &= s.hero.ground() == bar, off = std::max(off, std::fabs(s.hero.at().x));
    check(always && off < .25f, "a gangorra que gira sob os pés não o arremessa: " + std::to_string(off));
    s.w.place(bar, {}), s.hero.at({0, -.9f}), s.go({}, .2f);
    for (int i = 1; i <= 5; i++) s.w.drive(bar, {{0, 0}, float(i) * 4}), s.w.step(), s.hero.step({.jump = i == 5});
    check(!s.hero.grounded() && std::fabs(s.hero.speed().x) < 1, "nem no pulo: " + std::to_string(s.hero.speed().x));

    // A bola que rola a 1 m/s tem o topo a 2 m/s, e é o topo que o leva.
    Stage r({0, -2.8f});
    r.block(-20, 0, 20, 1, {.friction = 1});
    const Body ball = r.w.add(Shape2D::ball(1), {.at = {{0, -1}}, .motion = Motion::Driven});
    r.go({}, .2f);
    const auto roll = [&](int i, bool jump) { r.w.drive(ball, {{float(i) / 60, -1}, float(i) / 60 * 57.29578f}), r.w.step(), r.hero.step({.jump = jump}); };
    for (int i = 1; i <= 6; i++) roll(i, false);
    check(r.hero.ground() == ball && near(r.hero.at().x, .2f, .03f), "a bola que rola leva pelo topo: " + std::to_string(r.hero.at().x));
    roll(7, true);
    check(!r.hero.grounded() && near(r.hero.speed().x, 2, .3f), "e o pulo sai com a velocidade do topo: " + std::to_string(r.hero.speed().x));
}

static void shoves() {
    Stage s({0, -.8f});
    s.block(-9, 0, 30, 1);
    const Body crate = s.block(1, -.8f, 1.8f, 0, {.motion = Motion::Free}), rock = s.block(20, -2, 22, 0, {.motion = Motion::Free, .mass = 5000});
    s.go({.way = 1}, 2);
    const float went = s.w.place(crate).at.x;
    check(went > 3 && near(s.hero.at().x, went - .7f, .05f) && near(s.w.place(crate).turn, 0, 1) && s.hero.grounded(), "empurra a caixa, e anda junto com ela");
    s.hero.skills.strength = 0, s.go({}, 2);
    const float rests = s.w.place(crate).at.x;
    s.go({.way = 1}, 2);
    check(near(s.w.place(crate).at.x, rests, .01f) && near(s.hero.at().x, rests - .7f, .02f), "sem força, não empurra");
    s.hero.skills.strength = 600, s.hero.at({18, -.8f}), s.go({.way = 1}, 2);
    check(near(s.w.place(rock).at.x, 21, .01f) && s.hero.at().x < 19.8f, "a pedra pesada não sai do lugar");

    const Body ball = s.w.add(Shape2D::ball(.2f), {.at = {{5, -6}}, .motion = Motion::Free, .bounce = .5f});
    const Body door = s.w.add(Crate, {.at = {{10, -.8f}}, .sensor = true});
    s.hero.at({5.05f, -.8f});
    bool hit = false, entered = false;
    s.go({}, 2, [&] { hit |= told(s.w, s.hero.body(), ball, true, false); });
    check(hit && near(s.hero.at(), {5.05f, -.8f}, .02f), "os soltos batem nele, e ele sabe quem foi");
    s.go({.way = 1}, 1.2f, [&] { entered |= told(s.w, door, s.hero.body(), true, true); });
    check(entered, "e o sensor vê quando ele entra");

    Stage ghosts({0, -.8f});
    ghosts.block(-9, 0, 9, 1, {.group = 1}), ghosts.block(2, -2, 3, 0, {.group = 2});
    Character2D ghost(ghosts.w, {0, -.8f}, .3f, 1.6f, 5, 1 << 1);
    for (int i = 0; i < 90; i++) ghosts.w.step(), ghosts.hero.step({.way = 1}), ghost.step({.way = 1});
    check(ghost.at().x > 5 && near(ghost.at().y, -.8f) && near(ghosts.hero.at().x, 1.7f, .02f), "os grupos valem para o personagem: um passa pela parede, o outro para");
    ghost.step({.way = NAN}), ghost.step({}, 0), ghost.step({}, NAN), ghost.speed({NAN, 0}), ghost.at({0, NAN});
    check(std::isfinite(ghost.at().x) && near(ghost.at().y, -.8f), "o que não é número não o leva");
}

static void tiles() {
    World2D w;
    const TileMap m = level();
    const auto all = add_solids(w, m, 32, {100, 50}, {.friction = .9f, .group = 3});  // azulejo de 16 pontos: meio metro
    check(all.size() == m.solid_blocks().size() && w.size() == all.size(), "cada retângulo do mapa é um corpo");
    bool same = true;
    for (int y = -14; y < 4; y++) for (int x = -22; x < 63; x++)
        same &= m.solid(x, y) == !w.touching(Shape2D::ball(.1f), {{100 + (float(x) + .5f) / 2, 50 + (float(y) + .5f) / 2}}, 1 << 3).empty();
    check(same, "onde o mapa é sólido há corpo, na escala e no lugar pedidos, e onde não é, não há");
    refuses<std::invalid_argument>([&] { add_solids(w, m, 0); }, "escala zero");
    const size_t before = w.size();                         // o primeiro retângulo cabe, e o azulejo sozinho é pequeno demais
    TileMap tiny;
    tiny.tiles.columns = 64, tiny.terrains["terra"] = {.name = "Terra", .rule = Terrain::Sides, .first = 0, .solid = true}, tiny.layers["chao"];
    tiny.paint_terrain("chao", {0, 0, 30, 30}, "terra"), tiny.paint_terrain("chao", {40, 40, 40, 40}, "terra");
    refuses<std::invalid_argument>([&] { add_solids(w, tiny, 16000); }, "azulejo de um milímetro");
    check(w.size() == before, "e o que já tinha entrado sai");
}

static void scripts() {
    World2D w;
    const Body crate = w.add(Crate, {.at = {{3, -2}, 90}, .motion = Motion::Free}), floor = w.add(Shape2D::box({20, 1}), {.at = {{0, .5f}}});
    std::string said;
    auto list = script_functions(w);
    list.push_back({"dizer", "", {{"recado", ""}}, "", [&](const Arguments& with) { said += with.at("recado").write() + " "; return ScriptReply{}; }});
    const auto script = lua_script(list);
    check(script->load("function bateu(c)\n corpo_empurrar(c, {200, 0})\n dizer(corpo_velocidade(c))\n dizer(corpo_em(c))\n dizer(raio({5, -9}, {0, 20}))\n dizer(raio({5, -9}, {0, 2}) == nil)\nend\nfunction erra()\n corpo_em(99)\nend", "caixa.lua"), "o script carrega");
    check(script->send("bateu", {double(crate.id)}) && said == "[2, 0] [3, -2, 90] [" + std::to_string(floor.id) + ", 5, 0, 9] true ", "o script empurra, lê e pergunta: " + said);
    check(!script->send("erra") && script->error()->line == 9 && script->error()->what.find("não há corpo 99") != std::string::npos, "e corpo que não há é erro, com a linha");
}

// Um percurso gravado, com tudo junto: mapa, rampa, plataformas, elevador, caixas e uma chuva de bolas. O número junta o caminho inteiro.
static uint64_t journey() {
    World2D w;
    add_solids(w, level(), 16);
    w.add(Shape2D::ramp({4, 2}), {.at = {{10, -1}}}), w.add(Shape2D::box({4, .25f}), {.at = {{34, -2}, 10}, .one_way = true}), w.add(Shape2D::convex(std::vector<Vec2>{{-2, .5f}, {2, .5f}, {1, -.5f}, {-1, -.5f}}), {.at = {{44, -.5f}}});
    const Body lift = w.add(Shape2D::box({2, .25f}), {.at = {{22, -1}}, .motion = Motion::Driven});
    std::vector<Body> loose;
    for (int i = 0; i < 90; i++) loose.push_back(w.add(i % 3 ? i % 2 ? Shape2D::box({.6f, .4f}) : Shape2D::capsule(.15f, .7f) : Shape2D::ball(.25f), {.at = {{float(i % 15) * 3.3f - 8, -6 - float(i / 15) * 1.1f}, float(i * 37)}, .motion = Motion::Free, .bounce = .3f}));
    Character2D hero(w, {0, -2});
    uint64_t sum = 14695981039346656037u;
    const auto note = [&](float v) { uint32_t bits; memcpy(&bits, &v, 4), sum = (sum ^ bits) * 1099511628211u; };
    for (int i = 0; i < 1500; i++) {
        w.drive(lift, {{22, -1 - 3 * std::fabs(float(i % 240 - 120)) / 120}}), w.step();
        hero.step({.way = i % 700 < 560 ? 1.f : -1.f, .jump = i % 90 < 25, .drop = i % 200 == 0});
        note(hero.at().x), note(hero.at().y), note(hero.speed().x), note(hero.speed().y), note(float(w.touches().size()));
    }
    for (const Body b : loose) note(w.place(b).at.x), note(w.place(b).at.y), note(w.place(b).turn);
    return sum;
}

int main() {
    falls(), slopes(), groups(), moves(), one_way(), notices(), asks(), numbers();
    walks(), climbs(), jumps(), dashes(), platforms(), drops(), carries(), shoves(), tiles(), scripts();
    const uint64_t one = journey();
    check(one == journey(), "o mesmo percurso termina igual, até a última casa");
    check(one == 0xb32c236d95d278b9u, "e em qualquer compilação: o número muda ao trocar a versão do Box2D ou o jeito do personagem, e aí se escreve o novo");
    printf("%d conferências, %d com erro; o percurso deu %016llx\n", done, errors, static_cast<unsigned long long>(one));
    return errors != 0;
}
