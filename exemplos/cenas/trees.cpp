// SPDX-License-Identifier: MIT
// As árvores: a de folha larga e o pinheiro, crescidos galho a galho a partir de um sorteio.
#include "world.h"

namespace scenes {
Model since(const Shape& s, size_t from) {
    Model m{uint32_t(from), uint32_t(s.i.size() - from), {}, 0};
    Vec3 low{1e9f, 1e9f, 1e9f}, high = -low;
    for (size_t k = from; k < s.i.size(); k++) { const Vec3 p = s.v[s.i[k]].p; for (int a = 0; a < 3; a++) low[a] = std::min(low[a], p[a]), high[a] = std::max(high[a], p[a]); }
    m.middle = (low + high) * .5f, m.radius = length(high - low) * .5f;
    return m;
}

struct Tip { Vec3 p, d; };
static void grow(Shape& s, Dice& dice, Vec3 p, Vec3 d, float length, float radius, int level, float tall, bool twigs, std::vector<Tip>& tips) {
    const int steps = level == 0 ? 6 : 4;
    std::vector<Vec3> path{p};
    std::vector<float> wide{radius * (level == 0 ? 1.45f : 1)};
    Vec3 dir = d;
    for (int i = 1; i <= steps; i++) {
        dir = normalize(dir + dice.around() * (level == 0 ? .07f : .2f) + Vec3{0, 0, level == 0 ? .05f : .10f});
        p += dir * (length / float(steps));
        path.push_back(p), wide.push_back(radius * (1 - .48f * float(i) / float(steps)));
    }
    s.look.sway = level == 0 ? 0 : std::min(1.f, p.z / tall) * .25f;
    if (level < 3 || twigs) s.tube(path, wide, level == 0 ? 10 : level == 1 ? 7 : 4);
    if (level >= 2) for (int i = level == 2 ? steps : 2; i <= steps; i++) tips.push_back({path[size_t(i)], dir});
    if (level == 3) return;
    const int children = level == 0 ? 5 : 4;
    const float start = dice.in(0, 6.28f);
    for (int c = 0; c < children; c++) {
        const float t = level == 0 ? .52f + .48f * float(c) / float(children - 1) : .35f + .65f * float(c) / float(children - 1);
        const float at = t * float(steps);
        const int k = std::min(int(at), steps - 1);
        const Vec3 from = lerp(path[size_t(k)], path[size_t(k) + 1], at - float(k));
        const Vec3 side = normalize(cross(dir, std::fabs(dir.z) > .9f ? Vec3{1, 0, 0} : Vec3{0, 0, 1})), other = cross(dir, side);
        const float a = start + float(c) * 2.4f, open = c == children - 1 && level == 0 ? .25f : dice.in(.75f, 1.15f);
        const Vec3 out = normalize(dir * std::cos(open) + (side * std::cos(a) + other * std::sin(a)) * std::sin(open));
        grow(s, dice, from, out, length * dice.in(.58f, .76f) * (level == 0 ? 1.05f : 1), wide[size_t(k)] * dice.in(.5f, .64f), level + 1, tall, twigs, tips);
    }
}
Model leafy_tree(Shape& s, uint32_t seed, float tall, int leaves, float leaf, bool twigs) {
    const size_t from = s.i.size();
    Dice dice(seed);
    std::vector<Tip> tips;
    s.at = {}, s.look = {0x6B5B4A, .95f, Material::Bark};
    grow(s, dice, {0, 0, -.3f}, {0, 0, 1}, tall * .42f, tall * .034f, 0, tall, twigs, tips);
    Vec3 middle;
    for (auto& t : tips) middle += t.p;
    middle = middle * (1 / float(tips.size()));
    float far = .1f;
    for (auto& t : tips) far = std::max(far, length(t.p - middle));
    Dice loose(seed + 77);
    for (int i = 0; i < leaves; i++) {
        const Tip& t = tips[size_t(loose.next() * float(tips.size())) % tips.size()];
        const Vec3 p = t.p + loose.around() * (std::cbrt(loose.next()) * tall * .085f), out = normalize(p - middle + Vec3{0, 0, far * .25f});
        const float deep = std::clamp(length(p - middle) / far, 0.f, 1.1f);
        const Vec3 along = normalize(loose.around() + out * .5f - Vec3{0, 0, .45f}), side = normalize(cross(along, out + loose.around() * .5f));
        s.look = {blend(0x4C6B22, 0x7E9A35, loose.next() * .8f + deep * .2f), .55f, Material::Leaf, .35f + .4f * loose.next(), .30f + .70f * deep * deep * std::clamp(.72f + .3f * out.z, .4f, 1.f)};
        s.leaf(p, along, side, normalize(cross(side, along) * .35f + out), leaf * loose.in(.75f, 1.3f), leaf * loose.in(.42f, .6f));
    }
    return since(s, from);
}
Model pine_tree(Shape& s, uint32_t seed, float tall, int leaves, float leaf) {
    const size_t from = s.i.size();
    Dice dice(seed);
    s.at = {}, s.look = {0x5A4334, .95f, Material::Bark};
    std::vector<Vec3> path;
    std::vector<float> wide;
    for (int i = 0; i <= 5; i++) { const float t = float(i) / 5; path.push_back({dice.in(-.06f, .06f), dice.in(-.06f, .06f), t * tall - .3f * (1 - t)}), wide.push_back(tall * .017f * (1 - t * .93f)); }
    s.tube(path, wide, 7);
    const int rings = int(tall * 2.6f);
    const int each = std::max(1, leaves / (rings * 7 * 2));
    for (int r = 0; r < rings; r++) {
        const float t = std::pow(float(r) / float(rings - 1), .9f), z = tall * (.10f + .885f * t), reach = tall * .235f * std::pow(1 - t, .82f) + .12f;
        const float start = dice.in(0, 6.28f);
        for (int b = 0; b < 7; b++) {
            const float a = start + float(b) * .8976f + dice.in(-.25f, .25f), long_ = reach * dice.in(.72f, 1.12f);
            const Vec3 out{std::cos(a), std::sin(a), 0}, side{-out.y, out.x, 0};
            const float drop = -.18f - .42f * (1 - t);
            const auto spot = [&](float u) { return Vec3{0, 0, z} + out * (long_ * u) + Vec3{0, 0, long_ * (drop * u + .38f * u * u)}; };
            s.look = {0x4A3A2C, .95f, Material::Bark, .15f, .5f};
            if (leaf < .5f) s.tube({spot(0), spot(.5f), spot(.95f)}, {.022f, .014f, .004f}, 3);
            for (int k = 0; k < each * 2; k++) {
                const float u = .16f + .84f * (float(k) + dice.next()) / float(each * 2), hand = k % 2 ? 1.f : -1.f;
                const Vec3 along = normalize(out * dice.in(.55f, 1.f) + side * (hand * dice.in(.5f, 1.05f)) + Vec3{0, 0, dice.in(-.38f, .02f) + 1.5f * t * t * t}), up = normalize(Vec3{0, 0, 1} + out * .55f + dice.around() * .3f);
                s.look = {blend(0x2C4A2A, 0x54713A, dice.next() * .6f + u * .4f), .6f, Material::Leaf, .15f + .3f * u, .22f + .78f * u * (.55f + .45f * t)};
                s.leaf(spot(u), along, normalize(cross(up, along)), up, leaf * dice.in(.75f, 1.2f) * (1.15f - .5f * u), leaf * .30f);
            }
        }
    }
    return since(s, from);
}
}  // namespace scenes
