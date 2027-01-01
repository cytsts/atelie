// SPDX-License-Identifier: MIT
#include "art.h"

#include <cmath>

#include "atelie/tilemap.h"

using namespace atelie;
float chance(int i, int which) { const float s = std::sin(float(i) * 127.1f + float(which) * 311.7f) * 43758.547f; return s - std::floor(s); }

namespace {
struct Canvas {
    Pixels p;
    int left = 0, top = 0;                                  // o canto do azulejo em que se pinta
    Canvas(int w, int h) : p{w, h, 4, std::vector<uint8_t>(size_t(w) * size_t(h) * 4)} {}
    void tile(int number) { left = number % 16 * 16, top = number / 16 * 16; }
    void dot(int x, int y, uint32_t rgb, int alpha = 255) {
        if (x < 0 || y < 0 || x >= 16 || y >= 16) return;
        uint8_t* at = &p.data[(size_t(y + top) * size_t(p.width) + size_t(x + left)) * 4];
        at[0] = uint8_t(rgb >> 16), at[1] = uint8_t(rgb >> 8), at[2] = uint8_t(rgb), at[3] = uint8_t(alpha);
    }
    void box(int x, int y, int w, int h, uint32_t rgb) { for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) dot(i, j, rgb); }
};
bool has(unsigned around, int bit) { return (around >> bit & 1) != 0; }  // os bits de `atelie::around_index`: 0 em cima, e segue no sentido do relógio
// O pedaço do azulejo que é do terreno. Onde falta o vizinho de um lado, a beira recua; onde só falta o do canto, recua o canto; e a quina de
// fora sai arredondada. É a mesma conta para os 47 azulejos.
bool inside(unsigned around, int x, int y) {
    constexpr int Rim = 3;
    const bool up = y < Rim, right = x >= 16 - Rim, down = y >= 16 - Rim, left = x < Rim;
    if ((up && !has(around, 0)) || (right && !has(around, 2)) || (down && !has(around, 4)) || (left && !has(around, 6))) return false;
    if ((up && right && !has(around, 1)) || (right && down && !has(around, 3)) || (down && left && !has(around, 5)) || (left && up && !has(around, 7))) return false;
    const int i = 15 - x, j = 15 - y, round = 2 * Rim + 2;
    return !((!has(around, 0) && !has(around, 6) && x + y < round) || (!has(around, 0) && !has(around, 2) && i + y < round) || (!has(around, 4) && !has(around, 2) && i + j < round) || (!has(around, 4) && !has(around, 6) && x + j < round));
}
struct Look { uint32_t body, light, dark, rim; };
void land(Canvas& c, unsigned around, Look look, int seed) {
    const auto in = [&](int x, int y) { return x < 0 || y < 0 || x > 15 || y > 15 || inside(around, x, y); };  // além do azulejo, o vizinho continua o terreno
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
        if (!in(x, y)) continue;
        const float k = chance(x + y * 16, seed);
        const bool edge = !in(x - 1, y) || !in(x + 1, y) || !in(x, y - 1) || !in(x, y + 1);
        c.dot(x, y, edge ? look.rim : k > .85f ? look.light : k < .12f ? look.dark : look.body);
    }
}
// Na regra dos lados não se sabe do vizinho do canto. O caminho é uma linha, e o canto dele recua sempre: é o que faz a cruz e a curva.
unsigned only_sides(int sides) { return unsigned((sides & 1) | (sides & 2) << 1 | (sides & 4) << 2 | (sides & 8) << 3); }
}  // namespace

Pixels paint_tiles() {
    Canvas c(256, 96);
    c.tile(Water);
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) c.dot(x, y, chance(x / 3 + y * 7, 5) > .86f ? 0x5FA3E0 : (x + y * 3) % 16 < 2 ? 0x3F82CC : 0x2F6DB5);
    for (int k = 0; k < 47; k++) c.tile(Grass + k), land(c, around_mask(k), {0x5DAA3C, 0x7BC950, 0x4A9030, 0xC9B57A}, 1);
    for (int k = 0; k < 16; k++) c.tile(Path + k), land(c, only_sides(k), {0xB08A58, 0xC4A06C, 0x9A7646, 0x7E5C34}, 2);
    for (int k = 0; k < 16; k++) {                          // o muro enche o azulejo; onde não há outro muro, ganha uma beira escura
        c.tile(Wall + k), c.box(0, 0, 16, 16, 0x8A8F98);
        c.box(0, 7, 16, 1, 0x6E737C), c.box(0, 15, 16, 1, 0x6E737C), c.box(7, 0, 1, 7, 0x6E737C), c.box(3, 8, 1, 7, 0x6E737C), c.box(11, 8, 1, 7, 0x6E737C);
        if (!(k & 1)) c.box(0, 0, 16, 2, 0xB4B9C2);
        if (!(k & 4)) c.box(0, 13, 16, 3, 0x4A4E57);
        if (!(k & 8)) c.box(0, 0, 1, 16, 0x4A4E57);
        if (!(k & 2)) c.box(15, 0, 1, 16, 0x4A4E57);
    }
    c.tile(Floor), c.box(0, 0, 16, 16, 0xB88A5A);
    for (int y = 3; y < 16; y += 4) c.box(0, y, 16, 1, 0x8F6840);
    c.box(5, 0, 1, 3, 0x8F6840), c.box(11, 4, 1, 4, 0x8F6840), c.box(3, 8, 1, 4, 0x8F6840), c.box(9, 12, 1, 4, 0x8F6840);
    c.tile(Flower), c.box(7, 9, 1, 5, 0x2E7A34), c.box(6, 6, 3, 3, 0xF2C230), c.box(7, 4, 1, 2, 0xFFF6D0), c.box(7, 9, 1, 2, 0xFFF6D0), c.box(4, 7, 2, 1, 0xFFF6D0), c.box(9, 7, 2, 1, 0xFFF6D0);
    c.tile(Bush);
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) if (const float d = std::hypot(float(x) - 7.5f, (float(y) - 9) * 1.3f); d < 6.5f) c.dot(x, y, d > 5.3f ? 0x1F5A3A : chance(x + y * 16, 9) > .8f ? 0x3E9A5C : 0x2B7A4B);
    c.tile(Mark);                                           // a moldura que marca o lugar em que se pinta
    for (int i = 0; i < 16; i++) if (i < 5 || i > 10) c.dot(i, 0, 0xFFFFFF), c.dot(i, 15, 0xFFFFFF), c.dot(0, i, 0xFFFFFF), c.dot(15, i, 0xFFFFFF);
    return c.p;
}
