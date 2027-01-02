// SPDX-License-Identifier: MIT
// As medidas do ar são as de Hillaire, "A Scalable and Production Ready Sky and Atmosphere Rendering Technique" (2020). A luz em volta, em nove
// números, é a de Ramamoorthi e Hanrahan, "An Efficient Representation for Irradiance Environment Maps" (2001).
#include "sky.h"

namespace scenes {
static constexpr float Pi = 3.14159265f, Earth = 6360e3f, Edge = 6460e3f, Power = 20;
static const Vec3 Air{5.802e-6f, 13.558e-6f, 33.1e-6f}, Ozone{.65e-6f, 1.881e-6f, .085e-6f};
static constexpr float Dust = 5.2e-6f, DustLost = 5.8e-6f;

static Vec3 times(Vec3 a, Vec3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
static Vec3 fade(Vec3 a) { return {std::exp(-a.x), std::exp(-a.y), std::exp(-a.z)}; }
static float leave(Vec3 p, Vec3 d, float r) { const float b = dot(p, d), c = dot(p, p) - r * r, q = b * b - c; return q < 0 ? -1 : -b + std::sqrt(q); }
struct Thick { float air, dust, ozone; };
static Thick at(Vec3 p) { const float h = std::max(0.f, length(p) - Earth); return {std::exp(-h / 8000), std::exp(-h / 1200), std::max(0.f, 1 - std::fabs(h - 25000) / 15000)}; }
static Vec3 lost(Thick t) { return Air * t.air + Vec3{DustLost, DustLost, DustLost} * t.dust + Ozone * t.ozone; }
static Vec3 through(Vec3 p, Vec3 d) {                       // quanto da luz de fora chega a `p` vindo de `d`
    const float b = dot(p, d);
    if (b < 0 && dot(p, p) - b * b < Earth * Earth) return {};
    const float step = leave(p, d, Edge) / 10;
    Vec3 sum;
    for (int i = 0; i < 10; i++) sum += lost(at(p + d * ((float(i) + .5f) * step))) * step;
    return fade(sum);
}
static Vec3 sky_color(Vec3 d, Vec3 sun) {
    const Vec3 eye{0, 0, Earth + 300};
    const float end = leave(eye, d, Edge), m = dot(d, sun), g = .78f;
    const float air = 3 / (16 * Pi) * (1 + m * m), dust = 3 / (8 * Pi) * (1 - g * g) * (1 + m * m) / ((2 + g * g) * std::pow(1 + g * g - 2 * g * m, 1.5f));
    Vec3 sum, depth;
    float from = 0;
    for (int i = 0; i < 28; i++) {
        const float to = end * std::pow(float(i + 1) / 28, 2.f), step = to - from;
        const Vec3 p = eye + d * (from + step / 2);
        const Thick t = at(p);
        const Vec3 here = lost(t) * step, seen = fade(depth + here * .5f), lit = through(p, sun);
        const float again = .055f * std::clamp(sun.z * 3 + .55f, 0.f, 1.f);                    // o que bate mais de uma vez
        const Vec3 bounce = Vec3{again, again, again} * .5f + lit * (again * .9f);
        sum += times(seen, times(Air * t.air, lit * air + bounce) + times(Vec3{Dust, Dust, Dust} * t.dust, lit * dust + bounce)) * step;
        depth += here, from = to;
    }
    return sum * Power;
}

void Sky::compute(float hour) {
    const float turn = (hour - 12) / 12 * Pi, lean = .42f;   // o sol nasce a leste (+x), passa ao sul e se põe a oeste
    const Vec3 sun = normalize(Vec3{-std::sin(turn), -std::cos(turn) * std::sin(lean) - .12f, std::cos(turn) * std::cos(lean)});
    night = std::clamp((-sun.z + .02f) / .16f, 0.f, 1.f), from = std::atan2(sun.y, sun.x);
    parallel(size_t(Up), [&](size_t a, size_t b) {
        for (size_t y = a; y < b; y++) for (int x = 0; x < Around; x++) {
            const float v = float(y) / float(Up - 1), high = v * v * Pi / 2, side = float(x) / float(Around - 1) * Pi, flat = from + side;
            const Vec3 c = sky_color({std::cos(high) * std::cos(flat), std::cos(high) * std::sin(flat), std::sin(high) + 1e-4f}, sun) + Vec3{.0022f, .0036f, .0075f} * night;
            table[y * Around + size_t(x)] = {c.x, c.y, c.z, 0};
        }
    }, 1);
    const Vec3 sunlight = through({0, 0, Earth + 10}, normalize(Vec3{sun.x, sun.y, std::max(sun.z, -.005f)})) * (Power * std::clamp((sun.z + .015f) / .05f, 0.f, 1.f));
    const Vec3 moon = normalize(Vec3{-.45f, -.5f, .62f}), moonlight = Vec3{.030f, .042f, .066f} * std::clamp((night - .55f) / .45f, 0.f, 1.f);
    const bool by_sun = night < .55f;
    to_light = by_sun ? normalize(Vec3{sun.x, sun.y, std::max(sun.z, .012f)}) : moon, light = by_sun ? sunlight : moonlight;

    for (auto& c : around) c = {};
    const Vec3 ground = times(light * std::max(to_light.z, 0.f), {.09f, .10f, .055f}) * (1 / Pi);
    constexpr int N = 24;
    Vec3 above;
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < N; i++) for (int j = 0; j < 2 * N; j++) {
        const float z = 1 - (float(i) + .5f) * 2 / N, a = (float(j) + .5f) * Pi / N, r = std::sqrt(1 - z * z), solid = 4 * Pi / (2 * N * N);
        const Vec3 d{r * std::cos(a), r * std::sin(a), z};
        if (pass == 0) { if (z > 0) above += look(d) * (z * solid); continue; }                // antes, quanto do céu o chão recebe para devolver
        const Vec3 c = (z > 0 ? look(d) : ground + times(above, {.09f, .10f, .055f}) * (1 / Pi)) * solid;
        const float k[9] = {.282095f, .488603f * d.y, .488603f * d.z, .488603f * d.x, 1.092548f * d.x * d.y, 1.092548f * d.y * d.z, .315392f * (3 * d.z * d.z - 1), 1.092548f * d.x * d.z, .546274f * (d.x * d.x - d.y * d.y)};
        for (int q = 0; q < 9; q++) around[q] += c * (k[q] * (q == 0 ? 1.f : q < 4 ? 2.f / 3 : .25f));   // já dividido por pi: vezes a cor dá o que se vê
    }
}
Vec3 Sky::look(Vec3 d) const {
    const float high = std::asin(std::clamp(d.z, 0.f, 1.f)), y = std::sqrt(high / (Pi / 2)) * float(Up - 1);
    float side = std::fabs(std::atan2(d.y, d.x) - from);
    if (side > Pi) side = 2 * Pi - side;
    const float x = side / Pi * float(Around - 1);
    const int ix = std::min(int(x), Around - 2), iy = std::min(int(y), Up - 2);
    const float u = x - float(ix), v = y - float(iy);
    const auto get = [&](int a, int b) { return table[size_t(iy + b) * Around + size_t(ix + a)]; };
    const Vec4 c = (get(0, 0) * (1 - u) + get(1, 0) * u) * (1 - v) + (get(0, 1) * (1 - u) + get(1, 1) * u) * v;
    return {c.x, c.y, c.z};
}
Vec3 Sky::on(Vec3 n) const {
    Vec3 c = around[0] * .282095f;
    c += around[1] * (.488603f * n.y) + around[2] * (.488603f * n.z) + around[3] * (.488603f * n.x) + around[4] * (1.092548f * n.x * n.y) + around[5] * (1.092548f * n.y * n.z);
    c += around[6] * (.315392f * (3 * n.z * n.z - 1)) + around[7] * (1.092548f * n.x * n.z) + around[8] * (.546274f * (n.x * n.x - n.y * n.y));
    return {std::max(c.x, 0.f), std::max(c.y, 0.f), std::max(c.z, 0.f)};
}
}  // namespace scenes
