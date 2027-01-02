// SPDX-License-Identifier: MIT
#include "art.h"

#include <algorithm>
#include <cmath>

using namespace atelie;
float chance(int i, int which) { const float s = std::sin(float(i) * 127.1f + float(which) * 311.7f) * 43758.547f; return s - std::floor(s); }

namespace {
struct Canvas {
    Pixels p;
    int left = 0, top = 0;                                  // o canto do quadro em que se pinta
    Canvas(int w, int h) : p{w, h, 4, std::vector<uint8_t>(size_t(w) * size_t(h) * 4)} {}
    void frame(int number) { left = number % 8 * 16, top = number / 8 * 16; }
    void dot(int x, int y, uint32_t rgb, int alpha = 255) {
        x += left, y += top;
        if (x < 0 || y < 0 || x >= p.width || y >= p.height) return;
        uint8_t* at = &p.data[(size_t(y) * size_t(p.width) + size_t(x)) * 4];
        at[0] = uint8_t(rgb >> 16), at[1] = uint8_t(rgb >> 8), at[2] = uint8_t(rgb), at[3] = uint8_t(alpha);
    }
    void box(int x, int y, int w, int h, uint32_t rgb) { for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) dot(i, j, rgb); }
};
void earth(Canvas& c, int seed) {
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) { const float k = chance(x + y * 16, seed); c.dot(x, y, k > .88f ? 0x8E5B36 : k < .1f ? 0x66401F : 0x7A4B2A); }
}
void hero(Canvas& c, Tile pose) {
    const uint32_t eyes = pose == HeroBlinks ? 0xC89870 : 0x2A1E16;                             // piscando, só a pálpebra
    c.box(5, 1, 6, 2, 0xB03A2E), c.box(4, 3, 8, 1, 0xB03A2E);                                   // o chapéu
    c.box(5, 4, 6, 4, 0xF0C8A0), c.dot(7, 5, eyes), c.dot(10, 5, eyes);                         // o rosto
    c.box(4, 8, 8, 5, 0x2E6FB0), c.box(3, 9, 1, 3, 0xF0C8A0), c.box(12, 9, 1, 3, 0xF0C8A0);     // a túnica e as mãos
    if (pose == HeroWalks) c.box(4, 13, 3, 3, 0x3A2A1A), c.box(9, 13, 3, 2, 0x3A2A1A);          // um pé no chão e o outro no ar
    else if (pose == HeroStrides) c.box(4, 13, 3, 2, 0x3A2A1A), c.box(9, 13, 3, 3, 0x3A2A1A);   // e o contrário
    else c.box(5, 13, 2, 3, 0x3A2A1A), c.box(9, 13, 2, 3, 0x3A2A1A);
}
}  // namespace

Pixels paint_sheet() {
    Canvas c(128, 64);
    c.frame(Grass), earth(c, 1), c.box(0, 0, 16, 4, 0x5DAA3C), c.box(0, 0, 16, 1, 0x7BC950);
    for (int x = 0; x < 16; x++) if (chance(x, 3) > .45f) c.dot(x, 4, 0x5DAA3C);
    c.frame(Dirt), earth(c, 2);
    c.frame(Stone), c.box(0, 0, 16, 16, 0x8A8F98), c.box(0, 0, 16, 1, 0x5E636B), c.box(0, 8, 16, 1, 0x5E636B), c.box(0, 0, 1, 8, 0x5E636B), c.box(8, 8, 1, 8, 0x5E636B);
    c.box(1, 1, 15, 1, 0xA9AEB6), c.box(0, 9, 8, 1, 0xA9AEB6), c.box(9, 9, 7, 1, 0xA9AEB6);
    c.frame(Coin);
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) { const float d = std::hypot(float(x) - 7.5f, float(y) - 7.5f); if (d < 5.6f) c.dot(x, y, d > 4.4f ? 0xB07E12 : x + y < 13 ? 0xFFE98A : 0xF2C230); }
    c.frame(Leaf);
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) if (std::abs(x - 8) + std::abs(y - 8) * 2 < 7) c.dot(x, y, x < 8 ? 0xE08A3C : 0xD9742B);
    c.frame(Star), c.box(7, 5, 2, 6, 0xFFF6D0), c.box(5, 7, 6, 2, 0xFFF6D0);
    for (const Tile pose : {HeroStands, HeroWalks, HeroStrides, HeroBlinks}) c.frame(pose), hero(c, pose);
    c.left = int(Pine.x), c.top = int(Pine.y), c.box(14, 38, 4, 10, 0x4A3320);
    for (int k = 0; k < 3; k++) for (int y = 0; y < 16; y++) {                                    // três saias, a de baixo mais larga
        const int half = (y + 2) * (5 + k) / 8, row = 2 + k * 11 + y;
        for (int x = 16 - half; x < 16 + half; x++) c.dot(x, row, x < 15 - half / 3 ? 0x2B7A4B : 0x1F5A3A);
    }
    return c.p;
}
Pixels paint_sky() {
    Pixels p{1, 64, 3, std::vector<uint8_t>(64 * 3)};
    const float top[3] = {27, 33, 80}, middle[3] = {180, 87, 122}, low[3] = {255, 158, 94};
    for (int y = 0; y < 64; y++) for (int k = 0; k < 3; k++) { const float t = float(y) / 63 * 2; p.data[size_t(y * 3 + k)] = uint8_t(t < 1 ? top[k] + (middle[k] - top[k]) * t : middle[k] + (low[k] - middle[k]) * (t - 1)); }
    return p;
}
Pixels paint_hills() {
    Canvas c(256, 64);
    for (int x = 0; x < 256; x++) {
        const float a = float(x) / 256 * 6.2831853f, tall = 34 + 14 * std::sin(a * 2) + 8 * std::sin(a * 5 + 1) + 4 * std::sin(a * 11 + 2);
        for (int y = 0; y < 64; y++) c.dot(x, y, 0xFFFFFF, int(std::clamp(float(y) - (64 - tall), 0.f, 1.f) * 255));  // a beira meio transparente, para não sair serrilhada
    }
    return c.p;
}
Pixels paint_glow() {
    Canvas c(32, 32);
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) { const float d = std::max(0.f, 1 - std::hypot(float(x) - 15.5f, float(y) - 15.5f) / 16); c.dot(x, y, 0xFFFFFF, int(d * d * 255)); }
    return c.p;
}
