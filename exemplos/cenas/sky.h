// SPDX-License-Identifier: MIT
// A cor do céu, do sol e da luz que chega ao chão, calculadas do ar para cada altura do sol. A conta é a de sempre para o ar
// limpo: a luz bate uma vez nas moléculas, na poeira e no ozônio, e o que bate mais vezes entra como uma sobra por igual.
#pragma once
#include <vector>

#include "atelie/base.h"

namespace scenes {
using namespace atelie;

struct Sky {
    static constexpr int Around = 64, Up = 64;              // o rumo a partir do sol, de 0 a 180 graus, e a altura, do horizonte ao alto
    std::vector<Vec4> table = std::vector<Vec4>(size_t(Around) * Up);
    Vec3 to_light;                                          // para o sol; de noite, para a lua
    Vec3 light;                                             // a que chega ao chão, de frente
    Vec3 around[9];                                         // a do céu inteiro, em harmônicos: quanto chega a uma face, por rumo
    float night = 0;
    float from = 0;                                         // o rumo onde a tabela começa: o do sol, mesmo de noite

    void compute(float hour);
    Vec3 look(Vec3 direction) const;                        // a cor do céu naquele rumo
    Vec3 on(Vec3 normal) const;                             // a luz do céu numa face
};
}  // namespace scenes
