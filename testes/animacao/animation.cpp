// SPDX-License-Identifier: MIT
// A conta da animação, só com números: uma perna de três ossos feita aqui, dois movimentos, a mistura conferida contra a conta feita à mão
// e o pé conferido contra um chão inclinado.
#include <chrono>
#include <cstdio>
#include <cstring>

#include "atelie/animation.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool near(float a, float b, float by = 1e-5f) { return std::fabs(a - b) <= by; }
static bool near(Vec3 a, Vec3 b, float by = 1e-5f) { return length(a - b) <= by; }
static std::string said(Vec3 v) { char t[80]; snprintf(t, sizeof t, "%.5f %.5f %.5f", double(v.x), double(v.y), double(v.z)); return t; }
static constexpr double Degree = 3.14159265358979323846 / 180;
static constexpr float Upper = .45f, Lower = .45f, Sole = .1f;  // coxa, canela e do osso do pé até a sola, em metros
static Quat about_x(double degrees) { return {float(std::sin(degrees * Degree / 2)), 0, 0, float(std::cos(degrees * Degree / 2))}; }
// Uma barra que pende de um ponto e gira em volta de x: onde fica a ponta, pela conta da escola.
static Vec3 hanging(Vec3 from, double length, double degrees) { return from + Vec3{0, float(length * std::sin(degrees * Degree)), float(-length * std::cos(degrees * Degree))}; }

// A perna: a coxa pendurada a um metro do chão, a canela e o pé. Reta, a sola encosta no chão.
static Skeleton leg() {
    Skeleton s;
    s.bones = {{"coxa", -1, {.at = {0, 0, 1}}}, {"canela", 0, {.at = {0, 0, -Upper}}}, {"pe", 1, {.at = {0, 0, -Lower}}}};
    s.joints = {{0, {.at = {0, 0, -1}}}, {1, {.at = {0, 0, -1 + Upper}}}, {2, {.at = {0, 0, -1 + Upper + Lower}}}};
    return s;
}
static void put(std::vector<float>& to, Quat q) { to.insert(to.end(), {q.x, q.y, q.z, q.w}); }
static Track turning(int bone, Step step, std::vector<float> times, const std::vector<double>& degrees) {
    Track t{.bone = bone, .what = Track::Turn, .step = step, .times = std::move(times)};
    for (const double d : degrees) put(t.values, about_x(d));
    return t;
}
// Os dois movimentos: um levanta a coxa de 0 a 60 graus em um segundo; o outro fica com ela 30 graus para trás e o corpo 20 cm mais alto.
static Clip lift() { return {"levanta", 1, {turning(0, Step::Line, {0, 1}, {0, 60})}}; }
static Clip back() { return {"recua", 1, {turning(0, Step::Line, {0, 1}, {-30, -30}), {.bone = 0, .what = Track::Place, .times = {0, 1}, .values = {0, 0, 1.2f, 0, 0, 1.2f}}}}; }
static Clip up() { return {"no alto", 1, {turning(0, Step::Line, {0}, {60})}}; }
static Vec3 foot(const Skeleton& s, const Pose& p) { return place(s, p)[2].at; }
static Vec3 foot_at(double thigh_degrees, float hip = 1) { return hanging({0, 0, hip}, Upper + Lower, thigh_degrees); }  // com a perna reta

