// SPDX-License-Identifier: MIT
// Um boneco de caixas, com ossos e dois movimentos, e uma rampa para ele pisar. Tudo feito por código: não há arquivo de arte.
#pragma once
#include "atelie/animation.h"

struct Walker {
    atelie::Figure figure;                                  // os movimentos: 0 é parado, 1 é andar
    std::vector<atelie::Leg> legs;                          // a esquerda e a direita
    atelie::Mesh ground;
};
Walker build_walker();
atelie::Floor walker_ground(float x, float y);              // a rampa: a altura e para onde ela olha, em qualquer ponto
