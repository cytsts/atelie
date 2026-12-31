// SPDX-License-Identifier: MIT
// Um templo em ruínas de mil colunas, para medir muitas cópias. Tudo feito por código: não há arquivo de arte.
#pragma once
#include "atelie/mesh.h"

struct Ruins {
    std::vector<atelie::Mesh> meshes;                       // coluna inteira, duas quebradas, dois pisos e o braseiro; ainda sem as versões de longe
    struct Place { int mesh; float x, y, turn, tall; };
    std::vector<Place> places;                              // em metros; `turn` em graus
};
Ruins build_ruins();