static void plays() {
    const Skeleton s = leg();
    const Clip a = lift();
    Pose p = s.rest();
    check(near(foot(s, p), {0, 0, Sole}), "parada, a perna pende reta: " + said(foot(s, p)));
    sample(a, .25f, true, p);
    check(near(foot(s, p), foot_at(15)), "a um quarto do caminho, a coxa girou 15 dos 60 graus: " + said(foot(s, p)));
    sample(a, 1.25f, true, p);
    check(near(foot(s, p), foot_at(15)), "em laço, 1,25 s é o mesmo que 0,25 s");
    sample(a, -.75f, true, p);
    check(near(foot(s, p), foot_at(15)), "e o tempo para trás também dá a volta");
    sample(a, 1.25f, false, p);
    check(near(foot(s, p), foot_at(60)), "sem laço, para no fim");
    sample(a, -3, false, p);
    check(near(foot(s, p), foot_at(0)), "e antes do começo fica no começo");

    // Em degrau: a canela dobra de uma vez aos 0,5 s. Dobrada 90 graus para trás, o pé fica na altura do joelho.
    const Clip jump{"degrau", 1, {turning(1, Step::Hold, {0, .5f, 1}, {0, -90, 0})}};
    p = s.rest(), sample(jump, .49f, true, p);
    check(near(foot(s, p), {0, 0, Sole}), "em degrau, antes da marca nada muda");
    sample(jump, .5f, true, p);
    check(near(foot(s, p), {0, -Lower, 1 - Upper}), "e na marca muda de uma vez: " + said(foot(s, p)));

    // Em curva: de 1 m a 2 m em dois segundos, saindo a 1 m/s e chegando parado. No meio: 0,5·1 + 0,125·2·1 + 0,5·2 − 0,125·2·0 = 1,75.
    const Clip curve{"curva", 2, {{.bone = 0, .what = Track::Place, .step = Step::Curve, .times = {0, 2}, .values = {0, 0, 9, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 2, 0, 0, 9}}}};
    p = s.rest(), sample(curve, 1, false, p);
    check(near(p[0].at, {0, 0, 1.75f}), "a curva passa onde a conta diz: " + said(p[0].at));
    sample(curve, 0, false, p);
    const Vec3 start = p[0].at;
    sample(curve, 2, false, p);
    check(near(start, {0, 0, 1}) && near(p[0].at, {0, 0, 2}), "e nas marcas dá o valor delas");
    sample(curve, .01f, false, p);
    check(near(p[0].at.z, 1.01f, 2e-4f), "sai no rumo que a marca manda: " + said(p[0].at));

    // Movimento estragado não derruba: osso que não existe, lista curta, tempo que não é número.
    const Clip broken{"ruim", 1, {turning(7, Step::Line, {0, 1}, {0, 60}), {.bone = 0, .what = Track::Turn, .times = {0, 1}, .values = {0, 0, 0}}, {.bone = 1, .what = Track::Size, .times = {}, .values = {}}}};
    p = s.rest(), sample(broken, .5f, true, p), sample(a, NAN, true, p);
    check(near(foot(s, p), {0, 0, Sole}), "movimento estragado deixa a pose como estava");

    Mixer m;
    m.play(a).speed = 2;
    m.advance(.375f);
    check(near(foot(s, m.pose(s)), foot_at(45)), "com o dobro da velocidade, 0,375 s valem 0,75 s: " + said(foot(s, m.pose(s))));
    m.advance(.25f);
    check(near(foot(s, m.pose(s)), foot_at(15), 2e-5f), "e o laço dá a volta");
    m.playing[0].loop = false, m.advance(5);
    check(near(foot(s, m.pose(s)), foot_at(60)) && near(m.playing[0].time, 1), "sem laço, para no fim");
    m.playing[0].speed = -1, m.advance(.75f);
    check(near(foot(s, m.pose(s)), foot_at(15)), "velocidade negativa toca de trás para a frente");

    // Sem laço, o movimento que já acabou recomeça quando é tocado de novo. No meio do caminho, segue de onde está.
    Mixer once;
    once.play(a).loop = false;
    once.advance(5), once.play(a);
    check(once.playing.size() == 1 && near(once.playing[0].time, 0) && near(foot(s, once.pose(s)), foot_at(0)), "tocar de novo o movimento sem laço que já acabou recomeça do começo: " + said(foot(s, once.pose(s))));
    once.advance(.25f), once.play(a);
    check(near(once.playing[0].time, .25f) && near(foot(s, once.pose(s)), foot_at(15)), "no meio do caminho, tocar de novo não recomeça");
    once.playing[0].speed = -1, once.advance(5), once.play(a);
    check(near(once.playing[0].time, 1) && near(foot(s, once.pose(s)), foot_at(60)), "de trás para a frente, recomeça do fim");
    once.playing[0].speed = 0, once.play(a);
    check(near(once.playing[0].time, 1), "e parado no fim de propósito, com velocidade zero, fica onde está");
}

