// SPDX-License-Identifier: MIT
#include "walker.h"

using namespace atelie;

static constexpr float Degree = 3.14159265f / 180, Hip = .95f, Thigh = .43f, Shin = .43f, Sole = .09f;  // o quadril, a coxa, a canela e o tornozelo, em metros
enum Bone { Hips, Chest, Head, LeftThigh, LeftShin, LeftFoot, RightThigh, RightShin, RightFoot, LeftArm, RightArm, Bones };

// ---- a rampa ----
static constexpr float RiseX = .28f, RiseY = .12f;          // sobe 28 cm por metro para um lado e 12 para o outro
Floor walker_ground(float x, float y) { return {RiseX * x + RiseY * y, normalize(Vec3{-RiseX, -RiseY, 1})}; }

// ---- as formas ----
struct Ring { Vec3 corner[4]; Pull pull; };                 // um quadrado, e os ossos que o puxam
static Pull one(int bone) { return {{uint16_t(bone)}}; }
static Pull both(int a, int b) { return {{uint16_t(a), uint16_t(b)}, {128, 127}}; }
static Ring lying(Vec3 middle, float half_x, float half_y, Pull pull) { return {{middle + Vec3{-half_x, -half_y, 0}, middle + Vec3{half_x, -half_y, 0}, middle + Vec3{half_x, half_y, 0}, middle + Vec3{-half_x, half_y, 0}}, pull}; }
static Ring standing(Vec3 middle, float half_x, float half_z, Pull pull) { return {{middle + Vec3{-half_x, 0, -half_z}, middle + Vec3{half_x, 0, -half_z}, middle + Vec3{half_x, 0, half_z}, middle + Vec3{-half_x, 0, half_z}}, pull}; }
static Vec3 middle_of(const Ring& r) { return (r.corner[0] + r.corner[1] + r.corner[2] + r.corner[3]) * .25f; }
// Uma face de quatro cantos, chata, virada para longe de `inside`.
static void face(Mesh& m, const Vec3 p[4], const Pull pulls[4], Vec3 inside, const uint8_t color[3]) {
    Vec3 n = normalize(cross(p[1] - p[0], p[2] - p[0]));
    const bool flip = dot(n, (p[0] + p[2]) * .5f - inside) < 0;
    if (flip) n = -n;
    const uint32_t first = uint32_t(m.points.size());
    for (int i = 0; i < 4; i++) {
        Point q{.p = p[i], .color = {color[0], color[1], color[2], 255}};
        for (int k = 0; k < 3; k++) q.n[k] = int8_t(std::lround(n[k] * 127));
        m.points.push_back(q);
        if (pulls) m.pulls.push_back(pulls[i]);
    }
    for (const uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) m.indices.push_back(first + (flip && i ? 3 - i + 1 : i));
}
// Um tubo de lados retos que passa pelos quadrados, fechado nas pontas. Onde um quadrado é de dois ossos, a pele dobra macia.
static void tube(Mesh& m, std::initializer_list<Ring> list, const uint8_t color[3]) {
    const std::vector<Ring> rings = list;
    for (size_t i = 0; i + 1 < rings.size(); i++) {
        const Ring &a = rings[i], &b = rings[i + 1];
        for (int k = 0; k < 4; k++) {
            const int next = (k + 1) % 4;
            const Vec3 p[4] = {a.corner[k], a.corner[next], b.corner[next], b.corner[k]};
            const Pull pulls[4] = {a.pull, a.pull, b.pull, b.pull};
            face(m, p, pulls, (middle_of(a) + middle_of(b)) * .5f, color);
        }
    }
    for (const Ring* end : {&rings.front(), &rings.back()}) {
        const Pull pulls[4] = {end->pull, end->pull, end->pull, end->pull};
        face(m, end->corner, pulls, (middle_of(rings.front()) + middle_of(rings.back())) * .5f, color);
    }
}

