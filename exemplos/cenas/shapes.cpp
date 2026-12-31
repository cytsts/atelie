// SPDX-License-Identifier: MIT
#include "shapes.h"

namespace scenes {
static uint32_t hash(int x, int y) { uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }
float noise(float x, float y) {
    const float fx = std::floor(x), fy = std::floor(y), u = x - fx, v = y - fy;
    const int ix = int(fx), iy = int(fy);
    const auto corner = [&](int a, int b) { const float t = float(hash(ix + a, iy + b) & 0xFFFF) * (6.2831853f / 65536); return std::cos(t) * (u - float(a)) + std::sin(t) * (v - float(b)); };
    const float s = u * u * u * (u * (u * 6 - 15) + 10), t = v * v * v * (v * (v * 6 - 15) + 10);
    const float low = corner(0, 0) + (corner(1, 0) - corner(0, 0)) * s, high = corner(0, 1) + (corner(1, 1) - corner(0, 1)) * s;
    return (low + (high - low) * t) * 1.41f;
}
float hills(float x, float y, int octaves) {
    float sum = 0, size = .5f;
    for (int i = 0; i < octaves; i++, size *= .5f) { sum += noise(x, y) * size; const float a = x * 1.6f - y * 1.2f, b = x * 1.2f + y * 1.6f; x = a + 13.7f, y = b - 7.1f; }
    return sum;
}
uint32_t shade(uint32_t c, float k) {
    const auto one = [&](int s) { return uint32_t(std::clamp(float((c >> s) & 255) * k, 0.f, 255.f)) << s; };
    return one(16) | one(8) | one(0);
}
uint32_t blend(uint32_t a, uint32_t b, float t) {
    const auto one = [&](int s) { const float x = float((a >> s) & 255), y = float((b >> s) & 255); return uint32_t(std::clamp(x + (y - x) * t, 0.f, 255.f)) << s; };
    return one(16) | one(8) | one(0);
}

static uint32_t byte(float x) { return uint32_t(std::clamp(x, 0.f, 1.f) * 255 + .5f); }
uint32_t Shape::point(Vec3 p, Vec3 n, Vec2 uv) {
    const uint32_t c = ((look.rgb >> 16) & 255) | (look.rgb & 0xFF00) | ((look.rgb & 255) << 16) | (byte(look.rough) << 24);
    v.push_back({at.apply(p), at.r.rotate(n), uv, c, uint32_t(look.material) | (byte(look.sway) << 8) | (byte(look.open) << 16) | (byte(look.glow) << 24)});
    return uint32_t(v.size() - 1);
}
void Shape::flat(Vec3 a, Vec3 b, Vec3 c, Vec3 d) {
    const Vec3 n = normalize(cross(b - a, c - a));
    const float w = length(b - a), h = length(d - a);
    const uint32_t k = point(a, n, {0, 0});
    point(b, n, {w, 0}), point(c, n, {w, h}), point(d, n, {0, h});
    triangle(k, k + 1, k + 2), triangle(k, k + 2, k + 3);
}
void Shape::box(Vec3 m, Vec3 h, float bevel) {
    for (int axis = 0; axis < 3; axis++) for (float side : {-1.f, 1.f}) {
        const int a = (axis + 1) % 3, b = (axis + 2) % 3;
        const auto corner = [&](float x, float y, float in) { Vec3 p; p[axis] = side * (h[axis] - in), p[a] = x, p[b] = y; return m + p; };
        const float x = h[a] - bevel, y = h[b] - bevel;
        const bool along = h[a] >= h[b];                    // o veio da madeira corre no lado mais comprido
        Vec3 n; n[axis] = side;
        const Vec3 p[4] = {corner(-x, -y, 0), corner(x, -y, 0), corner(x, y, 0), corner(-x, y, 0)};
        const uint32_t k = uint32_t(v.size());
        for (auto& q : p) { const Vec3 d = q - m; point(q, n, along ? Vec2{d[a] + m[a], d[b] + m[b] + float(axis) * 3.1f} : Vec2{d[b] + m[b], d[a] + m[a] + float(axis) * 3.1f}); }
        if (side > 0) triangle(k, k + 1, k + 2), triangle(k, k + 2, k + 3); else triangle(k, k + 2, k + 1), triangle(k, k + 3, k + 2);
        if (bevel <= 0) continue;
        for (float other : {-1.f, 1.f}) {                   // a quina entre esta face e as do eixo seguinte
            Vec3 e; e[axis] = side, e[a] = other;
            e = normalize(e);
            Vec3 q[4];
            for (int c = 0; c < 4; c++) { Vec3 o; o[axis] = side * (c == 0 || c == 3 ? h[axis] : h[axis] - bevel), o[a] = other * (c == 0 || c == 3 ? h[a] - bevel : h[a]), o[b] = (c < 2 ? -1.f : 1.f) * (h[b] - bevel * .5f), q[c] = m + o; }
            const uint32_t j = uint32_t(v.size());
            for (auto& o : q) point(o, e, {o[b], 0});
            if (side * other > 0) triangle(j, j + 1, j + 2), triangle(j, j + 2, j + 3); else triangle(j, j + 2, j + 1), triangle(j, j + 3, j + 2);
        }
    }
}
void Shape::beam(Vec3 a, Vec3 b, float wide, float tall) {
    const Rigid before = at;
    const Vec3 d = normalize(b - a);
    const Vec3 side = normalize(std::fabs(d.z) > .95f ? cross(Vec3{0, 1, 0}, d) : cross(Vec3{0, 0, 1}, d)), up = cross(d, side);
    // o giro que leva x, y e z até o rumo, o lado e o alto
    const Quat first = between({1, 0, 0}, d);
    const Vec3 y = first.rotate({0, 1, 0});
    const float turn = std::atan2(dot(y, up), dot(y, side));
    at = before * Rigid{axis_angle(d, -turn) * first, (a + b) * .5f};
    box({}, {length(b - a) / 2, wide / 2, tall / 2}, std::min(wide, tall) * .08f);
    at = before;
}
void Shape::stone(Vec3 m, Vec3 h, Dice& dice, float rough, int cuts) {
    const float a = dice.in(0, 50), b = dice.in(0, 50), small = std::min({h.x, h.y, h.z});
    const auto worn = [&](Vec3 c) {                         // do cubo de -1 a 1 para a pedra
        const Vec3 round = normalize(c);
        const float most = std::max({std::fabs(c.x), std::fabs(c.y), std::fabs(c.z)});
        Vec3 p = lerp(c, round * (most * 1.28f), .42f);
        const float bump = 1 + rough * (noise(round.x * 1.9f + a, round.y * 1.9f + round.z * 2.3f + b) + .5f * noise(round.z * 4.1f + b, round.x * 3.7f - round.y * 4.3f + a)) * (small / std::max(.05f, small));
        return Vec3{p.x * h.x, p.y * h.y, p.z * h.z} * bump;
    };
    for (int axis = 0; axis < 3; axis++) for (float side : {-1.f, 1.f}) {
        const uint32_t k = uint32_t(v.size());
        for (int y = 0; y <= cuts; y++) for (int x = 0; x <= cuts; x++) {
            Vec3 c; c[axis] = side, c[(axis + 1) % 3] = float(x) / float(cuts) * 2 - 1, c[(axis + 2) % 3] = float(y) / float(cuts) * 2 - 1;
            const auto near = [&](int which, float d) { Vec3 q = c; q[(axis + which) % 3] += d; return worn(q); };
            const Vec3 p = worn(c), n = normalize(cross(near(1, .02f) - near(1, -.02f), near(2, .02f) - near(2, -.02f))) * side;
            Vec3 rough_normal = normalize(Vec3{c.x / h.x, c.y / h.y, c.z / h.z} * small);
            point(m + p, normalize(n + rough_normal * .35f), {p[(axis + 1) % 3] + a, p[(axis + 2) % 3] + b});
        }
        for (int y = 0; y < cuts; y++) for (int x = 0; x < cuts; x++) {
            const uint32_t q = k + uint32_t(y * (cuts + 1) + x), up = q + uint32_t(cuts) + 1;
            if (side > 0) triangle(q, q + 1, up + 1), triangle(q, up + 1, up); else triangle(q, up + 1, q + 1), triangle(q, up, up + 1);
        }
    }
}
void Shape::tube(const std::vector<Vec3>& path, const std::vector<float>& radius, int sides) {
    if (path.size() < 2) return;
    const uint32_t k = uint32_t(v.size());
    Vec3 side = normalize(cross(std::fabs(normalize(path[1] - path[0]).z) > .9f ? Vec3{1, 0, 0} : Vec3{0, 0, 1}, path[1] - path[0]));
    float run = 0;
    for (size_t s = 0; s < path.size(); s++) {
        const Vec3 d = normalize(path[std::min(s + 1, path.size() - 1)] - path[s ? s - 1 : 0]);
        side = normalize(side - d * dot(side, d));
        const Vec3 other = cross(d, side);
        if (s) run += length(path[s] - path[s - 1]);
        for (int j = 0; j <= sides; j++) {
            const float a = float(j) / float(sides) * 6.2831853f;
            const Vec3 n = side * std::cos(a) + other * std::sin(a);
            point(path[s] + n * radius[s], n, {run, a * radius[0]});
        }
    }
    for (size_t s = 0; s + 1 < path.size(); s++) for (int j = 0; j < sides; j++) {
        const uint32_t a = k + uint32_t(s * size_t(sides + 1)) + uint32_t(j), b = a + uint32_t(sides) + 1;
        triangle(a, a + 1, b + 1), triangle(a, b + 1, b);
    }
}
void Shape::ball(Vec3 m, float r) {
    std::vector<Vec3> path;
    std::vector<float> wide;
    for (int k = 0; k <= 10; k++) { const float a = float(k) / 10 * 3.14159265f; path.push_back(m - Vec3{0, 0, r * std::cos(a)}), wide.push_back(std::max(r * std::sin(a), .0005f)); }
    const size_t from = v.size();
    tube(path, wide, 16);
    const Vec3 c = at.apply(m);
    for (size_t k = from; k < v.size(); k++) v[k].n = normalize(v[k].p - c);
}
void Shape::leaf(Vec3 foot, Vec3 along, Vec3 side, Vec3 up, float length, float wide) {
    const uint32_t a = point(foot, up, {.5f, 0}), b = point(foot + along * (length * .45f) + side * (wide / 2) + up * (wide * .16f), up, {1, .45f});
    const uint32_t c = point(foot + along * length, up, {.5f, 1}), d = point(foot + along * (length * .45f) - side * (wide / 2) + up * (wide * .16f), up, {0, .45f});
    triangle(a, b, c), triangle(a, c, d);
}
}  // namespace scenes
