// SPDX-License-Identifier: MIT
// Confere cenas e diz cada defeito com a linha. Também as arruma, e faz nelas os mesmos comandos do editor.
#include <cstdio>
#include <cstring>

#include "atelie/commands.h"

using namespace atelie;

static int list() {
    const Editor editor;
    for (const Command& c : editor.commands()) {
        std::string line = c.name;
        for (const Rule& r : c.rules) line += r.needed ? " " + r.name + "=" : " [" + r.name + "=]";
        printf("%s\n    %s\n", line.c_str(), c.about.c_str());
    }
    return 0;
}

int main(int argc, char** argv) {
    const std::string first = argc > 1 ? argv[1] : "";
    const bool tidy = first == "--arrumar", make = first == "--fazer";
    if (first == "--comandos" && argc == 2) return list();
    if (argc < 2 + tidy + 2 * make || (first.starts_with("--") && !tidy && !make)) return fprintf(stderr, "uso: cena ARQUIVO.cena.toml...\n     cena --arrumar ARQUIVO.cena.toml...\n     cena --fazer ARQUIVO.cena.toml COMANDO...\n     cena --comandos\n"), 2;
    int bad = 0;
    for (int i = 1 + (tidy || make); i < (make ? 3 : argc); i++) {
        Flaws flaws;
        auto scene = Scene::load(argv[i], flaws);
        if (scene && make) {
            Editor editor(std::move(*scene));
            const Answer a = editor.run(std::vector<std::string>(argv + 3, argv + argc));
            if (!a.ok) return printf("%s: nada mudou: %s\n", argv[i], a.said.c_str()), 1;
            if (!a.said.empty()) printf("%s\n", a.said.c_str());
            scene = editor.scene();
        }
        if (scene && (tidy || make)) scene->save(argv[i], flaws);
        for (const auto& f : flaws) printf("%s: %s\n", argv[i], f.say().c_str());
        if (flaws.empty()) printf("%s: certa, %s, %zu %s\n", argv[i], scene->flat ? "2D" : "3D", scene->pieces.size(), scene->pieces.size() == 1 ? "peça" : "peças");
        bad += !flaws.empty();
    }
    return bad ? 1 : 0;
}