static void mixes() {
    const Skeleton s = leg();
    const Clip a = lift(), b = back(), still{"parado", 1, {}};
    Pose high = s.rest(), behind = s.rest();
    sample(a, 1, false, high), sample(b, 0, false, behind);
    // Um quarto de 60 graus e três quartos de −30 graus: −7,5 graus. O corpo: um quarto de 1 m e três quartos de 1,2 m: 1,15 m.
    const Pose mixed = mix(high, behind, .75f);
    check(near(foot(s, mixed), foot_at(-7.5, 1.15f)), "a mistura de dois é a conta feita à mão: " + said(foot(s, mixed)) + ", e era " + said(foot_at(-7.5, 1.15f)));
    check(near(foot(s, mix(high, behind, 0)), foot_at(60)) && near(foot(s, mix(high, behind, 1)), foot_at(-30, 1.2f)), "com zero é um inteiro, e com um é o outro");

    // Três de uma vez, com pesos 1, 1 e 2 que não somam um: (60 − 30 + 2·0) / 4 = 7,5 graus, e (1 + 1,2 + 2·1) / 4 = 1,05 m.
    Mixer m;
    m.playing = {{.clip = &a, .time = 1, .speed = 0, .loop = false}, {.clip = &b, .speed = 0}, {.clip = &still, .weight = 2}};
    check(near(foot(s, m.pose(s)), foot_at(7.5, 1.05f)), "a mistura de três é a média com os pesos: " + said(foot(s, m.pose(s))));
    m.playing[1].weight = 0, m.playing[2].weight = 0;
    check(near(foot(s, m.pose(s)), foot_at(60)), "quem tem peso zero não entra");
    m.playing.clear();
    check(near(foot(s, m.pose(s)), {0, 0, Sole}), "sem nada tocando, fica parado");
}

static void fades() {
    const Skeleton s = leg();
    const Clip a = up(), b = back();
    Mixer m;
    m.play(a, .4f);
    check(m.playing.size() == 1 && near(foot(s, m.pose(s)), foot_at(60)), "o primeiro movimento já entra inteiro");
    m.advance(1), m.play(b, .4f), m.advance(.1f);
    // Um quarto da passagem: três quartos de 60 graus e um quarto de −30: 37,5 graus. O corpo subiu um quarto dos 20 cm.
    check(near(foot(s, m.pose(s)), foot_at(37.5, 1.05f)), "a um quarto da passagem, um quarto do movimento novo: " + said(foot(s, m.pose(s))));
    float last = m.pose(s)[0].at.z, worst = 0;
    for (int i = 0; i < 10; i++) { m.advance(.01f); const float now = m.pose(s)[0].at.z; worst = std::max(worst, std::fabs(now - last - .005f)), last = now; }
    check(worst < 1e-5f && near(foot(s, m.pose(s)), foot_at(15, 1.1f), 1e-4f), "a passagem anda sempre o mesmo tanto, sem tranco");
    m.play(a, .4f), m.advance(.1f);
    check(near(foot(s, m.pose(s)), foot_at(37.5, 1.05f), 1e-4f), "voltar no meio da passagem parte de onde ela estava");
    m.play(b, .4f), m.advance(.5f);
    check(m.playing.size() == 1 && m.playing[0].clip == &b && near(foot(s, m.pose(s)), foot_at(-30, 1.2f)), "acabada a passagem, só fica o movimento novo");
    m.play(a, 0);
    m.advance(.001f);
    check(m.playing.size() == 1 && near(foot(s, m.pose(s)), foot_at(60)), "sem tempo de passagem, troca na hora");
    m.play(b, 0);
    check(near(foot(s, m.pose(s)), foot_at(-30, 1.2f)), "e a pose tirada logo depois, sem esperar o tempo andar, já é só a do movimento novo: " + said(foot(s, m.pose(s))));
    m.play(a, .4f), m.advance(.1f), m.play(a, 0);
    check(near(foot(s, m.pose(s)), foot_at(60)), "também quando o movimento pedido ainda estava entrando: " + said(foot(s, m.pose(s))));
}

