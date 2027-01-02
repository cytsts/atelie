// SPDX-License-Identifier: MIT
// A cena de fora: um vale com um lago, a casa na beira, mato, cerca, um trapiche com um barco e morros em volta. A água está em z = 0.
#include "world.h"

namespace scenes {
static float smooth(float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }
static const Rigid House{axis_angle({0, 0, 1}, -.32f), {-7.5f, 20.5f, 1.62f}};
static const Vec2 Path[] = {{13, -14}, {9.2f, -4}, {4.5f, 4.5f}, {.6f, 9.4f}, {-3.9f, 12.6f}, {-8.0f, 14.6f}};
static const Vec2 ToPier[] = {{1.2f, 8.8f}, {6.5f, 12.4f}, {11.2f, 17.2f}, {13.4f, 20.6f}};

static float to_line(Vec2 p, Vec2 a, Vec2 b) {
    const float dx = b.x - a.x, dy = b.y - a.y, t = std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / (dx * dx + dy * dy), 0.f, 1.f);
    return std::hypot(p.x - a.x - dx * t, p.y - a.y - dy * t);
}
static float to_path(float x, float y) {                    // metros até o meio do caminho, com a beira incerta
    float d = 1e9f;
    for (size_t i = 0; i + 1 < std::size(Path); i++) d = std::min(d, to_line({x, y}, Path[i], Path[i + 1]));
    for (size_t i = 0; i + 1 < std::size(ToPier); i++) d = std::min(d, to_line({x, y}, ToPier[i], ToPier[i + 1]) + .25f);
    return d + noise(x * .45f, y * .45f) * .45f;
}
static float to_shore(float x, float y) {                   // positivo em terra
    const float u = (x - 24) / 46, v = (y - 48) / 28, bend = .13f * noise(x * .045f + 3, y * .045f) + .05f * noise(x * .14f, y * .14f + 9);
    return (std::hypot(u, v) - 1 + bend) * 32;
}
static Vec3 in_house(float x, float y) { return inverse(House).apply({x, y, House.t.z}); }
static float to_house(float x, float y) { const Vec3 p = in_house(x, y); return std::hypot(std::max(std::fabs(p.x) - 4.1f, 0.f), std::max(std::fabs(p.y + 1.05f) - 3.9f, 0.f)); }

float ground(float x, float y) {
    const float shore = to_shore(x, y), away = std::hypot(x - 12, y - 30);
    if (shore < 0) return -2.8f * (1 - std::exp(shore / 6)) - .02f;
    float z = 1.35f * (1 - std::exp(-shore / 6.5f)) + .55f * hills(x * .055f, y * .055f, 3) * smooth(1, 14, shore);
    z += smooth(38, 130, away) * (9 + 11 * hills(x * .012f + 5, y * .012f, 4));
    const float ridge = 1 - std::fabs(hills(x * .0021f + 1.7f, y * .0021f + .4f, 6)) * 2.1f;
    z += smooth(140, 700, away) * (16 + 135 * std::max(ridge, 0.f) * (.42f + .58f * smooth(-150, 260, y)));
    z -= .10f * (1 - smooth(.5f, 1.4f, to_path(x, y)));
    return z + (House.t.z - .30f - z) * (1 - smooth(.3f, 5.5f, to_house(x, y)));
}
static Vec3 slope(float x, float y, float e) { return normalize(Vec3{ground(x - e, y) - ground(x + e, y), ground(x, y - e) - ground(x, y + e), 2 * e}); }

