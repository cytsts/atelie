// SPDX-License-Identifier: MIT
// O que há dentro da casa: assoalho, mesa posta, prateleira, arca, tapete, cortinas e o fogão de lenha aceso. No lugar dela, como em house.cpp.
#include "world.h"

namespace scenes {
static constexpr float InX = 3.44f, InY = 2.34f;            // as faces de dentro das paredes
static const uint32_t Pine = 0xA47C50, Walnut = 0x6E4A2E, Iron = 0x2A2826;

static void legs(Shape& s, Vec3 m, float x, float y, float top, float wide) { for (float a : {-1.f, 1.f}) for (float b : {-1.f, 1.f}) s.box({m.x + a * x, m.y + b * y, top / 2}, {wide, wide, top / 2}, wide * .15f); }
static void bowl(Shape& s, Vec3 p, float r, float tall, uint32_t color, float rough) {
    s.look = {color, rough, Material::Plain};
    s.tube({p, p + Vec3{0, 0, .004f}, p + Vec3{0, 0, tall * .45f}, p + Vec3{0, 0, tall}, p + Vec3{0, 0, tall + .004f}, p + Vec3{0, 0, tall * .5f}, p + Vec3{0, 0, tall * .3f}}, {r * .4f, r * .5f, r * .88f, r, r * .95f, r * .80f, .001f}, 20);
}
static void jug(Shape& s, Vec3 p, float r, float tall, uint32_t color) {
    s.look = {color, .45f, Material::Plain};
    s.tube({p, p + Vec3{0, 0, tall * .06f}, p + Vec3{0, 0, tall * .35f}, p + Vec3{0, 0, tall * .7f}, p + Vec3{0, 0, tall * .85f}, p + Vec3{0, 0, tall}}, {r * .7f, r * .8f, r, r * .62f, r * .5f, r * .6f}, 18);
    s.tube({p + Vec3{r * .55f, 0, tall * .88f}, p + Vec3{r * 1.25f, 0, tall * .78f}, p + Vec3{r * 1.3f, 0, tall * .5f}, p + Vec3{r * .9f, 0, tall * .3f}}, {r * .11f, r * .12f, r * .11f, r * .09f}, 7);
}
static void curtain(Shape& s, Dice& dice, float x, float wide, bool back) {                              // pano com pregas, preso num varão
    constexpr int Across = 26, Down = 8;
    const float y = back ? InY - .07f : -InY + .07f, phase = dice.in(0, 6);
    const uint32_t k = uint32_t(s.v.size());
    for (int j = 0; j <= Down; j++) for (int i = 0; i <= Across; i++) {
        const float u = float(i) / Across, v = float(j) / Down, fold = std::sin(u * 26 + phase + std::sin(v * 3 + phase) * .5f), slope = std::cos(u * 26 + phase);
        s.look = {shade(0xE9DEC6, .93f + .07f * fold), .95f, Material::Leaf, v * .25f, .85f + .15f * fold};
        s.point({x + (u - .5f) * wide * (.86f + .14f * v), y + fold * .022f * (.6f + .5f * v), 2.16f - 1.32f * v}, normalize(Vec3{-slope * .6f, back ? -1.f : 1.f, 0}), {.2f, v});
    }
    for (uint32_t j = 0; j < Down; j++) for (uint32_t i = 0; i < Across; i++) { const uint32_t a = k + j * (Across + 1) + i, b = a + Across + 1; s.triangle(a, a + 1, b + 1), s.triangle(a, b + 1, b); }
}

void furnish(Shape& s, const Rigid& at) {
    Dice dice(31);
    s.at = at;
    s.look = {0x2A2018, .95f, Material::Wood}, s.box({0, 0, -.07f}, {InX + .06f, InY + .06f, .04f});
    for (float y = -InY - .05f; y < InY + .05f;) {          // assoalho: tábuas largas, de comprimentos diferentes
        const float w = dice.in(.15f, .21f);
        for (float x = -InX - .05f - dice.in(0, 1.2f); x < InX + .05f;) {
            const float l = dice.in(1.5f, 2.9f), a = std::max(x, -InX - .05f), b = std::min(x + l, InX + .05f);
            if (b > a) s.look = {shade(blend(0x8A6238, 0x9E7547, dice.next()), dice.in(.85f, 1.08f)), .48f, Material::Wood}, s.box({(a + b) / 2, y + w / 2, -.01f}, {(b - a) / 2 - .0015f, w / 2 - .0015f, .015f}, .003f);
            x += l;
        }
        y += w;
    }
    s.look = {Walnut, .6f, Material::Wood};
    for (float y : {-InY + .012f, InY - .012f}) s.box({0, y, .07f}, {InX, .012f, .065f}, .004f);
    for (float x : {-InX + .012f, InX - .012f}) s.box({x, 0, .07f}, {.012f, InY, .065f}, .004f);

    // a mesa, os bancos e o que está em cima
    const Vec3 table{-.35f, .25f, 0};
    for (int k = 0; k < 5; k++) s.look = {shade(Pine, dice.in(.86f, 1.08f)), .5f, Material::Wood}, s.box({table.x, table.y - .36f + .18f * float(k), .75f}, {.95f, .088f, .022f}, .005f);
    s.look = {shade(Pine, .8f), .6f, Material::Wood}, legs(s, table, .82f, .34f, .73f, .04f);
    for (float y : {-.34f, .34f}) s.box({table.x, table.y + y, .67f}, {.80f, .015f, .05f}, .004f);
    for (float y : {-.74f, .74f}) { s.look = {shade(Pine, dice.in(.8f, .95f)), .55f, Material::Wood}; s.box({table.x, table.y + y, .44f}, {.82f, .14f, .02f}, .006f), legs(s, {table.x, table.y + y, 0}, .66f, .09f, .42f, .025f); }
    s.look = {0xC9B48A, .95f, Material::Plaster}, s.box({table.x, table.y, .7745f}, {.60f, .17f, .0022f});  // caminho de mesa
    s.look = {0xA8452F, .95f, Material::Plaster};
    for (float x : {-.53f, -.49f, .49f, .53f}) s.box({table.x + x, table.y, .7755f}, {.009f, .17f, .0022f});
    const float top = .7775f;
    bowl(s, {table.x + .05f, table.y, top}, .15f, .085f, 0xD9CDB4, .4f);
    for (int k = 0; k < 9; k++) {                           // laranjas e limões
        const float a = float(k) * 2.4f, r = k < 7 ? .072f : .02f;
        s.look = {k % 4 == 1 ? 0x8FA03Au : 0xD9822Bu, .45f, Material::Plain};
        s.ball({table.x + .05f + std::cos(a) * r, table.y + std::sin(a) * r, top + (k < 7 ? .072f : .125f)}, .038f);
    }
    jug(s, {table.x - .38f, table.y + .07f, top}, .075f, .24f, 0x3E5F7A);
    for (Vec2 p : {Vec2{.52f, -.18f}, Vec2{-.62f, .20f}, Vec2{-.30f, -.22f}}) {
        s.look = {0xDED5C2, .35f, Material::Plain}, s.tube({{table.x + p.x, table.y + p.y, top}, {table.x + p.x, table.y + p.y, top + .012f}, {table.x + p.x, table.y + p.y, top + .010f}}, {.07f, .115f, .001f}, 24);
        s.look = {0x7F9A9A, .4f, Material::Plain};
        const Vec3 c{table.x + p.x + .14f, table.y + p.y + (p.y > 0 ? -.05f : .05f), top};
        s.tube({c, c + Vec3{0, 0, .075f}, c + Vec3{0, 0, .076f}, c + Vec3{0, 0, .01f}}, {.028f, .036f, .032f, .024f}, 14);
    }

    // prateleira na parede do fundo, entre as janelas
    s.look = {Walnut, .6f, Material::Wood};
    for (float z : {1.22f, 1.60f, 1.98f}) s.box({-.05f, InY - .13f, z}, {.62f, .13f, .016f}, .004f);
    for (float x : {-.60f, .50f}) s.box({x, InY - .11f, 1.60f}, {.016f, .11f, .44f}, .004f);
    for (int row = 0; row < 3; row++) for (int k = 0; k < 5; k++) {
        const float x = -.47f + .21f * float(k) + dice.in(-.02f, .02f), z = 1.237f + .38f * float(row), y = InY - .13f + dice.in(-.02f, .02f);
        static const uint32_t glaze[] = {0xB8603C, 0xD8CDB6, 0x4C6E86, 0x7C8A5A, 0xC79A4B};
        const uint32_t color = shade(glaze[size_t(dice.next() * 5) % 5], dice.in(.85f, 1.1f));
        if (dice.next() < .5f) jug(s, {x, y, z}, dice.in(.045f, .062f), dice.in(.15f, .25f), color); else bowl(s, {x, y, z}, dice.in(.065f, .088f), dice.in(.05f, .09f), color, .4f);
    }
    // arca debaixo da janela da esquerda, com uma manta
    s.look = {shade(Walnut, .9f), .6f, Material::Wood};
    s.box({-InX + .30f, 0, .25f}, {.26f, .58f, .21f}, .008f), s.box({-InX + .30f, 0, .485f}, {.28f, .61f, .025f}, .010f);
    s.look = {Iron, .45f, Material::Plain};
    for (float y : {-.38f, .38f}) s.box({-InX + .30f, y, .26f}, {.268f, .02f, .225f}, .003f);
    for (int k = 0; k < 9; k++) s.look = {k % 3 == 1 ? 0xD6C39Bu : k % 3 == 2 ? 0x37546Bu : 0x9C3F33u, .97f, Material::Plaster}, s.box({-InX + .30f, -.36f + .09f * float(k), .525f}, {.22f, .046f, .018f}, .010f);

    // tapete
    for (int k = 0; k < 23; k++) {
        static const uint32_t wool[] = {0x9C3F33, 0x9C3F33, 0xD2BD93, 0x2F4B60, 0xD2BD93, 0xB8763A};
        s.look = {shade(wool[k % 6], dice.in(.92f, 1.05f)), .98f, Material::Plaster}, s.box({1.25f + .058f * float(k), -.55f, .011f}, {.0285f, .72f, .006f}, .003f);
    }

    // o fogo: lareira de pedra encostada na parede da chaminé
    const float back = InX, front = InX - .62f;
    const auto rock = [&](Vec3 m, Vec3 h) { s.look = {shade(blend(0x9A9284, 0x827A6E, dice.next()), dice.in(.82f, 1.1f)), .9f, Material::Stone}, s.stone(m, h, dice, .06f); };
    s.look = {0x6F6759, .95f, Material::Stone};
    for (float y : {-.72f, .72f}) s.box({(back + front) / 2, y, .62f}, {.29f, .19f, .62f});
    s.box({(back + front) / 2, 0, 2.35f}, {.27f, .86f, .95f});
    for (float side : {-1.f, 1.f}) for (float z = 0; z < 1.2f;) { const float t = dice.in(.15f, .22f); for (int k = 0; k < 2; k++) rock({front + .02f, side * (.62f + .20f * float(k)), z + t / 2}, {.07f, .108f, t / 2 + .008f}); rock({(front + back) / 2, side * .925f, z + t / 2}, {.30f, .05f, t / 2 + .008f}), rock({(front + back) / 2, side * .53f, z + t / 2}, {.30f, .05f, t / 2 + .008f}); z += t; }
    for (float z = 1.42f; z < 3.3f;) { const float t = dice.in(.16f, .24f); for (float y = -.88f; y < .85f;) { const float l = std::min(dice.in(.24f, .46f), .88f - y); rock({front + .06f, y + l / 2, z + t / 2}, {.06f, l / 2 + .01f, t / 2 + .008f}), y += l; } for (float side : {-1.f, 1.f}) rock({(front + back) / 2 + .03f, side * .86f, z + t / 2}, {.27f, .05f, t / 2 + .008f}); z += t; }
    s.look = {shade(Walnut, .8f), .7f, Material::Wood}, s.box({(back + front) / 2 - .06f, 0, 1.33f}, {.36f, 1.02f, .075f}, .014f);
    s.look = {0x1E1A17, .98f, Material::Stone}, s.box({back - .02f, 0, .65f}, {.02f, .52f, .65f});
    for (float y = -.95f; y < .9f;) { const float l = std::min(dice.in(.3f, .5f), .95f - y); rock({front - .16f, y + l / 2, .02f}, {.19f, l / 2 + .008f, .045f}), y += l; }
    for (int k = 0; k < 5; k++) {
        const float y = -.24f + .12f * float(k), z = .10f + (k % 2 ? .10f : 0);
        s.look = {0x3A2A20, .95f, Material::Bark}, s.tube({{back - .42f + dice.in(-.03f, .03f), y - .10f, z}, {back - .30f, y + .12f, z + .02f}}, {.052f, .046f}, 9);
    }
    for (int k = 0; k < 46; k++) { const float y = dice.in(-.30f, .30f); s.look = {blend(0xFF5A1A, 0xFFB040, dice.next()), .9f, Material::Glow, 0, 1, dice.in(.90f, 1)}, s.box({back - .36f + dice.in(-.12f, .12f), y, .055f + dice.in(0, .03f)}, {.016f, .018f, .010f}); }
    for (int k = 0; k < 26; k++) {                          // as chamas
        const float y = dice.in(-.22f, .22f), h = (.42f - std::fabs(y) * .8f) * dice.in(.55f, 1.1f), a = dice.in(-.9f, .9f);
        s.look = {blend(0xFF6A18, 0xFFC860, dice.next()), .9f, Material::Glow, .55f, 1, 1};
        s.leaf({back - .36f + dice.in(-.06f, .06f), y, .14f}, normalize(Vec3{dice.in(-.12f, .12f), dice.in(-.16f, .16f), 1}), {std::sin(a), std::cos(a), 0}, {-std::cos(a), std::sin(a), 0}, h, h * .34f);
    }
    jug(s, {InX - .52f, .62f, 1.405f}, .07f, .24f, 0xB8603C), bowl(s, {InX - .52f, -.55f, 1.405f}, .10f, .07f, 0x4C6E86, .4f);
    // banquinho junto ao fogo e ferros pendurados
    s.look = {Pine, .55f, Material::Wood}, s.tube({{1.95f, -1.25f, .40f}, {1.95f, -1.25f, .435f}, {1.95f, -1.25f, .44f}}, {.17f, .17f, .001f}, 20);
    for (int k = 0; k < 3; k++) { const float a = float(k) * 2.094f + .4f; s.tube({{1.95f + std::cos(a) * .17f, -1.25f + std::sin(a) * .17f, 0}, {1.95f + std::cos(a) * .10f, -1.25f + std::sin(a) * .10f, .41f}}, {.016f, .02f}, 7); }
    s.look = {Iron, .4f, Material::Plain};
    for (float y : {-1.12f, -1.24f}) s.tube({{InX - .05f, y, .03f}, {InX - .035f, y, .82f}}, {.008f, .008f}, 6), s.box({InX - .05f, y, .07f}, {.008f, y < -1.2f ? .045f : .012f, .06f}, .003f);

    for (float x : {-1.6f, 1.5f}) {                         // cortinas e varões das janelas do fundo
        s.look = {Iron, .4f, Material::Plain}, s.tube({{x - .85f, InY - .07f, 2.17f}, {x + .85f, InY - .07f, 2.17f}}, {.011f, .011f}, 8);
        curtain(s, dice, x - .66f, .34f, true), curtain(s, dice, x + .66f, .34f, true);
    }
    s.look = {Iron, .4f, Material::Plain};                   // a lâmpada sobre a mesa
    s.tube({{table.x, table.y, 1.78f}, {table.x, table.y, 3.9f}}, {.005f, .005f}, 5), s.tube({{table.x, table.y, 1.60f}, {table.x, table.y, 1.70f}, {table.x, table.y, 1.79f}}, {.17f, .11f, .025f}, 24);
    s.look = {0xFFD49A, .4f, Material::Glow, 0, 1, .5f}, s.tube({{table.x, table.y, 1.575f}, {table.x, table.y, 1.61f}, {table.x, table.y, 1.67f}}, {.012f, .038f, .02f}, 12);
    s.at = {};
}
}  // namespace scenes
