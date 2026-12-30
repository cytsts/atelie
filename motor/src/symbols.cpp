// SPDX-License-Identifier: MIT
// Quanto cada símbolo cobre um ponto. `u` e `v` vão de 0 a 1; `x` e `y` são os mesmos, em pontos da tela.
#include <algorithm>
#include <cmath>
#include <span>

#include "atelie/base.h"
#include "atelie/brush.h"

namespace atelie {
namespace {
float square(float x) { return x * x; }
float smooth(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }
bool in_disc(float u, float v, float center_u, float center_v, float radius) { return std::hypot(u - center_u, v - center_v) <= radius; }
bool in_box(float x, float y, float width, float height, float radius) {
    if (x < 0 || y < 0 || x > width || y > height) return false;
    const float dx = std::max({radius - x, x - (width - radius), 0.f}), dy = std::max({radius - y, y - (height - radius), 0.f});
    return dx * dx + dy * dy <= radius * radius;
}
bool in_polygon(std::span<const Vec2> points, float u, float v) {
    bool inside = false;
    for (size_t i = 0, before = points.size() - 1; i < points.size(); before = i++) {
        const Vec2 a = points[i], b = points[before];
        if ((a.y > v) != (b.y > v) && u < (b.x - a.x) * (v - a.y) / (b.y - a.y) + a.x) inside = !inside;
    }
    return inside;
}
bool in_mouse(float u, float v, bool right) {
    if (!in_box(u - .2f, v - .06f, .6f, .88f, .28f)) return false;
    if (!in_box(u - .27f, v - .13f, .46f, .74f, .21f) || std::fabs(v - .46f) < .035f || (v < .46f && std::fabs(u - .5f) < .035f)) return true;
    return v < .46f && (u > .5f) == right;                  // o botão que se aperta fica cheio
}
bool in_sun(float u, float v) {                             // oito raios finos em volta do disco
    const float dx = u - .5f, dy = v - .5f, far = std::hypot(dx, dy), step = 3.14159265f / 4, angle = std::atan2(dy, dx);
    const float from_ray = angle - std::floor(angle / step + .5f) * step;
    return far <= .23f || (far >= .32f && far <= .48f && std::fabs(std::sin(from_ray)) * far <= .045f);
}
bool in_cloud(float u, float v) {
    return in_disc(u, v, .26f, .60f, .20f) || in_disc(u, v, .50f, .42f, .27f) || in_disc(u, v, .76f, .58f, .21f) || in_box(u - .10f, v - .56f, .80f, .24f, .12f);
}
bool in_house(float u, float v) {
    static const Vec2 roof[] = {{.50f, .06f}, {.98f, .50f}, {.88f, .60f}, {.50f, .25f}, {.12f, .60f}, {.02f, .50f}};
    static const Vec2 walls[] = {{.50f, .33f}, {.82f, .62f}, {.82f, .94f}, {.18f, .94f}, {.18f, .62f}};
    const bool door = std::fabs(u - .5f) <= .09f && v >= .64f;
    return in_polygon(roof, u, v) || (in_polygon(walls, u, v) && !door);
}
}  // namespace

float coverage(Symbol which, float u, float v, float width, float height, float radius) {
    static const Vec2 arrow[] = {{.50f, .02f}, {.86f, .94f}, {.50f, .74f}, {.14f, .94f}};
    const float x = u * width, y = v * height, side_u = std::fabs(2 * u - 1), side_v = std::fabs(2 * v - 1);
    switch (which) {
        case Symbol::Diamond: return side_u + side_v <= 1;
        case Symbol::Disc: return square(side_u) + square(side_v) <= 1;
        case Symbol::Ring: { const float far = std::hypot(x - width / 2, y - height / 2); return far <= width / 2 && far >= width / 2 - radius; }        // `radius` é a espessura da linha
        case Symbol::Arrow: return in_polygon(arrow, u, v);
        case Symbol::Sun: return in_sun(u, v);
        case Symbol::Moon: return in_disc(u, v, .46f, .5f, .42f) && !in_disc(u, v, .64f, .42f, .36f);
        case Symbol::Cloud: return in_cloud(u, v);
        case Symbol::House: return in_house(u, v);
        case Symbol::MouseLeft: return in_mouse(u, v, false);
        case Symbol::MouseRight: return in_mouse(u, v, true);
        case Symbol::Shadow: return smooth(1 - square(side_u)) * smooth(1 - square(side_v));
        case Symbol::Glow: {                                // com um grão fino, menor que um tom da tela, para o degradê escuro não sair em faixas
            const float fall = std::max(1 - square(side_u) - square(side_v), 0.f);
            uint32_t n = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u;
            n = (n ^ n >> 13) * 1274126177u;
            return fall * fall + (fall > 0 ? .05f * (float((n ^ n >> 16) & 1023) / 1023 - .5f) : 0);
        }
        case Symbol::Rule: return 1 - std::pow(side_u, 1.8f);
        case Symbol::FadeSide: return square(1 - u);
        case Symbol::FadeTop: return square(1 - v);
        case Symbol::Corner: return std::hypot(width - x, height - y) <= width;
        case Symbol::CornerLine: { const float far = std::hypot(width - x, height - y); return far <= width && far >= width - radius; }
    }
    return 0;
}
}  // namespace atelie
