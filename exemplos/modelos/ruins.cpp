// SPDX-License-Identifier: MIT
#include "ruins.h"

using namespace atelie;

static constexpr float Turn = 6.2831853f;
static float chance(int x, int y, int z) { uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(z) * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; return float((h ^ (h >> 16)) & 0xFFFF) / 65535; }
// Ruído de -1 a 1. Com `period`, se repete a cada tantas unidades em x e y, sem emenda.
static float noise(Vec3 p, int period = 0) {
    const float fx = std::floor(p.x), fy = std::floor(p.y), fz = std::floor(p.z);
    const auto ease = [](float t) { return t * t * (3 - 2 * t); };
    const auto at = [&](int i, int j, int k) { int x = int(fx) + i, y = int(fy) + j; if (period) x = (x % period + period) % period, y = (y % period + period) % period; return chance(x, y, int(fz) + k); };
    const float a = ease(p.x - fx), b = ease(p.y - fy), c = ease(p.z - fz);
    const auto mix = [](float u, float v, float t) { return u + (v - u) * t; };
    const auto flat = [&](int k) { return mix(mix(at(0, 0, k), at(1, 0, k), a), mix(at(0, 1, k), at(1, 1, k), a), b); };
    return mix(flat(0), flat(1), c) * 2 - 1;
}
static float worn(Vec3 p, int period = 0) { return noise(p, period) * .55f + noise(p * 2 + Vec3{0, 0, 7}, period * 2) * .3f + noise(p * 4 + Vec3{0, 0, 3}, period * 4) * .15f; }
static float smooth(float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }

// ---- imagens ----
struct Rock { Pixels color, surface, normal; };
static Rock rock(Vec3 light, Vec3 dark, float grain) {      // uma pedra clara com veios e poros; cobre dois metros
    constexpr int N = 1024;
    Rock out{{N, N, 4, std::vector<uint8_t>(N * N * 4, 255)}, {N, N, 4, std::vector<uint8_t>(N * N * 4, 255)}, {N, N, 4, std::vector<uint8_t>(N * N * 4, 255)}};
    std::vector<float> high(N * N);
    const auto byte = [](float v) { return uint8_t(std::lround(std::clamp(v, 0.f, 1.f) * 255)); };
    parallel(N, [&](size_t from, size_t to) {
        for (size_t y = from; y < to; y++) for (size_t x = 0; x < N; x++) {
            const float u = float(x) / N, v = float(y) / N;
            const float cloud = worn({u * 4, v * 4, 1}, 4), bend = worn({u * 6, v * 6, 9}, 6), vein = 1 - std::fabs(noise({u * 5 + bend * .9f + 20, v * 5 + cloud + 20, 4}, 0));
            const float fine = worn({u * 90, v * 90, 5}, 90), pore = smooth(.42f, .7f, worn({u * 40, v * 40, 2}, 40));
            const float t = std::clamp(.5f + cloud * .7f - .5f * std::pow(vein, 14.f) * smooth(-.2f, .5f, bend) + fine * .16f - pore * .5f, 0.f, 1.f);
            const Vec3 c = lerp(dark, light, t);
            uint8_t* const to_color = &out.color.data[(y * N + x) * 4];
            for (int k = 0; k < 3; k++) to_color[k] = byte(c[k]);
            out.surface.data[(y * N + x) * 4 + 1] = byte(.62f + fine * .12f + pore * .25f - cloud * .1f), out.surface.data[(y * N + x) * 4 + 2] = 0;
            high[y * N + x] = (fine * .35f - pore * 1.4f + cloud * .5f) * grain;
        }
    }, 8);
    parallel(N, [&](size_t from, size_t to) {
        for (size_t y = from; y < to; y++) for (size_t x = 0; x < N; x++) {
            const Vec3 n = normalize(Vec3{high[y * N + (x + N - 1) % N] - high[y * N + (x + 1) % N], high[((y + 1) % N) * N + x] - high[((y + N - 1) % N) * N + x], .35f});
            for (int k = 0; k < 3; k++) out.normal.data[(y * N + x) * 4 + size_t(k)] = byte(n[k] * .5f + .5f);
        }
    }, 8);
    return out;
}
static void use_rock(Mesh& m, Vec3 light, Vec3 dark, float grain) {
    const Rock r = rock(light, dark, grain);
    m.images = {r.color, r.surface, r.normal};
    m.materials.push_back({.name = "pedra", .metal = 0, .color_image = 0, .surface_image = 1, .normal_image = 2});
}

