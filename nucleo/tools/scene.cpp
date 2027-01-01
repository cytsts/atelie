// SPDX-License-Identifier: MIT
// Confere cenas, e as que entram nelas, e diz cada defeito com a linha. Também as arruma, e faz nelas os mesmos comandos do editor.
#include <cstdio>
#include <filesystem>

#include "atelie/import.h"

using namespace atelie;

static int list() {
    Editor editor;
    teach_models(editor, ".");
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
    if (argc < 2 + tidy + 2 * make || (first.starts_with("--") && !tidy && !make)) return fprintf(stderr, "uso, na pasta do projeto: cena ARQUIVO.cena.toml...\n                          cena --arrumar ARQUIVO.cena.toml...\n                          cena --fazer ARQUIVO.cena.toml COMANDO...\n                          cena --comandos\n"), 2;
    int bad = 0;
    for (int i = 1 + (tidy || make); i < (make ? 3 : argc); i++) {
        Flaws flaws;
        Library library(".");
        const std::string file = std::filesystem::absolute(argv[i]).lexically_normal().lexically_proximate(std::filesystem::current_path()).generic_string();  // como as outras cenas a chamariam, sem ./ nem volta
        auto scene = Scene::load(argv[i], flaws);
        if (scene && make) {
            Editor editor(std::move(*scene), &library, file);
            teach_models(editor, ".");                      // a ferramenta roda na pasta do projeto
            const Answer a = editor.run(std::vector<std::string>(argv + 3, argv + argc));
            if (!a.ok) return printf("%s: nada mudou: %s\n", argv[i], a.said.c_str()), 1;
            if (!a.said.empty()) printf("%s\n", a.said.c_str());
            scene = editor.scene();
        }
        size_t own = 0, all = 0;
        if (scene) {
            all = library.whole(*scene, file, flaws).pieces.size();
            for (const auto& [id, p] : scene->pieces) own += id.find('/') == id.npos;
            if (make || (tidy && flaws.empty())) { Flaws saving; if (!scene->save(argv[i], saving)) flaws = saving; }
        }
        for (const auto& f : flaws) printf("%s: %s\n", argv[i], f.say().c_str());
        if (flaws.empty()) printf("%s: certa, %s, %zu %s%s\n", argv[i], scene->flat ? "2D" : "3D", own, own == 1 ? "peça" : "peças", all > own ? (", " + std::to_string(all) + " com as de dentro").c_str() : "");
        bad += !flaws.empty();
    }
    return bad ? 1 : 0;
}