static void skins() {
    const Skeleton s = leg();
    Mesh m;
    const auto point = [&](Vec3 p, Pull pull) { Point q{.p = p}; q.n[1] = -127; m.points.push_back(q), m.pulls.push_back(pull); };
    point({0, 0, 0}, {{2}});                                // a sola, só do pé
    point({0, 0, 1 - Upper}, {{0, 1}, {128, 127}});         // o joelho, da coxa e da canela
    point({0, 0, .325f}, {{0, 1}, {51, 204}});              // o meio da canela: um quinto da coxa, quatro da canela
    const Mesh still = posed(m, skin(s, s.rest()));
    check(still.pulls.empty() && near(still.points[0].p, {0, 0, 0}) && near(still.points[2].p, {0, 0, .325f}) && still.points[1].n[1] == -127, "parada, a pele fica onde foi feita");
    Pose p = s.rest();
    p[1].turn = about_x(-90);                               // a canela dobra 90 graus para trás
    const Mesh bent = posed(m, skin(s, p));
    check(near(bent.points[0].p, {0, -Lower - Sole, 1 - Upper}), "a sola vai com o pé: " + said(bent.points[0].p));
    check(near(bent.points[1].p, {0, 0, 1 - Upper}), "o joelho, que é dos dois ossos, não sai do lugar");
    // A coxa deixa o ponto onde está; a canela leva para 22,5 cm atrás do joelho. Um quinto de um e quatro do outro.
    check(near(bent.points[2].p, Vec3{0, 0, .325f} * .2f + Vec3{0, -.225f, 1 - Upper} * .8f), "o ponto de dois ossos fica entre eles, pelos pesos: " + said(bent.points[2].p));
    check(bent.points[0].n[2] == 127 && bent.points[0].n[1] == 0, "o rumo da pele gira com o osso");
    check(near(bent.middle, (bent.points[0].p + Vec3{0, 0, 1 - Upper}) * .5f, .3f) && bent.radius > .2f, "a bola em volta é a da pose nova");

    // Arrumar a malha junta os pontos iguais e troca a ordem deles: os ossos de cada ponto têm de ir junto. Aqui o osso de cada ponto é o x dele.
    Mesh loose;
    for (const float x : {3.f, 1.f, 2.f, 1.f, 2.f, 0.f, 1.f}) loose.points.push_back({.p = {x, 0, x * x}}), loose.pulls.push_back({{uint16_t(x)}});
    loose.pulls[6] = {{9}};                                 // igual ao ponto 3 em tudo, menos em quem o puxa: não pode se juntar a ele
    loose.indices = {5, 4, 0, 3, 2, 0, 6, 4, 0}, loose.levels.push_back({{{0, 0, 9}}});
    finish(loose);
    int right = 0, other = 0;
    for (size_t i = 0; i < std::min(loose.points.size(), loose.pulls.size()); i++) right += loose.pulls[i].joint[0] == uint16_t(loose.points[i].p.x), other += loose.pulls[i].joint[0] == 9 && loose.points[i].p.x == 1;
    check(loose.points.size() == 5 && loose.pulls.size() == 5 && right == 4 && other == 1, "arrumar a malha leva junto os ossos de cada ponto, e só junta os pontos que são puxados igual: " + std::to_string(loose.points.size()) + " pontos, " + std::to_string(right) + " certos");

    // E uma grade com as faces fora de ordem, que arrumar põe em outra: cada ponto leva no osso o lugar em que estava.
    Mesh grid;
    for (int i = 0; i < 25; i++) grid.points.push_back({.p = {float(i % 5), 0, float(i / 5)}}), grid.pulls.push_back({{uint16_t(i)}});
    for (uint32_t k = 0; k < 16; k++) {
        const uint32_t cell = k * 7 % 16, a = cell / 4 * 5 + cell % 4;
        for (const uint32_t v : {a, a + 1, a + 6, a, a + 6, a + 5}) grid.indices.push_back(v);
    }
    grid.levels.push_back({{{0, 0, 96}}});
    finish(grid);
    int kept = 0, moved = 0;
    for (size_t i = 0; i < std::min(grid.points.size(), grid.pulls.size()); i++) kept += grid.pulls[i].joint[0] == uint16_t(grid.points[i].p.x + grid.points[i].p.z * 5), moved += size_t(grid.pulls[i].joint[0]) != i;
    check(grid.points.size() == 25 && grid.pulls.size() == 25 && kept == 25 && moved > 0, "e quando arrumar troca as faces de ordem, os ossos seguem os pontos: " + std::to_string(kept) + " de 25 certos, " + std::to_string(moved) + " mudaram de lugar");

    const uint16_t which[5] = {3, 9, 4, 7, 5};
    const float share[5] = {.1f, .5f, .05f, .2f, .15f};
    const Pull q = pull(which, share, 5);
    check(q.joint[0] == 9 && q.joint[1] == 7 && q.joint[2] == 5 && q.joint[3] == 3 && q.share[0] + q.share[1] + q.share[2] + q.share[3] == 255 && q.share[0] > q.share[1] && q.share[3] > 20, "dos cinco ossos ficam os quatro que mais puxam, e os pesos somam 255");
    const float none[2] = {0, 0};
    check(pull(which, none, 2).joint[0] == 3 && pull(which, none, 2).share[0] == 255, "ponto que ninguém puxa fica com o primeiro osso");
}