static Model lay_ground(Shape& s) {                         // uma malha só, miúda no meio e larga nos morros
    const size_t from = s.i.size();
    constexpr int N = 460;
    const auto where = [](int k) { const float u = float(k) / N * 2 - 1; return 62 * u + 1150 * u * u * u * u * u; };
    const uint32_t first = uint32_t(s.v.size());
    s.v.resize(s.v.size() + size_t(N + 1) * (N + 1));
    parallel(size_t(N + 1), [&](size_t a, size_t b) {
        for (size_t j = a; j < b; j++) for (int i = 0; i <= N; i++) {
            const float x = where(i) + 4, y = where(int(j)) + 16, z = ground(x, y), shore = to_shore(x, y);
            const float path = 1 - smooth(.55f, 1.15f, to_path(x, y)), sand = 1 - smooth(.3f, 2.4f, shore + noise(x * .5f, y * .5f) * .6f);
            const auto byte = [](float v) { return uint32_t(std::clamp(v, 0.f, 1.f) * 255); };
            const float yard = 1 - smooth(.2f, 1.6f, to_house(x, y) + noise(x * .9f, y * .9f) * .5f);
            // cor: caminho, areia e mata; o que é pedra a sombra decide pela rampa
            const float woods = smooth(75, 150, std::hypot(x - 12, y - 30)) * smooth(-.28f, .12f, hills(x * .009f + 2, y * .009f, 4));
            s.v[first + j * size_t(N + 1) + size_t(i)] = {{x, y, z}, slope(x, y, std::max(.25f, std::fabs(where(std::min(i + 1, N)) - where(i)) * .5f)), {x, y}, byte(std::max(path, yard * .8f)) | (byte(sand) << 8) | (byte(woods) << 16) | (240u << 24), uint32_t(Material::Ground) | (255u << 16)};
        }
    }, 1);
    for (uint32_t j = 0; j < N; j++) for (uint32_t i = 0; i < N; i++) { const uint32_t a = first + j * (N + 1) + i, b = a + N + 1; s.triangle(a, a + 1, b + 1), s.triangle(a, b + 1, b); }
    return since(s, from);
}

static const Vec3 Pier{13.6f, 20.4f, .62f}, PierWay = normalize(Vec3{.62f, .78f, 0});
static constexpr float PierLong = 9.5f;
float floor_at(float x, float y) {
    const Vec3 p = in_house(x, y), q = Vec3{x, y, 0} - Vec3{Pier.x, Pier.y, 0};
    if (std::fabs(p.x) < 4 && p.y > -5 && p.y < 2.7f) return House.t.z;
    const float along = dot(q, PierWay), aside = std::fabs(q.x * -PierWay.y + q.y * PierWay.x);
    return along > -.3f && along < PierLong && aside < .8f ? std::max(ground(x, y), Pier.z) : ground(x, y);
}
Vec3 walk(const World& w, Vec3 eye, Vec3 step) {
    const Rigid to_house = inverse(w.room);
    const auto across = [&](Vec3 p, float room) { const Vec3 q = to_house.apply({p.x, p.y, 0}); return std::fabs(q.x) < w.room_half.x + room && std::fabs(q.y) < w.room_half.y + room; };
    const bool indoors = across(eye, 0);
    const auto free = [&](Vec3 p) {
        if (indoors) return across(p, -.45f);
        return !across(p, .4f) && floor_at(p.x, p.y) > -.7f && std::hypot(p.x - 12, p.y - 30) < 160;
    };
    for (Vec3 s : {step, Vec3{step.x, 0, 0}, Vec3{0, step.y, 0}}) if (free(eye + s)) return eye + s;
    return eye;
}

