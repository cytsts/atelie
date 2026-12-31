// SPDX-License-Identifier: MIT
// Confere cenas e diz cada defeito com a linha; com --arrumar, grava de novo como o Ateliê gravaria.
#include <cstdio>
#include <cstring>

#include "atelie/scene.h"

int main(int argc, char** argv) {
    const bool tidy = argc > 1 && !strcmp(argv[1], "--arrumar");
    if (argc < 2 + tidy) return fprintf(stderr, "uso: cena [--arrumar] ARQUIVO.cena.toml...\n"), 2;
    int bad = 0;
    for (int i = 1 + tidy; i < argc; i++) {
        atelie::Flaws flaws;
        const auto scene = atelie::Scene::load(argv[i], flaws);
        if (scene && tidy) scene->save(argv[i], flaws);
        for (const auto& f : flaws) printf("%s: %s\n", argv[i], f.say().c_str());
        if (flaws.empty()) printf("%s: certa, %s, %zu %s\n", argv[i], scene->flat ? "2D" : "3D", scene->pieces.size(), scene->pieces.size() == 1 ? "peça" : "peças");
        bad += !flaws.empty();
    }
    return bad ? 1 : 0;
}