static Mesh body() {
    static const uint8_t flesh[3] = {168, 104, 72}, shirt[3] = {128, 30, 22}, trousers[3] = {24, 34, 64}, shoes[3] = {14, 12, 10};
    Mesh m;
    tube(m, {lying({0, 0, Hip - .09f}, .15f, .095f, one(Hips)), lying({0, 0, Hip + .12f}, .15f, .095f, both(Hips, Chest))}, trousers);
    tube(m, {lying({0, 0, Hip + .12f}, .15f, .095f, both(Hips, Chest)), lying({0, 0, 1.28f}, .18f, .11f, one(Chest)), lying({0, 0, 1.47f}, .19f, .1f, one(Chest))}, shirt);
    tube(m, {lying({0, 0, 1.47f}, .05f, .05f, one(Chest)), lying({0, 0, 1.51f}, .05f, .05f, one(Head))}, flesh);
    tube(m, {lying({0, 0, 1.51f}, .09f, .1f, one(Head)), lying({0, 0, 1.75f}, .085f, .095f, one(Head))}, flesh);
    for (const int side : {0, 1}) {
        const float x = side ? .1f : -.1f, arm = side ? .245f : -.245f;
        const int thigh = side ? RightThigh : LeftThigh, shin = thigh + 1, foot = thigh + 2, upper = side ? RightArm : LeftArm;
        const float knee = Hip - Thigh, ankle = knee - Shin;
        tube(m, {lying({x, 0, Hip - .02f}, .072f, .085f, one(thigh)), lying({x, 0, knee + .06f}, .06f, .07f, one(thigh)), lying({x, 0, knee}, .056f, .066f, both(thigh, shin)),
                 lying({x, 0, knee - .06f}, .052f, .062f, one(shin)), lying({x, 0, ankle + .02f}, .04f, .05f, one(shin))}, trousers);
        tube(m, {standing({x, .07f, Sole * .5f}, .045f, Sole * .5f, one(foot)), standing({x, -.19f, Sole * .4f}, .045f, Sole * .4f, one(foot))}, shoes);  // a frente é −y
        tube(m, {lying({arm, 0, 1.45f}, .045f, .05f, one(upper)), lying({arm, 0, 1.12f}, .04f, .045f, one(upper)), lying({arm, 0, .86f}, .034f, .04f, one(upper))}, shirt);
        tube(m, {lying({arm, 0, .86f}, .034f, .04f, one(upper)), lying({arm, 0, .78f}, .03f, .045f, one(upper))}, flesh);
    }
    m.materials.push_back({.name = "boneco", .rough = .8f, .metal = 0});
    m.levels.push_back({{{0, 0, uint32_t(m.indices.size())}}});
    return m;
}

static Mesh ground_mesh() {
    constexpr int N = 16;                                   // quadrados de meio metro, de duas cores, para a subida se ver
    static const uint8_t light[3] = {98, 90, 60}, dark[3] = {60, 70, 42};
    Mesh m;
    for (int j = -N; j < N; j++) for (int i = -N; i < N; i++) {
        Vec3 p[4];
        for (int k = 0; k < 4; k++) { const float x = float(i + (k == 1 || k == 2)) * .5f, y = float(j + (k >= 2)) * .5f; p[k] = {x, y, walker_ground(x, y).height}; }
        face(m, p, nullptr, p[0] - Vec3{0, 0, 1}, (i + j) & 1 ? light : dark);
    }
    m.materials.push_back({.name = "rampa", .rough = .95f, .metal = 0});
    m.levels.push_back({{{0, 0, uint32_t(m.indices.size())}}});
    return m;
}

// ---- os ossos e os movimentos ----
static Quat about_x(float degrees) { return axis_angle({1, 0, 0}, degrees * Degree); }
static Track turning(int bone, const std::vector<float>& times, const std::vector<float>& degrees) {
    Track t{.bone = bone, .what = Track::Turn, .times = times};
    for (const float d : degrees) { const Quat q = about_x(d); t.values.insert(t.values.end(), {q.x, q.y, q.z, q.w}); }
    return t;
}