static void build_fence(Shape& s, Dice& dice, const std::vector<Vec2>& line) {
    std::vector<Vec3> posts;
    for (size_t k = 0; k + 1 < line.size(); k++) {
        const float l = std::hypot(line[k + 1].x - line[k].x, line[k + 1].y - line[k].y);
        const int n = std::max(1, int(l / 2.1f));
        for (int i = 0; i < n + (k + 2 == line.size()); i++) { const float t = float(i) / float(n), x = line[k].x + (line[k + 1].x - line[k].x) * t, y = line[k].y + (line[k + 1].y - line[k].y) * t; posts.push_back({x, y, ground(x, y)}); }
    }
    for (size_t k = 0; k < posts.size(); k++) {
        const Vec3 p = posts[k], lean{dice.in(-.05f, .05f), dice.in(-.05f, .05f), 0};
        const float tall = dice.in(1.08f, 1.25f);
        s.look = {shade(0x857868, dice.in(.8f, 1.1f)), .95f, Material::Bark};
        s.tube({p - Vec3{0, 0, .3f}, p + lean * .5f + Vec3{0, 0, tall * .5f}, p + lean + Vec3{0, 0, tall}, p + lean + Vec3{0, 0, tall + .015f}}, {.075f, .07f, .062f, .001f}, 8);
        if (k + 1 == posts.size()) break;
        for (float z : {.42f, .88f}) {                      // varas rachadas, um pouco tortas
            const Vec3 a = p + Vec3{0, 0, z + dice.in(-.03f, .03f)} + lean * z, b = posts[k + 1] + Vec3{0, 0, z + dice.in(-.05f, .05f)}, d = normalize(b - a);
            s.look = {shade(0x8E8170, dice.in(.8f, 1.12f)), .95f, Material::Bark};
            s.tube({a - d * .16f, lerp(a, b, .5f) + Vec3{0, 0, dice.in(-.035f, .015f)}, b + d * .16f}, {.036f, .046f, .034f}, 6);
        }
    }
}
static void build_pier(Shape& s, Dice& dice) {
    const Vec3 a = Pier, d = PierWay, side{-d.y, d.x, 0};
    const float run = PierLong;
    for (float t = 0; t < run; t += .165f) {
        s.look = {shade(blend(0x8C7B66, 0x75695A, dice.next()), dice.in(.82f, 1.1f)), .9f, Material::Wood};
        const Vec3 m = a + d * t + side * dice.in(-.03f, .03f) + Vec3{0, 0, dice.in(-.004f, .004f)};
        s.beam(m - side * .78f, m + side * .78f, .15f, .035f);
    }
    s.look = {0x5F5143, .95f, Material::Wood};
    for (float e : {-.55f, .55f}) s.beam(a + side * e - Vec3{0, 0, .09f}, a + d * run + side * e - Vec3{0, 0, .09f}, .10f, .14f);
    for (float t = .5f; t < run + .1f; t += 2.2f) for (float e : {-.74f, .74f}) {
        const Vec3 p = a + d * std::min(t, run - .1f) + side * e;
        const float top = t > run - 2.5f ? .75f : dice.in(.02f, .08f);
        s.look = {shade(0x6A5C4C, dice.in(.8f, 1.1f)), .95f, Material::Bark};
        s.tube({p - Vec3{0, 0, 3}, p + Vec3{0, 0, top}, p + Vec3{0, 0, top + .012f}}, {.085f, .078f, .001f}, 9);
    }
    // o barco, encostado do lado de lá
    const float turn = std::atan2(d.y, d.x) + .10f;
    s.at = {axis_angle({0, 0, 1}, turn), a + d * 7.2f - side * 1.75f + Vec3{0, 0, -.60f}};
    constexpr int Along = 18, Round = 10;
    for (int shell = 0; shell < 2; shell++) for (int k = 0; k < Along; k++) for (int j = 0; j < Round; j++) {
        const auto hull = [&](float u, float v) {           // u: da popa à proa; v: de borda a borda
            const float x = u * 2 - 1, wide = .62f * std::pow(std::max(0.f, 1 - std::pow(std::max(0.f, x * .5f + .5f), 3.4f)), .75f) * (.80f + .20f * smooth(-1, -.2f, x)), tall = .42f + .16f * x * x;
            const float a2 = v * 3.14159265f, in = shell ? .965f : 1;
            return Vec3{x * 1.75f * in, -std::cos(a2) * wide * std::pow(std::max(std::sin(a2 * .5f + .7854f), .3f), .3f) * in, .02f + tall - std::pow(std::max(std::sin(a2), 0.f), .62f) * (tall + .06f - .16f * std::max(0.f, x) * x) * in + (shell ? .012f : 0)};
        };
        const float u0 = float(k) / Along, u1 = float(k + 1) / Along, v0 = float(j) / Round, v1 = float(j + 1) / Round;
        s.look = {shell ? shade(0xA38660, .9f + .1f * float(j % 2)) : j < 2 || j > 7 ? 0xB8402E : 0xD8D0BC, .6f, Material::Wood};
        s.flat(hull(u0, v0), hull(u1, v0), hull(u1, v1), hull(u0, v1));
        if (shell) for (size_t q = s.v.size() - 4; q < s.v.size(); q++) s.v[q].n = -s.v[q].n;
    }
    s.look = {0x9C7C54, .7f, Material::Wood};
    for (float x : {-1.0f, .05f, .85f}) s.box({x, 0, .27f}, {.12f, x > .5f ? .46f : .56f, .018f}, .006f);
    for (float y : {-.22f, .24f}) s.tube({{-1.35f, y, .33f}, {1.1f, y * .8f, .36f}}, {.018f, .018f}, 7), s.box({1.32f, y * .78f, .363f}, {.24f, .065f, .010f}, .004f);
    s.at = {};
}