// ---- formas ----
struct Spot { Vec3 p; Vec2 uv; float bright = 1; };
// Uma folha de n por m quadrados; `at(u, v)` diz onde cada canto está. O lado de fora é o de `u` cruzado com `v`.
template <class F> static void sheet(Mesh& m, int material, int n, int rows, F&& at) {
    if (m.levels.empty()) m.levels.emplace_back();
    auto& parts = m.levels[0].parts;
    if (parts.empty() || parts.back().material != material) parts.push_back({material, uint32_t(m.indices.size()), 0});
    const uint32_t first = uint32_t(m.points.size());
    for (int j = 0; j <= rows; j++) for (int i = 0; i <= n; i++) {
        const float u = float(i) / float(n), v = float(j) / float(rows), e = .02f / float(n), g = .02f / float(rows);
        const Spot s = at(u, v);
        const Vec3 normal = normalize(cross(at(u + e, v).p - at(u - e, v).p, at(u, std::min(v + g, 1.f)).p - at(u, std::max(v - g, 0.f)).p));
        Point p{.p = s.p, .uv = s.uv};
        for (int k = 0; k < 3; k++) p.n[k] = int8_t(std::lround(normal[k] * 127)), p.color[k] = uint8_t(std::clamp(s.bright, 0.f, 1.f) * 255);
        m.points.push_back(p);
    }
    for (int j = 0; j < rows; j++) for (int i = 0; i < n; i++) {
        const uint32_t a = first + uint32_t(j * (n + 1) + i), b = a + 1, c = a + uint32_t(n) + 1, d = c + 1;
        for (uint32_t k : {a, b, d, a, d, c}) m.indices.push_back(k);
    }
    parts.back().count = uint32_t(m.indices.size()) - parts.back().first;
}
// Em volta do eixo z, por um perfil de raio e altura. `square`: de planta quadrada, com o raio até o meio do lado.
static void around(Mesh& m, int material, const std::vector<Vec2>& profile, int n, int rows, bool square = false, float dull = 1) {
    sheet(m, material, n, rows, [&](float u, float v) {
        const float at = v * float(profile.size() - 1), a = u * Turn;
        const size_t k = std::min(size_t(at), profile.size() - 2);
        const Vec2 from = profile[k], to = profile[k + 1];
        const float t = at - float(k), z = from.y + (to.y - from.y) * t, c = std::cos(a), s = std::sin(a);
        const float r = (from.x + (to.x - from.x) * t) * (square ? 1 / std::pow(std::pow(std::fabs(c), 18.f) + std::pow(std::fabs(s), 18.f), 1 / 18.f) : 1);
        const Vec3 p{r * c, r * s, z};
        return Spot{p, {(square ? std::fabs(c) > std::fabs(s) ? p.y : p.x : u * 3) * .5f, (z + r) * .5f}, dull};
    });
}
static std::vector<Vec2> arc(Vec2 from, Vec2 to, float bulge, int n = 10) {  // uma moldura redonda, para fora
    std::vector<Vec2> out;
    const Vec2 d{to.x - from.x, to.y - from.y};
    for (int i = 0; i <= n; i++) { const float t = float(i) / float(n), h = std::sin(t * Turn / 2) * bulge; out.push_back({from.x + d.x * t + d.y * h, from.y + d.y * t - d.x * h}); }
    return out;
}

