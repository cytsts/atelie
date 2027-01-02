// SPDX-License-Identifier: MIT
#include "atelie/hidden.h"

#include <bit>

namespace atelie {
// As folgas, iguais às de shaders/HiddenChoose.comp.fsl: um pouco de tela em volta do retângulo, e a caixa um pouco mais perto do que está.
static constexpr float Edge = 1.f / 2048, Closer = .999f;

Box box_of(const std::vector<Point>& points) {
    if (points.empty()) return {};
    Box b{points[0].p, points[0].p};
    for (const Point& q : points) for (int k = 0; k < 3; k++) b.low[k] = std::min(b.low[k], q.p[k]), b.high[k] = std::max(b.high[k], q.p[k]);
    return b;
}
Sight sight(Vec3 eye, Vec3 to, float lens, float near, float width, float height) {
    Sight s;
    s.eye = eye, s.front = normalize(to), s.right = normalize(std::fabs(s.front.z) > .9999f ? Vec3{1, 0, 0} : cross(s.front, {0, 0, 1})), s.up = cross(s.right, s.front);
    s.wide = std::tan(lens * 3.14159265f / 360), s.tall = s.wide * height / width, s.near = near;
    return s;
}
bool project(const Box& box, const Affine& at, const Sight& s, Patch& out) {
    float left = INFINITY, right = -INFINITY, low = INFINITY, high = -INFINITY, nearest = INFINITY;
    for (int k = 0; k < 8; k++) {
        const Vec3 d = at.apply({k & 1 ? box.high.x : box.low.x, k & 2 ? box.high.y : box.low.y, k & 4 ? box.high.z : box.low.z}) - s.eye;
        const float z = dot(d, s.front);
        if (!(z > s.near)) return false;
        const float x = dot(d, s.right) / (s.wide * z), y = dot(d, s.up) / (s.tall * z);
        left = std::min(left, x), right = std::max(right, x), low = std::min(low, y), high = std::max(high, y), nearest = std::min(nearest, z);
    }
    const auto on_screen = [](float v) { return std::clamp(v, 0.f, 1.f); };
    out = {on_screen(.5f + .5f * left - Edge), on_screen(.5f - .5f * high - Edge), on_screen(.5f + .5f * right + Edge), on_screen(.5f - .5f * low + Edge), s.near / (nearest * Closer)};
    return true;
}

Pyramid pyramid_for(int screen_width, int screen_height) {
    Pyramid p;
    p.screen_width = std::max(screen_width, 1), p.screen_height = std::max(screen_height, 1), p.width = (p.screen_width + 1) / 2, p.height = (p.screen_height + 1) / 2;
    p.levels.resize(size_t(std::bit_width(unsigned(std::max(p.width, p.height) - 1))) + 1);
    return p;
}
Pyramid build_pyramid(const float* depth, int width, int height, int samples) {
    Pyramid p = pyramid_for(width, height);
    p.levels[0].resize(size_t(p.width) * size_t(p.height));
    for (int y = 0; y < p.height; y++) for (int x = 0; x < p.width; x++) {
        float far = 1;
        for (int v = 2 * y; v <= std::min(2 * y + 1, height - 1); v++) for (int u = 2 * x; u <= std::min(2 * x + 1, width - 1); u++)
            for (int k = 0; k < samples; k++) far = std::min(far, depth[(size_t(v) * size_t(width) + size_t(u)) * size_t(samples) + size_t(k)]);
        p.levels[0][size_t(y) * size_t(p.width) + size_t(x)] = far;
    }
    for (int n = 1; n < int(p.levels.size()); n++) {
        p.levels[size_t(n)].resize(size_t(p.wide(n)) * size_t(p.tall(n)));
        for (int y = 0; y < p.tall(n); y++) for (int x = 0; x < p.wide(n); x++) {
            const int x1 = std::min(2 * x + 1, p.wide(n - 1) - 1), y1 = std::min(2 * y + 1, p.tall(n - 1) - 1);
            p.levels[size_t(n)][size_t(y) * size_t(p.wide(n)) + size_t(x)] = std::min({p.at(n - 1, 2 * x, 2 * y), p.at(n - 1, x1, 2 * y), p.at(n - 1, 2 * x, y1), p.at(n - 1, x1, y1)});
        }
    }
    return p;
}
Cover cover(const Patch& patch, const Pyramid& p) {
    const auto point = [](float v, int size) { return std::clamp(int(v * float(size)), 0, size - 1) / 2; };  // o ponto da tela, e o do nível 0 que o guarda
    Cover c{0, point(patch.left, p.screen_width), point(patch.top, p.screen_height), point(patch.right, p.screen_width), point(patch.bottom, p.screen_height)};
    while ((c.x1 >> c.level) - (c.x0 >> c.level) > 1 || (c.y1 >> c.level) - (c.y0 >> c.level) > 1) c.level++;
    c.x0 >>= c.level, c.y0 >>= c.level, c.x1 >>= c.level, c.y1 >>= c.level;
    return c;
}
bool covered(const Pyramid& p, const Patch& patch) {
    const Cover c = cover(patch, p);
    return patch.depth < std::min({p.at(c.level, c.x0, c.y0), p.at(c.level, c.x1, c.y0), p.at(c.level, c.x0, c.y1), p.at(c.level, c.x1, c.y1)});
}
}  // namespace atelie