World build_world() {
    World w;
    Shape& s = w.shape;
    Dice dice(11);
    const auto group = [&](Model near, Model middle, Model far, float a, float b, int shadow) -> Group& { w.groups.push_back({near, middle, far, a, b, {}, shadow, true}); return w.groups.back(); };
    const Model land = lay_ground(s);
    group(land, land, land, 1e9f, 1e9f, 2).places = {{}};

    size_t from = s.i.size();
    std::vector<uint32_t> glass;
    build_house(s, House, w, glass), furnish(s, House);
    build_fence(s, dice, {{15.5f, -8.5f}, {11.4f, -1.2f}, {8.6f, 3.4f}, {6.6f, 6.6f}});
    build_fence(s, dice, {{4.9f, -8}, {2.4f, -.6f}, {-1.8f, 4.9f}, {-6.8f, 8.4f}, {-13.5f, 10.6f}, {-21, 11.4f}, {-28, 14}});
    build_pier(s, dice);
    const Model made = since(s, from);
    group(made, made, made, 1e9f, 1e9f, 0).places = {{}};
    from = s.i.size(), s.i.insert(s.i.end(), glass.begin(), glass.end());
    const Model panes = since(s, from);
    Group& windows = group(panes, panes, panes, 1e9f, 1e9f, 4);                                 // o vidro não tapa o sol
    windows.places = {{}}, windows.from_outside = true;

    // árvores: três de perto e as mesmas, mais leves, para longe
    const auto free = [&](float x, float y, float room) { return to_shore(x, y) > 1.5f + room * .4f && to_path(x, y) > 1.6f + room * .6f && to_house(x, y) > 2.5f + room; };
    struct Kind { float tall; bool pine; };
    static const Kind Kinds[] = {{11, false}, {8.5f, false}, {6.2f, false}, {14, true}, {10, true}};
    size_t first = w.groups.size();
    for (uint32_t k = 0; k < std::size(Kinds); k++) {
        const auto tree = [&](int leaves, float leaf, bool twigs) { return Kinds[k].pine ? pine_tree(s, 40 + k, Kinds[k].tall, leaves, leaf) : leafy_tree(s, 20 + k, Kinds[k].tall, leaves, leaf, twigs); };
        const float leaf = Kinds[k].pine ? .34f : .145f;
        const Model near = tree(Kinds[k].pine ? 15000 : 27000, leaf, true), middle = tree(6500, leaf * 1.6f, false), far = tree(520, leaf * 5.2f, false);
        group(near, middle, far, 42, 95, 0);
    }
    const auto plant = [&](size_t kind, float x, float y, float size) { w.groups[first + kind].places.push_back({{x, y, ground(x, y)}, size, dice.in(0, 6.28f), dice.in(.86f, 1.12f), dice.next(), dice.in(.92f, 1.1f)}); };
    plant(0, -17.2f, 27.5f, 1.05f), plant(1, 18.6f, 8.8f, .95f), plant(2, -11.5f, 28.2f, .95f), plant(1, -25.5f, 29, 1), plant(0, 20.5f, 3.2f, .9f), plant(2, 23.5f, 14.2f, .8f);
    plant(3, -13.6f, 29.5f, 1), plant(4, -21.8f, 32, 1), plant(3, -26, 25.5f, 1.05f), plant(4, -10.5f, 32.5f, .85f), plant(3, -8.8f, 1.2f, .8f), plant(2, -13, 5.0f, .8f);
    for (int tries = 0; tries < 26000; tries++) {
        const float a = dice.in(0, 6.2831853f), r = 30 + 520 * std::pow(dice.next(), 1.45f), x = 12 + std::cos(a) * r, y = 30 + std::sin(a) * r, dense = hills(x * .02f + 8, y * .02f, 3);
        if (!free(x, y, 3) || dense < .02f + .16f * dice.next() - .10f * smooth(80, 200, r) || slope(x, y, 2).z < .74f) continue;
        const Vec3 beside = in_house(x, y);                    // nada na frente da janela por onde entra o sol da tarde
        if (std::hypot(x - 6, y + 4) < 17 || (beside.x < -4 && std::fabs(beside.y + .25f * beside.x + 1.5f) < 9 && r < 70) || (r < 90 && dice.next() > .42f)) continue;
        const bool pine = noise(x * .015f + 4, y * .015f) + dice.in(-.3f, .3f) > -.05f;
        plant(pine ? 3 + size_t(dice.next() * 2) : size_t(dice.next() * 3), x, y, dice.in(.75f, 1.2f));
        size_t all = 0;
        for (size_t k = first; k < w.groups.size(); k++) all += w.groups[k].places.size();
        if (all > 3400) break;
    }

    // pedras na beira e no pasto
    first = w.groups.size();
    for (int k = 0; k < 3; k++) {
        const auto rock = [&](int cuts) { const size_t f = s.i.size(); Dice same(uint32_t(60 + k)); s.look = {0x8B867C, .92f, Material::Stone}, s.stone({}, {.5f, .38f + .06f * float(k), .30f}, same, .30f, cuts); return since(s, f); };
        const Model near = rock(12), far = rock(3);
        group(near, far, far, 18, 1e9f, 0);
    }
    for (int k = 0; k < 900; k++) {
        const float x = dice.in(-32, 75), y = dice.in(-12, 84), shore = to_shore(x, y);
        const bool wet = shore > -1.6f && shore < 1.3f;
        if (!wet && !(k % 16 == 0 && shore > 2)) continue;
        if (to_path(x, y) < 1.5f || to_house(x, y) < 1.5f || std::hypot(x - 13.6f, y - 20.4f) < 1.5f) continue;
        const float size = wet ? .25f + 1.1f * std::pow(dice.next(), 3.f) : dice.in(.3f, 1.1f);
        w.groups[first + size_t(k % 3)].places.push_back({{x, y, ground(x, y) + size * .06f}, size, dice.in(0, 6.28f), dice.in(.75f, 1.1f), 0, dice.in(.7f, 1.2f)});
    }

    // o capim, as flores e o junco da beira
    const auto tuft = [&](int blades, float tall, float wide, float spread, uint32_t low, uint32_t high, uint32_t flower, float reach) {
        const size_t f = s.i.size();
        for (int b = 0; b < blades; b++) {
            const float a = dice.in(0, 6.28f), r = spread * std::sqrt(dice.next()), lean = dice.in(.12f, .5f), h = tall * dice.in(.6f, 1.15f), t = dice.in(0, 6.28f);
            const Vec3 foot{std::cos(a) * r, std::sin(a) * r, -.02f}, out{std::cos(t), std::sin(t), 0}, side{-out.y, out.x, 0};
            const auto spot = [&](float u) { return foot + out * (h * lean * u * u) + Vec3{0, 0, h * (u - .18f * lean * u * u)}; };
            const uint32_t k = uint32_t(s.v.size()), tone = blend(low, high, dice.next());
            const Vec3 n = normalize(Vec3{0, 0, 1} + out * .35f);
            for (int q = 0; q < 3; q++) { const float u = float(q) * .4f; s.look = {tone, .7f, Material::Grass, u * u, reach / 128}; s.point(spot(u) - side * (wide * (1 - u * .45f) / 2), n, {0, u}), s.point(spot(u) + side * (wide * (1 - u * .45f) / 2), n, {1, u}); }
            s.look = {tone, .7f, Material::Grass, 1, reach / 128};
            const uint32_t tip = s.point(spot(1), n, {.5f, 1});
            s.triangle(k, k + 1, k + 3), s.triangle(k, k + 3, k + 2), s.triangle(k + 2, k + 3, k + 5), s.triangle(k + 2, k + 5, k + 4), s.triangle(k + 4, k + 5, tip);
            if (flower && b % 3 == 0) for (int q = 0; q < 5; q++) {
                const float c = float(q) * 1.2566f;
                const Vec3 d{std::cos(c) * .9f, std::sin(c) * .9f, .35f};
                s.look = {flower, .7f, Material::Grass, 1, reach / 128}, s.leaf(spot(1), normalize(d), {-std::sin(c), std::cos(c), 0}, {0, 0, 1}, .026f, .022f);
            }
        }
        return since(s, f);
    };
    const Model kinds[] = {tuft(9, .30f, .011f, .17f, 0x4F6B24, 0x86983E, 0, 62), tuft(8, .46f, .010f, .13f, 0x7C8840, 0xB4A860, 0, 70), tuft(6, .36f, .008f, .12f, 0x4F6B24, 0x7E9440, 0xF2EBD8, 45), tuft(6, .36f, .008f, .12f, 0x4F6B24, 0x7E9440, 0xE2B62E, 45), tuft(10, 1.35f, .016f, .20f, 0x5E7A34, 0x98984A, 0, 120)};
    struct Sown { int kind; float each, reach; };
    static const Sown Seeds[] = {{0, .20f, 62}, {1, .62f, 70}, {2, .85f, 45}, {3, .95f, 45}, {4, .42f, 120}};
    for (auto& sow : Seeds) {
        Meadow m{kinds[sow.kind], {}, {}, sow.reach};
        constexpr float Side = 9;
        for (float cy = -30; cy < 84; cy += Side) for (float cx = -48; cx < 84; cx += Side) {
            const uint32_t begin = uint32_t(m.places.size());
            for (float y = cy; y < cy + Side; y += sow.each) for (float x = cx; x < cx + Side; x += sow.each) {
                const float px = x + dice.in(0, sow.each), py = y + dice.in(0, sow.each), shore = to_shore(px, py), patch = hills(px * .11f + float(sow.kind) * 7, py * .11f, 2);
                if (sow.kind == 4) { if (shore < -1.7f || shore > .35f || patch < .02f || std::hypot(px - 15, py - 22) < 3.4f) continue; }
                else if (shore < .8f + dice.next() * 1.2f || to_path(px, py) < .62f + dice.next() * .35f || to_house(px, py) < .35f + dice.next() * .7f) continue;
                if (sow.kind >= 1 && sow.kind <= 3 && patch < (sow.kind == 1 ? .06f : .16f)) continue;
                m.places.push_back({{px, py, ground(px, py)}, dice.in(.7f, 1.25f), dice.in(0, 6.28f), dice.in(.8f, 1.15f) * (1 + .22f * hills(px * .07f, py * .07f, 2)), dice.next(), dice.in(.75f, 1.2f) * (1 + .5f * patch)});
            }
            const uint32_t count = uint32_t(m.places.size()) - begin;
            if (!count) continue;
            for (uint32_t k = count - 1; k > 0; k--) std::swap(m.places[begin + k], m.places[begin + uint32_t(dice.next() * float(k + 1)) % (k + 1)]);
            m.cells.push_back({{cx + Side / 2, cy + Side / 2, ground(cx + Side / 2, cy + Side / 2)}, begin, count});
        }
        w.meadows.push_back(std::move(m));
    }
    w.room = House, w.room_half = {3.62f, 2.66f, 4.86f};
    w.outside = {{10.6f, -7.2f, ground(10.6f, -7.2f) + 1.95f}, 102, 2.6f, 62, 6.7f};
    w.inside = {House.apply({-3.12f, -1.98f, 1.52f}), 14, -5, 74, 15.8f};
    return w;
}
}  // namespace scenes