static void reaches() {
    const Skeleton s = leg();
    const Leg l{0, 1, 2, Sole};
    Pose p = s.rest();
    // Da perna reta até 30 cm à frente e 40 cm do chão. Triângulo de lados iguais: o joelho fica no meio do caminho, 30 cm para o lado. Conta feita à mão.
    const Vec3 goal{0, -.3f, .4f};
    check(reach(s, p, l, goal), "alcança o que está perto");
    auto at = place(s, p);
    check(near(at[2].at, goal), "o pé chega ao alvo: " + said(at[2].at));
    check(near(length(at[1].at - at[0].at), Upper) && near(length(at[2].at - at[1].at), Lower), "os ossos não esticam");
    check(near(at[1].at, {0, -.418328f, .834164f}, 2e-5f), "o joelho dobra para a frente, onde a conta diz: " + said(at[1].at));
    // Outro alvo, para o lado: o joelho continua do mesmo lado da perna.
    const Vec3 aside{.25f, -.1f, .5f};
    check(reach(s, p, l, aside), "alcança para o lado");
    at = place(s, p);
    const Vec3 line = normalize(aside - at[0].at), out = at[1].at - at[0].at - line * dot(at[1].at - at[0].at, line);
    check(near(at[2].at, aside) && near(length(at[1].at - at[0].at), Upper) && out.y < -.1f, "e o joelho segue para a frente: " + said(at[1].at));
    const Leg backwards{0, 1, 2, Sole, {0, 1, 0}};
    p = s.rest();
    check(reach(s, p, backwards, goal) && near(place(s, p)[2].at, goal) && place(s, p)[1].at.y > 0, "com a perna reta, o joelho vai para o lado que se disse");
    p = s.rest();
    check(!reach(s, p, l, {0, -3, -3}), "o que está longe demais não se alcança");
    at = place(s, p);
    check(near(at[2].at, at[0].at + normalize(Vec3{0, -3, -4}) * (Upper + Lower), 1e-3f), "mas a perna estica na direção certa: " + said(at[2].at));
    p = s.rest();
    check(!reach(s, p, {0, 2, 1}, goal) && !reach(s, p, {0, 1, 9}, goal) && near(foot(s, p), {0, 0, Sole}), "perna que não é coxa, canela e pé nessa ordem é recusada");
}

