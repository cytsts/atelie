// SPDX-License-Identifier: MIT
// As formas de que as cenas são feitas: caixa, pedra, tubo, folha. Tudo em metros, com Z para cima.
#pragma once
#include <vector>

#include "atelie/base.h"

namespace scenes {
using namespace atelie;

enum class Material : uint8_t { Plain, Ground, Plaster, Wood, Stone, Clay, Leaf, Bark, Glass, Glow, Grass };  // a mesma ordem de shaders/light.h.fsl

struct Vertex {
    Vec3 p, n;
    Vec2 uv;                                                // em metros sobre a peça; na folha e no capim, y vai do pé à ponta
    uint32_t color;                                         // cor em sRGB e aspereza
    uint32_t how;                                           // material, quanto balança ao vento, quanto do céu vê, brilho próprio
};

struct Look {
    uint32_t rgb = 0xFFFFFF;
    float rough = .9f;
    Material material = Material::Plain;
    float sway = 0, open = 1, glow = 0;
};

// Sorteio que dá sempre os mesmos números para a mesma semente: a cena sai igual em toda máquina.
struct Dice {
    uint32_t state;
    explicit Dice(uint32_t seed) : state(seed * 747796405u + 2891336453u) {}
    float next() { state = state * 747796405u + 2891336453u; uint32_t w = ((state >> ((state >> 28) + 4)) ^ state) * 277803737u; return float((w >> 22) ^ w) * (1 / 4294967296.f); }
    float in(float a, float b) { return a + (b - a) * next(); }
    Vec3 around() { const float z = in(-1, 1), a = in(0, 6.2831853f), r = std::sqrt(std::max(0.f, 1 - z * z)); return {r * std::cos(a), r * std::sin(a), z}; }
};

float noise(float x, float y);                              // de -1 a 1
float hills(float x, float y, int octaves);                 // ruído somado em vários tamanhos
uint32_t shade(uint32_t rgb, float times);                  // mais clara ou mais escura
uint32_t blend(uint32_t a, uint32_t b, float t);

struct Shape {
    std::vector<Vertex> v;
    std::vector<uint32_t> i;
    Rigid at;                                               // onde fica o que se acrescenta agora
    Look look;

    uint32_t point(Vec3 p, Vec3 n, Vec2 uv);
    void triangle(uint32_t a, uint32_t b, uint32_t c) { i.insert(i.end(), {a, b, c}); }
    void flat(Vec3 a, Vec3 b, Vec3 c, Vec3 d);              // quatro cantos em volta; a face olha para o lado de onde se vê o giro anti-horário
    void box(Vec3 middle, Vec3 half, float bevel = 0);
    void beam(Vec3 a, Vec3 b, float wide, float tall);      // uma viga de um ponto ao outro
    void stone(Vec3 middle, Vec3 half, Dice&, float rough = .08f, int cuts = 3);  // caixa de quinas gastas
    void tube(const std::vector<Vec3>& path, const std::vector<float>& radius, int sides);
    void ball(Vec3 middle, float radius);
    void leaf(Vec3 foot, Vec3 along, Vec3 side, Vec3 up, float length, float wide);  // losango dobrado no meio
};
}  // namespace scenes