static Mesh column(float broken, int seed) {                // cinco metros e meio; quebrada, vai até perto da altura dita
    Mesh m;
    use_rock(m, {.93f, .87f, .77f}, {.60f, .52f, .43f}, .35f);
    constexpr float Low = .52f, High = 4.9f;
    around(m, 0, {{.80f, 0}, {.80f, .01f}, {.80f, .20f}, {.80f, .21f}, {.785f, .225f}, {.77f, .225f}, {.3f, .225f}}, 128, 24, true, .8f);
    around(m, 0, arc({.66f, .225f}, {.62f, .38f}, .5f), 128, 12, false, .85f), around(m, 0, arc({.60f, .38f}, {.58f, .46f}, -.35f), 128, 8, false, .7f), around(m, 0, arc({.60f, .46f}, {.57f, Low}, .5f), 128, 6, false, .9f);
    const float s = float(seed) * 11.3f;
    const auto shaft = [&](float u, float v) {
        const float a = u * Turn, groove = u * 20 - std::floor(u * 20), hollow = 1 - (2 * groove - 1) * (2 * groove - 1);
        const Vec3 way{std::cos(a), std::sin(a), 0};
        const float rim = broken > 0 ? broken + .38f * dot(way, {std::cos(s), std::sin(s), 0}) + worn({way.x * 1.6f + s, way.y * 1.6f, 0}) * .38f : High, z = Low + (rim - Low) * v;
        const float t = (z - Low) / (High - Low), ends = smooth(0, .03f, t) * (1 - smooth(.965f, .99f, t));
        const float rot = smooth(.18f, .5f, worn(way * 1.6f + Vec3{s, 3, z * 1.1f})), chip = worn(way * 5 + Vec3{s, 0, z * 5});
        const float joint = std::fabs(z - std::round(z / 1.1f) * 1.1f);     // onde um tambor assenta no outro
        const float r = (.55f - .09f * t * t) - .05f * hollow * ends * (1 - rot * .5f) - rot * .028f - .008f * std::max(0.f, chip) - .012f * (1 - smooth(.01f, .035f, joint));
        return Spot{way * r + Vec3{0, 0, z}, {u * 1.5f, z * .5f}, (1 - .34f * hollow * ends) * (.62f + .38f * smooth(0, .5f, z - Low)) * (1 - .18f * rot)};
    };
    sheet(m, 0, 320, broken > 0 ? 90 : 160, shaft);
    if (broken > 0) {
        sheet(m, 0, 160, 24, [&](float u, float v) {        // o topo quebrado
            const Vec3 rim = shaft(u, 1).p, p{rim.x * (1 - v), rim.y * (1 - v), 0};
            return Spot{{p.x, p.y, rim.z + (broken - rim.z) * smooth(0, 1, v) * .7f + worn({p.x * 5 + s, p.y * 5, 1}) * .11f * smooth(0, .15f, v)}, {p.x * .5f, p.y * .5f}, 1};
        });
        return m;
    }
    around(m, 0, arc({.43f, High - .03f}, {.46f, High + .07f}, .5f), 128, 8, false, .8f), around(m, 0, arc({.46f, High + .07f}, {.70f, High + .32f}, .22f), 128, 12, false, .8f);
    around(m, 0, {{.40f, High + .32f}, {.735f, High + .32f}, {.75f, High + .335f}, {.75f, High + .345f}, {.75f, High + .57f}, {.75f, High + .58f}, {.735f, High + .6f}, {.72f, High + .6f}, {0, High + .6f}}, 128, 24, true, .92f);
    return m;
}
static Mesh floor_(bool under_column) {                     // cinco metros de lado, em pedras de 1,25 m; a face de cima fica em z = 0
    Mesh m;
    use_rock(m, {.80f, .74f, .64f}, {.47f, .41f, .35f}, .55f);
    sheet(m, 0, 144, 144, [&](float u, float v) {
        const float x = u * 5 - 2.5f, y = v * 5 - 2.5f, gx = u * 4, gy = v * 4;
        const int i = int(std::floor(std::clamp(gx, 0.f, 3.999f))), j = int(std::floor(std::clamp(gy, 0.f, 3.999f)));
        const float dx = .5f - std::fabs(gx - float(i) - .5f), dy = .5f - std::fabs(gy - float(j) - .5f), edge = std::min(dx, dy) * 1.25f, stone = smooth(.004f, .035f, edge);
        const float lean = (chance(i, j, 3) - .5f) * .012f * (gx - float(i) - .5f) + (chance(i, j, 4) - .5f) * .012f * (gy - float(j) - .5f), z = stone * (.028f + lean + .012f * chance(i, j, 5) + .004f * worn({x * 2, y * 2, float(i + j)})) - .04f;
        const float far = std::max(std::fabs(x), std::fabs(y)) - .8f;
        return Spot{{x, y, z}, {x * .5f + chance(i, j, 1), y * .5f + chance(i, j, 2)}, (.45f + .55f * stone) * (.82f + .18f * chance(i, j, 6)) * (under_column ? .45f + .55f * smooth(-.1f, .9f, far) : 1)};
    });
    return m;
}
static Mesh brazier() {                                     // um metro e dez; bronze, com brasa acesa
    Mesh m;
    m.materials = {{.name = "bronze", .color = {.72f, .43f, .20f, 1}, .rough = .38f, .metal = 1}, {.name = "brasa", .color = {.05f, .03f, .02f, 1}, .rough = 1, .metal = 0, .glow = {5, .95f, .13f}}};
    around(m, 0, {{.30f, 0}, {.30f, .03f}, {.27f, .06f}, {.12f, .10f}, {.06f, .16f}, {.045f, .3f}}, 64, 30);
    around(m, 0, arc({.045f, .3f}, {.045f, .4f}, .6f), 64, 12), around(m, 0, {{.045f, .4f}, {.04f, .6f}, {.05f, .72f}, {.09f, .76f}}, 64, 12);
    around(m, 0, {{.09f, .76f}, {.25f, .80f}, {.38f, .89f}, {.44f, 1.02f}, {.47f, 1.04f}, {.47f, 1.06f}, {.44f, 1.06f}, {.40f, 1.0f}}, 96, 42);
    sheet(m, 1, 48, 14, [](float u, float v) {
        const float a = u * Turn, r = .42f * (1 - v);
        const Vec3 p{std::cos(a) * r, std::sin(a) * r, 0};
        const float lump = worn({p.x * 12, p.y * 12, 1});
        return Spot{{p.x, p.y, 1.0f + .07f * smooth(0, .6f, v) + lump * .05f * smooth(0, .2f, v)}, {p.x, p.y}, 1};
    });
    return m;
}

Ruins build_ruins() {
    Ruins r;
    r.meshes = {column(0, 0), column(3.3f, 1), column(1.7f, 2), floor_(true), floor_(false), brazier()};
    for (int row = 0; row < 50; row++) {
        const float y = float(row) * 5;
        for (int k = 0; k < 20; k++) {
            const float x = float(k < 10 ? -5 - 5 * (9 - k) : 5 + 5 * (k - 10)), luck = chance(k, row, 8);
            const bool beside_avenue = k == 9 || k == 10;
            const int kind = luck < (beside_avenue ? .82f : .68f) ? 0 : luck < .88f ? 1 : 2;
            r.places.push_back({kind, x, y, 90 * std::floor(chance(k, row, 9) * 4), kind ? .85f + .3f * chance(k, row, 10) : 1});
            r.places.push_back({3, x, y, 90 * std::floor(chance(k, row, 11) * 4), 1});
        }
        r.places.push_back({4, 0, y, 90 * std::floor(chance(70, row, 11) * 4), 1});
        if (row % 3 == 1) for (float x : {-2.9f, 2.9f}) r.places.push_back({5, x, y + 2.5f, 0, 1});
    }
    return r;
}