Walker build_walker() {
    Walker w;
    Skeleton& s = w.figure.skeleton;
    const Vec3 at[Bones] = {{0, 0, Hip}, {0, 0, Hip + .12f}, {0, 0, 1.5f}, {-.1f, 0, Hip}, {-.1f, 0, Hip - Thigh}, {-.1f, 0, Sole}, {.1f, 0, Hip}, {.1f, 0, Hip - Thigh}, {.1f, 0, Sole}, {-.245f, 0, 1.43f}, {.245f, 0, 1.43f}};
    const int parent[Bones] = {-1, Hips, Chest, Hips, LeftThigh, LeftShin, Hips, RightThigh, RightShin, Chest, Chest};
    const char* const names[Bones] = {"quadril", "peito", "cabeça", "coxa esquerda", "canela esquerda", "pé esquerdo", "coxa direita", "canela direita", "pé direito", "braço esquerdo", "braço direito"};
    for (int i = 0; i < Bones; i++) s.bones.push_back({names[i], parent[i], {.at = parent[i] < 0 ? at[i] : at[i] - at[parent[i]]}}), s.joints.push_back({i, {.at = -at[i]}});
    w.legs = {{LeftThigh, LeftShin, LeftFoot, Sole}, {RightThigh, RightShin, RightFoot, Sole}};
    w.figure.mesh = body(), w.ground = ground_mesh();

    // Parado: respira, e os braços balançam um pouco. Os pés não saem do chão.
    Clip idle{"parado", 3, {turning(Chest, {0, 1.5f, 3}, {0, 2.5f, 0}), turning(LeftArm, {0, 1.5f, 3}, {2, -3, 2}), turning(RightArm, {0, 1.5f, 3}, {-3, 2, -3}), turning(Head, {0, 1.5f, 3}, {0, -4, 0})}};
    // Andar, sem sair do lugar: oito marcas por passada. Girar para a frente é ângulo negativo, porque a frente é −y; o joelho só dobra para trás.
    const std::vector<float> times = {0, .125f, .25f, .375f, .5f, .625f, .75f, .875f, 1};
    const float thigh[8] = {-24, -14, -2, 10, 20, 12, -8, -22}, shin[8] = {4, 8, 6, 10, 24, 58, 52, 20};
    std::vector<float> left_thigh, left_shin, left_foot, right_thigh, right_shin, right_foot, left_arm, right_arm, hips;
    for (int k = 0; k <= 8; k++) {
        const float a = thigh[k % 8], b = shin[k % 8], c = thigh[(k + 4) % 8], d = shin[(k + 4) % 8];  // a perna direita vai meia passada atrás
        left_thigh.push_back(a), left_shin.push_back(b), left_foot.push_back(-a - b), right_thigh.push_back(c), right_shin.push_back(d), right_foot.push_back(-c - d);  // o pé fica sempre reto
        left_arm.push_back(-c * .8f), right_arm.push_back(-a * .8f);
        // O quadril fica na altura em que o pé mais baixo encosta no chão.
        const auto drop = [](float upper, float lower) { return Thigh * std::cos(upper * Degree) + Shin * std::cos((upper + lower) * Degree); };
        hips.insert(hips.end(), {0, 0, 0, 0, 0, Sole + std::max(drop(a, b), drop(c, d)), 0, 0, 0});  // em curva, chegando e saindo sem pressa
    }
    Clip walk{"andar", 1, {turning(LeftThigh, times, left_thigh), turning(LeftShin, times, left_shin), turning(LeftFoot, times, left_foot), turning(RightThigh, times, right_thigh), turning(RightShin, times, right_shin),
                           turning(RightFoot, times, right_foot), turning(LeftArm, times, left_arm), turning(RightArm, times, right_arm), {.bone = Hips, .what = Track::Place, .step = Step::Curve, .times = times, .values = hips}}};
    w.figure.clips = {std::move(idle), std::move(walk)};
    return w;
}