// Duas pernas num quadril, para o chão inclinado: uma fica mais alta que a outra.
static Skeleton two_legs() {
    Skeleton s;
    s.bones = {{"quadril", -1, {.at = {0, 0, 1}}}};
    for (const float x : {-.15f, .15f}) {
        const int first = int(s.bones.size());
        s.bones.push_back({"coxa", 0, {.at = {x, 0, 0}}}), s.bones.push_back({"canela", first, {.at = {0, 0, -Upper}}}), s.bones.push_back({"pe", first + 1, {.at = {0, 0, -Lower}}});
    }
    return s;
}
static void plants() {
    const Skeleton s = two_legs();
    const std::vector<Leg> legs = {{1, 2, 3, Sole}, {4, 5, 6, Sole}};
    // Um plano: sobe 35 cm por metro em x e desce 10 cm por metro em y.
    const float rise_x = .35f, rise_y = -.1f, base = .3f;
    const Vec3 up = normalize(Vec3{-rise_x, -rise_y, 1});
    const auto height = [&](float x, float y) { return base + rise_x * x + rise_y * y; };
    const Ground slope = [&](float x, float y) { return Floor{height(x, y), up}; };
    const Rigid here{axis_angle({0, 0, 1}, float(40 * Degree)), {2, -1, .5f}};  // o personagem virado 40 graus, num lugar qualquer

    Pose p = s.rest();
    // À mão: cada osso do pé está 10 cm acima do chão do personagem. Tem de ficar a 10 cm do plano, medidos na perpendicular dele.
    float moves[2];
    for (int i = 0; i < 2; i++) { const Vec3 w = here.apply({i ? .15f : -.15f, 0, Sole}); moves[i] = height(w.x, w.y) + Sole / up.z - w.z; }
    const float moved = plant(s, p, legs, here, slope, 2);
    check(near(moved, std::min(moves[0], moves[1])), "o corpo vai até onde o pé mais baixo precisa: " + std::to_string(moved) + ", e era " + std::to_string(std::min(moves[0], moves[1])));
    const auto at = place(s, p);
    check(near(at[0].at, {0, 0, 1 + moved}), "e é o corpo inteiro que anda");
    for (int i = 0; i < 2; i++) {
        const Leg& l = legs[size_t(i)];
        const Affine& f = at[size_t(l.foot)];
        const Vec3 sole = here.apply(f.at - f.z * Sole), leans = here.r.rotate(f.z);  // a sola está debaixo do osso, no rumo do pé
        check(near(sole.z, height(sole.x, sole.y), 1e-4f), "a sola do pé " + std::to_string(i) + " encosta no chão inclinado: está em " + said(sole) + ", e o chão ali fica em " + std::to_string(height(sole.x, sole.y)));
        check(near(leans, up, 1e-4f), "o pé " + std::to_string(i) + " inclina como o chão: " + said(leans));
        check(near(length(at[size_t(l.shin)].at - at[size_t(l.thigh)].at), Upper) && near(length(f.at - at[size_t(l.shin)].at), Lower), "os ossos da perna " + std::to_string(i) + " não esticam");
        const float span = length(f.at - at[size_t(l.thigh)].at);
        if (near(moves[i], moved)) check(near(span, Upper + Lower, 1e-3f), "a perna do pé mais baixo continua reta");
        else check(span < Upper + Lower - .02f && at[size_t(l.shin)].at.y < -.05f, "a outra dobra, com o joelho para a frente: " + said(at[size_t(l.shin)].at));
    }
    check(std::fabs(moves[0] - moves[1]) > .05f, "o chão do teste deixa um pé bem mais alto que o outro");

    // No chão reto, na altura do personagem, nada muda.
    const Rigid origin{{}, {0, 0, 0}};
    p = s.rest();
    check(near(plant(s, p, legs, origin, [](float, float) { return Floor{}; }), 0) && near(place(s, p)[3].at, {-.15f, 0, Sole}) && near(place(s, p)[6].at, {.15f, 0, Sole}) && near(place(s, p)[2].at, {-.15f, 0, Sole + Lower}, 1e-4f), "no chão reto a pose fica como estava");
    // O pé que o movimento levanta continua levantado o mesmo tanto.
    p = s.rest(), p[1].turn = about_x(-30);
    const Vec3 lifted = place(s, p)[3].at;
    check(near(plant(s, p, legs, origin, [](float, float) { return Floor{}; }), 0) && near(place(s, p)[3].at, lifted, 1e-4f) && lifted.z > Sole + .1f, "o pé levantado pelo movimento continua no ar");
    // Chão 20 cm acima: o corpo sobe com ele.
    p = s.rest();
    check(near(plant(s, p, legs, origin, [](float, float) { return Floor{.2f}; }), .2f) && near(place(s, p)[6].at, {.15f, 0, Sole + .2f}), "o chão mais alto leva o corpo junto");
    // Um degrau de 15 cm debaixo de um pé só: o corpo fica, e essa perna dobra.
    p = s.rest();
    const Ground stair = [](float x, float) { return Floor{x > 0 ? .15f : 0.f}; };
    check(near(plant(s, p, legs, origin, stair), 0) && near(place(s, p)[6].at, {.15f, 0, Sole + .15f}) && near(place(s, p)[3].at, {-.15f, 0, Sole}), "no degrau, só a perna de cima dobra: " + said(place(s, p)[6].at));
    // Buraco e barranco: essa perna fica como o movimento a deixou, e não puxa o corpo.
    p = s.rest();
    const Ground hole = [](float x, float) { return Floor{x > 0 ? NAN : 0.f}; }, cliff = [](float x, float) { return Floor{x > 0 ? -3.f : 0.f}; };
    check(near(plant(s, p, legs, origin, hole), 0) && near(place(s, p)[6].at, {.15f, 0, Sole}), "o pé sobre um buraco fica como estava");
    check(near(plant(s, p, legs, origin, cliff), 0) && near(place(s, p)[6].at, {.15f, 0, Sole}), "e o pé na beira do barranco não leva o corpo para baixo");
    check(near(plant(s, p, legs, origin, nullptr), 0) && near(plant(s, p, {}, origin, slope), 0), "sem chão, ou sem perna, nada acontece");
}

