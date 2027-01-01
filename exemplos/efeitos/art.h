// SPDX-License-Identifier: MIT
// A arte do exemplo de efeitos, toda feita por código: nada foi baixado.
#pragma once
#include "atelie/image.h"
#include "atelie/sprites.h"

// A folha de pixel art: o herói e o bicho, de 32 × 32; embaixo, o verso e a frente da carta, de 24 × 32; e, à direita, o chão e o céu.
inline constexpr atelie::Region Ground{64, 0, 32, 32}, Sky{96, 0, 32, 32};
atelie::Pixels paint_things();                              // 128 × 64
atelie::Pixels paint_cut();                                 // 160 × 32: os cinco quadros do golpe, um ao lado do outro
