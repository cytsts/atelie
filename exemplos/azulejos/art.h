// SPDX-License-Identifier: MIT
// A folha de azulejos do exemplo, toda feita por código: nada foi baixado.
#pragma once
#include "atelie/image.h"

// Grade de 16 pontos com 16 colunas. A grama é um grupo de 47, na ordem de `atelie::around_index`; o caminho e o muro, grupos de 16, na de
// `atelie::sides_index`. Os outros são azulejos soltos.
enum Tiles { Water = 0, Grass = 1, Path = 48, Wall = 64, Floor = 80, Flower = 81, Bush = 82, Mark = 83 };
atelie::Pixels paint_tiles();                               // 256 × 96, com fundo transparente
float chance(int i, int which);                             // de 0 a 1, sempre a mesma para os mesmos números