// Uma caminhada inteira: passagens, laço e pé no chão a cada passo. Tem de dar os mesmos números, até a última casa, toda vez.
static std::vector<float> walk() {
    const Skeleton s = two_legs();
    const std::vector<Leg> legs = {{1, 2, 3, Sole}, {4, 5, 6, Sole}};
    const Clip stride{"passo", .8f, {turning(1, Step::Line, {0, .4f, .8f}, {25, -25, 25}), turning(4, Step::Line, {0, .4f, .8f}, {-25, 25, -25}), turning(2, Step::Curve, {0, .8f}, {0, -40, 90, -90, -40, 0})}};
    const Clip idle{"parado", 1, {turning(1, Step::Hold, {0}, {3})}};
    Mixer m;
    std::vector<float> all;
    for (int i = 0; i < 600; i++) {
        if (i % 150 == 0) m.play(i % 300 ? idle : stride, .3f);
        m.advance(1 / 60.f);
        Pose p = m.pose(s);
        const Rigid here{axis_angle({0, 0, 1}, float(i) * .01f), {float(i) * .02f, 1, 0}};
        all.push_back(plant(s, p, legs, here, [](float x, float y) { return Floor{.1f * std::sin(x) + .05f * y, normalize(Vec3{-.1f * std::cos(x), -.05f, 1})}; }));
        for (const Local& l : p) all.insert(all.end(), {l.at.x, l.at.y, l.at.z, l.turn.x, l.turn.y, l.turn.z, l.turn.w});
    }
    return all;
}
static void repeats() {
    const auto one = walk(), two = walk();
    bool finite = true;
    uint64_t sum = 1469598103934665603ull;
    for (const float f : one) { finite &= std::isfinite(f); uint32_t bits; memcpy(&bits, &f, 4); sum = (sum ^ bits) * 1099511628211ull; }
    check(finite && one.size() == 600 * 50, "a caminhada inteira só dá número de verdade");
    check(one.size() == two.size() && !memcmp(one.data(), two.data(), one.size() * sizeof(float)), "a mesma caminhada dá os mesmos números, até a última casa");
    printf("caminhada: %zu números, soma %016llx\n", one.size(), static_cast<unsigned long long>(sum));
}

// Quanto custa um quadro de um personagem de 64 ossos: dois movimentos misturados, os pés no chão e a pele pronta para a placa. Só para saber: não reprova.
static void costs() {
    Skeleton s = two_legs();
    Clip a{"a", 1, {}}, b{"b", 1.3f, {}};
    for (int i = 7; i < 64; i++) s.bones.push_back({"osso", i == 7 ? 0 : i - 1 - (i % 5 == 0 ? 4 : 0), {.at = {0, 0, .05f}}});
    for (int i = 0; i < 64; i++) s.joints.push_back({i, {}}), a.tracks.push_back(turning(i, Step::Line, {0, .5f, 1}, {0, 20, 0})), b.tracks.push_back(turning(i, Step::Line, {0, .65f, 1.3f}, {5, -15, 5}));
    const std::vector<Leg> legs = {{1, 2, 3, Sole}, {4, 5, 6, Sole}};
    Mixer m;
    m.playing = {{.clip = &a}, {.clip = &b, .weight = .5f}};
    float sum = 0;
    const auto start = std::chrono::steady_clock::now();
    constexpr int Frames = 20000;
    for (int i = 0; i < Frames; i++) {
        m.advance(1 / 60.f);
        Pose p = m.pose(s);
        plant(s, p, legs, {{}, {float(i) * .001f, 0, 0}}, [](float x, float y) { return Floor{.1f * x + .05f * y, normalize(Vec3{-.1f, -.05f, 1})}; });
        sum += skin(s, p)[63].at.z;
    }
    const double each = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / Frames;
    check(std::isfinite(sum), "o personagem de 64 ossos só dá número de verdade");
    printf("um quadro de um personagem de 64 ossos, com dois movimentos misturados e os pés no chão: %.1f milésimos de milissegundo\n", each);
}

int main() {
    plays(), mixes(), fades(), skins(), reaches(), plants(), repeats(), costs();
    printf("%d conferidos, %d com erro\n", done, errors);
    return errors ? 1 : 0;
}
