// SPDX-License-Identifier: MIT
#include "art.h"

#include <cmath>

using namespace atelie;
namespace {
struct Canvas {
    Pixels p;
    int left = 0, top = 0;                                  // o canto do pedaço em que se pinta
    Canvas(int w, int h) : p{w, h, 4, std::vector<uint8_t>(size_t(w) * size_t(h) * 4)} {}
    void dot(int x, int y, uint32_t rgb) {
        x += left, y += top;
        if (x < 0 || y < 0 || x >= p.width || y >= p.height) return;
        uint8_t* at = &p.data[(size_t(y) * size_t(p.width) + size_t(x)) * 4];
        at[0] = uint8_t(rgb >> 16), at[1] = uint8_t(rgb >> 8), at[2] = uint8_t(rgb), at[3] = 255;
    }
    void box(int x, int y, int w, int h, uint32_t rgb) { for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) dot(i, j, rgb); }
};
}  // namespace

Pixels paint_things() {
    Canvas c(128, 64);
    c.box(11, 2, 11, 3, 0xB03A2E), c.box(9, 5, 15, 2, 0xB03A2E);                                // o herói: o chapéu
    c.box(11, 7, 11, 8, 0xF0C8A0), c.box(15, 9, 2, 2, 0x2A1E16), c.box(20, 9, 2, 2, 0x2A1E16);  // o rosto, virado para a direita
    c.box(9, 15, 14, 10, 0x2E6FB0), c.box(9, 22, 14, 2, 0x1F4E80), c.box(7, 17, 2, 6, 0xF0C8A0);
    c.box(23, 17, 3, 3, 0xF0C8A0), c.box(25, 6, 2, 12, 0xD8DEE8), c.box(23, 16, 6, 2, 0x8A6A30);  // a mão e a espada
    c.box(11, 25, 4, 5, 0x3A2A1A), c.box(17, 25, 4, 5, 0x3A2A1A);
    c.left = 32;                                            // o bicho: uma gota verde
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
        const float wide = y < 8 ? 0 : 13 * std::sqrt(std::min(1.f, float(y - 7) / 14)), d = std::fabs(float(x) - 15.5f);
        if (d < wide && y < 30) c.dot(x, y, d > wide - 2 || y > 27 ? 0x2B6B34 : x < 11 && y < 20 ? 0x9BE08A : 0x58B35A);
    }
    c.box(8, 17, 3, 4, 0x1A2A1A), c.box(16, 17, 3, 4, 0x1A2A1A), c.box(9, 24, 9, 2, 0x1A2A1A);
    c.left = 64;
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) c.dot(x, y, y < 4 ? 0x6FBF4A : (x * 7 + y * 13) % 17 < 2 ? 0x8E5B36 : 0x7A4B2A);
    c.left = 96;
    for (int y = 0; y < 32; y++) c.box(0, y, 32, 1, uint32_t(0x5A + y * 3) << 16 | uint32_t(0x94 + y * 3) << 8 | 0xE0);
    c.left = 0, c.top = 32;                                 // o verso da carta
    c.box(0, 0, 24, 32, 0xF4EFE2), c.box(2, 2, 20, 28, 0x7A2A3A);
    for (int y = 2; y < 30; y++) for (int x = 2; x < 22; x++) if ((x + y) % 6 == 0 || (x - y + 60) % 6 == 0) c.dot(x, y, 0xC9777F);
    c.left = 24;                                            // e a frente: um losango
    c.box(0, 0, 24, 32, 0xF4EFE2), c.box(0, 0, 24, 1, 0xB8B0A0), c.box(0, 31, 24, 1, 0xB8B0A0), c.box(0, 0, 1, 32, 0xB8B0A0), c.box(23, 0, 1, 32, 0xB8B0A0);
    for (int y = 0; y < 32; y++) for (int x = 0; x < 24; x++) if (std::fabs(float(x) - 11.5f) * 1.4f + std::fabs(float(y) - 15.5f) < 11) c.dot(x, y, 0xC8303A);
    return c.p;
}
Pixels paint_cut() {
    Canvas c(160, 32);
    for (int f = 0; f < 5; f++) {                           // um risco em arco, que avança e depois afina
        c.left = f * 32;
        const float from = f < 3 ? -2.4f : -2.4f + float(f - 2) * 1.1f, to = -2.4f + std::min(3.3f, float(f + 1) * 1.1f), thick = f < 3 ? 5 : 3;
        for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
            const float dx = float(x) - 15.5f, dy = float(y) - 15.5f, d = std::hypot(dx, dy), way = std::atan2(dy, dx);
            const float along = (way - from) / (to - from);
            if (way < from || way > to || d > 14 || d < 14 - thick * std::min(1.f, along * 2)) continue;
            c.dot(x, y, d > 12 ? 0xFFE9A0 : 0xFFFFFF);
        }
    }
    return c.p;
}
