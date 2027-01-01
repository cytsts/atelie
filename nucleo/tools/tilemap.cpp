// SPDX-License-Identifier: MIT
// Confere mapas de azulejos e diz cada defeito com a linha. Também os arruma, cria um novo e faz neles os mesmos comandos do editor.
#include <cstdio>
#include <filesystem>

#include "atelie/tilemap_commands.h"

using namespace atelie;

static int list() {
    const MapEditor editor;
    for (const MapCommand& c : editor.commands()) {
        std::string line = c.name;
        for (const Rule& r : c.rules) line += r.needed ? " " + r.name + "=" : " [" + r.name + "=]";
        printf("%s\n    %s\n", line.c_str(), c.about.c_str());
    }
    return 0;
}

int main(int argc, char** argv) {
    const std::string first = argc > 1 ? argv[1] : "";
    const bool tidy = first == "--arrumar", make = first == "--fazer", fresh = first == "--novo";
    if (first == "--comandos" && argc == 2) return list();
    if (argc < 2 + tidy + 2 * make + fresh || (first.starts_with("--") && !tidy && !make && !fresh))
        return fprintf(stderr, "uso: mapa ARQUIVO.mapa.toml...\n     mapa --arrumar ARQUIVO.mapa.toml...\n     mapa --fazer ARQUIVO.mapa.toml COMANDO...\n     mapa --novo ARQUIVO.mapa.toml [COMANDO...]\n     mapa --comandos\n"), 2;
    int bad = 0;
    for (int i = 1 + (tidy || make || fresh); i < (make || fresh ? 3 : argc); i++) {
        Flaws flaws;
        std::optional<TileMap> map;
        if (!fresh) map = TileMap::load(argv[i], flaws);
        else if (std::filesystem::exists(argv[i])) flaws.push_back({"", "", "já existe: para mudar, use --fazer"});
        else map.emplace();
        if (map && (make || fresh)) {
            MapEditor editor(std::move(*map));
            const Answer a = editor.run(std::vector<std::string>(argv + 3, argv + argc));
            if (!a.ok) return printf("%s: nada mudou: %s\n", argv[i], a.said.c_str()), 1;
            map = editor.map();
        }
        if (map && (make || fresh || tidy)) { Flaws saving; if (!map->save(argv[i], saving)) flaws = saving; }
        for (const Flaw& f : flaws) printf("%s: %s\n", argv[i], f.say().c_str());
        if (flaws.empty()) {
            size_t tiles = 0;
            for (const auto& [id, layer] : map->layers) for (const auto& [key, chunk] : layer.chunks()) tiles += size_t(chunk.used);
            const Cells all = map->bounds();
            printf("%s: certo, %zu %s, %zu %s", argv[i], map->layers.size(), map->layers.size() == 1 ? "camada" : "camadas", tiles, tiles == 1 ? "azulejo" : "azulejos");
            if (tiles) printf(", de [%d, %d] a [%d, %d]", all.x0, all.y0, all.x1, all.y1);
            printf("\n");
        }
        bad += !flaws.empty();
    }
    return bad ? 1 : 0;
}
