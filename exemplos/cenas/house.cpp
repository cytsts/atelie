// SPDX-License-Identifier: MIT
// A casa: pedra embaixo, cal por cima, telha de barro e uma varanda. Cada pedra, telha e tábua é uma peça.
// No lugar dela: x no comprimento, frente para -y, z = 0 no piso.
#include "world.h"

namespace scenes {
static constexpr float HalfLong = 3.8f, HalfDeep = 2.7f, Thick = .36f, WallTop = 2.72f, Slope = .72f;
static constexpr uint32_t Lime = 0xE8E0CF, Blue = 0x2F5F86, Timber = 0x6A4A32, Dark = 0x4A3525;
static const Look Limewash{Lime, .93f, Material::Plaster}, Beam{Timber, .8f, Material::Wood}, Paint{Blue, .55f, Material::Wood};
static uint32_t rock_color(Dice& d) { return shade(blend(blend(0x9A9284, 0x7C776E, d.next()), 0xA58F70, d.next() * .45f), d.in(.8f, 1.12f)); }

struct Opening { float x, wide, bottom, top; bool door; };

// Uma parede no próprio lugar: x no comprimento, +y para fora, no meio da grossura.
static void wall(Shape& s, Dice& dice, float half, float stones, const std::vector<Opening>& holes, std::vector<uint32_t>& glass) {  // `stones`: até onde vai a pedra, que dobra a esquina
    std::vector<float> cuts{-half, half};
    for (auto& o : holes) cuts.push_back(o.x - o.wide / 2), cuts.push_back(o.x + o.wide / 2);
    std::sort(cuts.begin(), cuts.end());
    s.look = Limewash;
    for (size_t k = 0; k + 1 < cuts.size(); k++) {
        const float a = cuts[k], b = cuts[k + 1], m = (a + b) / 2;
        const Opening* in = nullptr;
        for (auto& o : holes) if (std::fabs(m - o.x) < o.wide / 2) in = &o;
        const auto part = [&](float low, float high) { if (high > low) s.box({m, 0, (low + high) / 2}, {(b - a) / 2, Thick / 2, (high - low) / 2}); };
        if (!in) part(-.6f, WallTop); else part(-.6f, in->bottom), part(in->top, WallTop);
    }
    for (float z = -.55f; z < .72f;) {                      // as fiadas de pedra do pé
        const float tall = dice.in(.17f, .27f);
        for (float x = -stones - .05f; x < stones + .02f;) {
            float a = x, b = std::min(x + dice.in(.24f, .58f), stones + .05f);
            x = b;
            if (stones + .05f - b < .14f) b = x = stones + .05f;
            for (auto& o : holes) if (z + tall > o.bottom - .06f && b > o.x - o.wide / 2 - .1f && a < o.x + o.wide / 2 + .1f) { if (a < o.x - o.wide / 2 - .1f) b = o.x - o.wide / 2 - .1f; else a = std::max(a, o.x + o.wide / 2 + .1f); }
            if (b - a < .07f) continue;
            s.look = {rock_color(dice), .92f, Material::Stone};
            s.stone({(a + b) / 2, Thick / 2 + .005f, z + tall / 2}, {(b - a) / 2 + .012f, dice.in(.075f, .1f), tall / 2 + .012f}, dice, .07f);
        }
        z += tall;
    }
    for (auto& o : holes) {
        const float a = o.x - o.wide / 2, b = o.x + o.wide / 2, y = Thick / 2 - .03f;
        s.look = Paint;
        for (float x : {a + .04f, b - .04f}) s.box({x, y, (o.bottom + o.top) / 2}, {.05f, .07f, (o.top - o.bottom) / 2}, .008f);
        s.box({o.x, y, o.top - .04f}, {o.wide / 2, .07f, .05f}, .008f);
        if (o.door) {
            for (int k = 0; k < 6; k++) { const float w = (o.wide - .16f) / 6; s.look = {shade(Blue, dice.in(.9f, 1.08f)), .55f, Material::Wood}; s.box({a + .08f + w * (float(k) + .5f), y - .05f, (o.bottom + o.top) / 2 - .02f}, {w / 2 - .004f, .025f, (o.top - o.bottom) / 2 - .04f}, .006f); }
            s.look = Paint;
            for (float z : {o.bottom + .35f, o.top - .4f}) s.box({o.x, y - .015f, z}, {o.wide / 2 - .1f, .02f, .06f}, .006f);
            s.look = {0x2B2B2B, .4f, Material::Plain}, s.box({b - .17f, y + .02f, 1.02f}, {.02f, .03f, .07f}, .006f);
            continue;
        }
        s.look = {rock_color(dice), .9f, Material::Stone}, s.box({o.x, Thick / 2 + .02f, o.bottom - .045f}, {o.wide / 2 + .1f, .11f, .05f}, .012f);
        const size_t from = s.i.size();
        s.look = {0xFFD9A0, .08f, Material::Glass}, s.box({o.x, y - .03f, (o.bottom + o.top) / 2}, {o.wide / 2 - .06f, .006f, (o.top - o.bottom) / 2 - .04f});
        glass.insert(glass.end(), s.i.begin() + std::ptrdiff_t(from), s.i.end()), s.i.resize(from);
        s.look = Paint;
        s.box({o.x, y - .01f, (o.bottom + o.top) / 2}, {.022f, .025f, (o.top - o.bottom) / 2 - .05f});
        for (int k = 1; k < 3; k++) s.box({o.x, y - .01f, o.bottom + (o.top - o.bottom) * float(k) / 3}, {o.wide / 2 - .06f, .02f, .016f});
        for (float side : {-1.f, 1.f}) {                    // as folhas da janela, abertas contra a parede
            const float w = o.wide / 2 - .01f, x = o.x + side * (o.wide / 2 + w / 2 + .03f), h = (o.top - o.bottom) / 2;
            s.look = Paint;
            for (float e : {-1.f, 1.f}) s.box({x + e * (w / 2 - .035f), Thick / 2 + .035f, o.bottom + h}, {.035f, .02f, h}, .005f), s.box({x, Thick / 2 + .035f, o.bottom + h + e * (h - .035f)}, {w / 2, .02f, .035f}, .005f);
            for (float z = o.bottom + .09f; z < o.top - .08f; z += .052f) { s.look = {shade(Blue, dice.in(.86f, 1.06f)), .55f, Material::Wood}; s.box({x, Thick / 2 + .03f, z}, {w / 2 - .06f, .012f, .021f}); }
        }
    }
}

// Uma água do telhado: `eave` é o canto de baixo, `along` corre no beiral e `up` sobe a rampa.
static void tiles(Shape& s, Dice& dice, Vec3 eave, Vec3 along, Vec3 up, float wide, float high) {
    const Vec3 out = normalize(cross(along, up));
    const auto tile = [&](Vec3 foot, float low, float top, bool cover) {
        s.look = {shade(blend(blend(0xB4633E, 0x94503A, dice.next()), dice.next() > .8f ? 0x6B5548 : 0xC98A60, dice.next() * .5f), dice.in(.85f, 1.1f)), .88f, Material::Clay};
        const float turn = dice.in(-.02f, .02f), lift = dice.in(0, .008f);
        const Vec3 way = normalize(up + along * turn + out * (cover ? .045f : .05f));
        const uint32_t k = uint32_t(s.v.size());
        for (int e = 0; e < 2; e++) for (int j = 0; j <= 6; j++) {
            const float a = float(j) / 6 * 3.14159265f, r = e ? top : low;
            const Vec3 n = along * std::cos(a) + out * (std::sin(a) * (cover ? 1.f : -1.f));
            s.point(foot + way * (float(e) * .45f) + n * r + out * ((cover ? .05f : .085f) + lift), n * (cover ? 1.f : -1.f), {float(e) * .45f, a * r});
        }
        for (uint32_t j = 0; j < 6; j++) s.triangle(k + j, k + j + 1, k + j + 8), s.triangle(k + j, k + j + 8, k + j + 7);
    };
    const int columns = int(wide / .205f), rows = int(std::ceil(high / .36f));
    for (int r = 0; r < rows; r++) for (int c = 0; c <= columns; c++) {
        const Vec3 foot = eave + along * ((float(c) + .5f) * wide / float(columns + 1) + dice.in(-.006f, .006f)) + up * (float(r) * .36f - .03f + dice.in(-.008f, .008f));
        tile(foot, .078f, .066f, false);
        if (c < columns) tile(foot + along * (wide / float(columns + 1) / 2) + out * .03f, .086f, .070f, true);
    }
}

static void pile(Shape& s, Dice& dice, Vec3 middle, float hx, float hy, float from, float to) {          // pilar de pedra
    s.look = {0x8D8474, .95f, Material::Stone}, s.box({middle.x, middle.y, (from + to) / 2}, {hx - .05f, hy - .05f, (to - from) / 2});
    for (float z = from; z < to;) {
        const float tall = std::min(dice.in(.15f, .25f), std::max(.1f, to - z));
        for (int side = 0; side < 4; side++) {
            const float half = side % 2 ? hy : hx, off = side % 2 ? hx : hy, sign = side < 2 ? 1.f : -1.f;
            for (float x = -half; x < half - .03f;) {
                float b = std::min(x + dice.in(.2f, .42f), half);
                if (half - b < .12f) b = half;
                s.look = {rock_color(dice), .93f, Material::Stone};
                const float m = (x + b) / 2, h = (b - x) / 2 + .01f;
                const Vec3 at = side % 2 ? Vec3{sign * (off - .05f), m, z + tall / 2} : Vec3{m, sign * (off - .05f), z + tall / 2};
                s.stone(middle + at, side % 2 ? Vec3{.085f, h, tall / 2 + .01f} : Vec3{h, .085f, tall / 2 + .01f}, dice, .08f);
                x = b;
            }
        }
        z += tall;
    }
}

void build_house(Shape& s, const Rigid& at, World& world, std::vector<uint32_t>& glass) {
    Dice dice(5);
    const auto turned = [&](float quarter, Vec3 t) { return at * Rigid{axis_angle({0, 0, 1}, quarter * 1.5707963f), t}; };
    const float in = Thick / 2;
    s.at = turned(2, {0, -HalfDeep + in, 0}), wall(s, dice, HalfLong, HalfLong, {{-.5f, 1.02f, 0, 2.12f, true}, {-2.45f, .95f, .95f, 2.05f, false}, {1.75f, .95f, .95f, 2.05f, false}}, glass);
    s.at = turned(0, {0, HalfDeep - in, 0}), wall(s, dice, HalfLong, HalfLong, {{-1.6f, 1.1f, .95f, 2.05f, false}, {1.5f, 1.1f, .95f, 2.05f, false}}, glass);
    s.at = turned(1, {-HalfLong + in, 0, 0}), wall(s, dice, HalfDeep - Thick, HalfDeep, {{0, 1.0f, .95f, 2.05f, false}}, glass);
    s.at = turned(3, {HalfLong - in, 0, 0}), wall(s, dice, HalfDeep - Thick, HalfDeep, {}, glass);

    s.at = at;
    const float ridge = WallTop + HalfDeep * Slope;
    s.look = Limewash;
    for (float x : {-HalfLong, -HalfLong + Thick, HalfLong - Thick, HalfLong}) {              // os oitões; cada face olha para o seu lado
        const float y = (x == -HalfLong || x == HalfLong - Thick) ? HalfDeep : -HalfDeep;
        s.flat({x, y, WallTop}, {x, -y, WallTop}, {x, 0, ridge}, {x, 0, ridge});
    }

    // o madeiramento
    const float over = .5f, reach = HalfLong + .42f, slant = std::sqrt(1 + Slope * Slope);
    const Vec3 climb_front = Vec3{0, 1, Slope} * (1 / slant), climb_back = Vec3{0, -1, Slope} * (1 / slant);
    for (float side : {-1.f, 1.f}) for (int k = 0; k <= 14; k++) {
        const float x = -reach + .06f + (2 * reach - .12f) * float(k) / 14, y = side * (HalfDeep + (side < 0 ? .12f : over));
        s.look = {shade(Timber, dice.in(.85f, 1.1f)), .85f, Material::Wood};
        s.beam({x, y, WallTop + (HalfDeep - std::fabs(y)) * Slope + .02f}, {x, 0, ridge + .02f}, .07f, .11f);
    }
    s.look = {Dark, .9f, Material::Wood};
    for (float y : {-HalfDeep + .1f, 0.f, HalfDeep - .1f}) s.beam({-reach, y, y == 0 ? ridge - .1f : WallTop + .02f}, {reach, y, y == 0 ? ridge - .1f : WallTop + .02f}, .14f, .16f);
    s.look = {0x7C6248, .9f, Material::Wood, 0, .6f};
    const auto boards = [&](Vec3 a, Vec3 up, float wide, float high) { s.flat(a, a + Vec3{wide, 0, 0}, a + Vec3{wide, 0, 0} + up * high, a + up * high); };
    const Vec3 front{-reach, -HalfDeep - .12f, WallTop - .12f * Slope + .085f}, back{-reach, HalfDeep + over, WallTop - over * Slope + .085f};
    boards(front, climb_front, 2 * reach, (HalfDeep + .12f) * slant), boards(back, climb_back, 2 * reach, (HalfDeep + over) * slant);
    tiles(s, dice, front + Vec3{0, 0, .01f}, {1, 0, 0}, climb_front, 2 * reach, (HalfDeep + .12f) * slant - .05f);
    tiles(s, dice, back + Vec3{2 * reach, 0, .01f}, {-1, 0, 0}, climb_back, 2 * reach, (HalfDeep + over) * slant - .05f);
    for (float x = -reach; x < reach - .1f; x += .36f) {    // a cumeeira
        s.look = {shade(0xA85C3C, dice.in(.8f, 1.12f)), .88f, Material::Clay};
        const float z = ridge + .15f;
        s.tube({{x, 0, z}, {x + .42f, 0, z + .012f}}, {.125f, .112f}, 12);
    }

    // a varanda
    const float deep = 2.15f, low = -HalfDeep - deep, fall = .235f, edge = 2.60f - deep * fall;
    const Vec3 climb_porch = Vec3{0, 1, fall} * (1 / std::sqrt(1 + fall * fall));
    const float run = (deep + .25f) * std::sqrt(1 + fall * fall);
    const Vec3 porch{-reach, low - .25f, edge - .25f * fall + .10f};
    s.look = {0x7C6248, .9f, Material::Wood, 0, .55f}, boards(porch, climb_porch, 2 * reach, run);
    tiles(s, dice, porch + Vec3{0, 0, .01f}, {1, 0, 0}, climb_porch, 2 * reach, run - .1f);
    for (int k = 0; k <= 14; k++) { const float x = -reach + .06f + (2 * reach - .12f) * float(k) / 14; s.look = {shade(Timber, dice.in(.85f, 1.1f)), .85f, Material::Wood}; s.beam(Vec3{x, porch.y, porch.z - .065f}, Vec3{x, -HalfDeep, porch.z - .065f + (deep + .25f) * fall}, .065f, .10f); }
    s.look = {Dark, .85f, Material::Wood}, s.beam({-reach, low, edge - .06f}, {reach, low, edge - .06f}, .15f, .17f);
    for (float x : {-3.7f, -1.3f, 1.3f, 3.7f}) {
        s.look = {Dark, .85f, Material::Wood}, s.box({x, low, (edge - .12f) / 2}, {.075f, .075f, (edge - .12f) / 2}, .012f);
        for (float side : {-1.f, 1.f}) if (std::fabs(x + side * .5f) < 4) s.beam({x + side * .02f, low, edge - .62f}, {x + side * .5f, low, edge - .13f}, .08f, .08f);
        s.look = {rock_color(dice), .9f, Material::Stone}, s.stone({x, low, .05f}, {.15f, .15f, .08f}, dice);
    }
    s.look = {0x8A8172, .95f, Material::Stone}, s.box({0, -HalfDeep - deep / 2 - .1f, -.36f}, {HalfLong + .2f, deep / 2 + .12f, .33f});
    for (float y = low - .14f; y < -HalfDeep - .1f;) {      // o lajeado
        const float w = dice.in(.38f, .56f);
        for (float x = -HalfLong - .18f; x < HalfLong + .1f;) {
            const float l = std::min(dice.in(.45f, .95f), HalfLong + .2f - x);
            s.look = {shade(rock_color(dice), 1.05f), .85f, Material::Stone};
            s.stone({x + l / 2, y + w / 2, -.03f}, {l / 2 + .02f, w / 2 + .02f, .05f}, dice, .04f), x += l;
        }
        y += w;
    }
    for (int k = 0; k < 2; k++) s.look = {rock_color(dice), .9f, Material::Stone}, s.stone({.5f, low - .32f - .34f * float(k), -.18f - .17f * float(k)}, {.85f, .24f, .11f}, dice, .06f, 5);

    pile(s, dice, {HalfLong + .34f, 0, 0}, .40f, .72f, -.7f, 2.3f), pile(s, dice, {HalfLong + .30f, 0, 0}, .34f, .42f, 2.25f, 5.75f);
    s.look = {0x7D776C, .9f, Material::Stone}, s.box({HalfLong + .30f, 0, 5.80f}, {.42f, .50f, .05f}, .015f);

    // o que se usa na varanda: banco, vasos, lenha e o lampião
    s.look = Beam;
    s.box({2.0f, -HalfDeep - .42f, .44f}, {.8f, .17f, .03f}, .01f);
    for (float x : {1.35f, 2.65f}) s.box({x, -HalfDeep - .42f, .2f}, {.035f, .14f, .21f}, .008f);
    for (Vec3 p : {Vec3{-.35f, -HalfDeep - .35f, 0}, Vec3{-3.45f, low + .32f, 0}, Vec3{3.42f, low + .34f, 0}}) {
        s.look = {shade(0xB0603C, dice.in(.85f, 1.1f)), .85f, Material::Clay};
        s.tube({p, p + Vec3{0, 0, .03f}, p + Vec3{0, 0, .18f}, p + Vec3{0, 0, .30f}, p + Vec3{0, 0, .33f}}, {.09f, .10f, .16f, .15f, .17f}, 14);
        for (int k = 0; k < 130; k++) {
            const Vec3 d = normalize(dice.around() + Vec3{0, 0, .9f}), foot = p + Vec3{0, 0, .30f} + d * dice.in(.02f, .26f);
            const bool flower = k % 6 == 0;
            s.look = {flower ? (p.x < 0 ? 0xC4304A : 0xE08A2A) : blend(0x3E6426, 0x74953A, dice.next()), .6f, Material::Leaf, .2f, .75f};
            const Vec3 side = normalize(cross(d, dice.around()));
            s.leaf(foot, d, side, normalize(cross(side, d)), flower ? .06f : .11f, flower ? .055f : .045f);
        }
    }
    for (int row = 0; row < 5; row++) for (int k = 0; k < 9 - row % 2; k++) {
        const Vec3 p{-2.62f + .145f * (float(k) + .5f * float(row % 2)), -HalfDeep - .36f, .075f + .128f * float(row)};
        const float r = dice.in(.058f, .074f), l = dice.in(.19f, .23f);
        s.look = {shade(0x5E4A3A, dice.in(.8f, 1.15f)), .95f, Material::Bark}, s.tube({p - Vec3{0, l, 0}, p + Vec3{0, l, 0}}, {r, r * .95f}, 8);
        s.look = {shade(0xC09A66, dice.in(.8f, 1.05f)), .9f, Material::Wood}, s.tube({p - Vec3{0, l + .001f, 0}, p - Vec3{0, l + .002f, 0}}, {r, .001f}, 8);
    }
    const Vec3 lantern{.5f, low + .75f, 1.86f};
    s.look = {0x2A2724, .5f, Material::Plain};
    s.tube({lantern + Vec3{0, 0, .12f}, lantern + Vec3{0, 0, .40f}}, {.006f, .006f}, 5), s.tube({lantern + Vec3{0, 0, .10f}, lantern + Vec3{0, 0, .17f}}, {.085f, .012f}, 10), s.tube({lantern - Vec3{0, 0, .12f}, lantern - Vec3{0, 0, .09f}}, {.075f, .075f}, 10);
    for (int k = 0; k < 4; k++) { const float a = float(k) * 1.5708f + .4f; s.box(lantern + Vec3{std::cos(a) * .066f, std::sin(a) * .066f, 0}, {.005f, .005f, .11f}); }
    s.look = {0xFFC069, .3f, Material::Glow, 0, 1, .5f}, s.tube({lantern - Vec3{0, 0, .085f}, lantern - Vec3{0, 0, .02f}, lantern + Vec3{0, 0, .06f}}, {.026f, .036f, .008f}, 8);
    world.lamps.push_back({at.apply(lantern), 11, {2.6f, 1.35f, .5f}, .1f, {}, Lamp::Evening});
    world.room_lamps.push_back({at.apply({-.35f, .25f, 1.52f}), 7, {1.5f, .88f, .42f}, .12f, {}, Lamp::Evening}), world.room_lamps.push_back({at.apply({HalfLong - Thick - .75f, 0, .42f}), 7, {1.15f, .47f, .13f}, .30f, {}, Lamp::AllDay});
    const auto window = [&](Vec3 p, Vec3 n) {
        world.lamps.push_back({at.apply(p + n * .1f), 9, {1.25f, .68f, .27f}, .45f, at.r.rotate(n), Lamp::Evening});
        const float under = p.y < 0 && n.y < 0 ? .45f : 1;   // debaixo da varanda se vê menos céu
        world.room_lamps.push_back({at.apply(p - n * (Thick - .05f)), 9, Vec3{1, 1, 1} * under, .45f, at.r.rotate(-n), Lamp::FromSky});
    };
    window({2.45f, -HalfDeep, 1.5f}, {0, -1, 0}), window({-1.75f, -HalfDeep, 1.5f}, {0, -1, 0}), window({-HalfLong, 0, 1.5f}, {-1, 0, 0});
    window({-1.6f, HalfDeep, 1.5f}, {0, 1, 0}), window({1.5f, HalfDeep, 1.5f}, {0, 1, 0});
    s.at = {};
}
}  // namespace scenes
