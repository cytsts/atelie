// SPDX-License-Identifier: MIT
// A arte do exemplo de imagens 2D, toda feita por código: nada foi baixado.
#pragma once
#include "atelie/image.h"
#include "atelie/sprites.h"

// A folha de pixel art, em grade de 16 pontos com 8 colunas. Os números são os de `atelie::cell`.
enum Tile { Grass = 0, Dirt = 1, Stone = 2, Coin = 3, Leaf = 4, Star = 5, HeroStands = 8, HeroWalks = 9, HeroStrides = 10, HeroBlinks = 11 };
inline constexpr atelie::Region Pine{96, 0, 32, 48};        // o pinheiro ocupa mais de um quadro
atelie::Pixels paint_sheet();                               // 128 × 64, com fundo transparente
atelie::Pixels paint_sky();                                 // 1 × 64: o entardecer, de cima para baixo
atelie::Pixels paint_hills();                               // 256 × 64, branca: a serra, que se repete de lado sem emenda
atelie::Pixels paint_glow();                                // 32 × 32, branca: um clarão redondo
float chance(int i, int which);                             // de 0 a 1, sempre a mesma para os mesmos números
