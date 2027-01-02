// SPDX-License-Identifier: MIT
// Personagem 2D por partes, no terminal.
//   personagem RECEITA.personagem.toml [FOLHA.png]   monta a folha de quadros e as animações, e diz o que gravou. Sem FOLHA, grava ao lado da
//                                                    receita, com o nome dela: heroi.personagem.toml dá heroi.png e heroi.quadros.toml
//   personagem --conferir ARQUIVO.ora                diz as partes e as opções do arquivo de pintura, e confere todas as opções com todas
// Sai com 0 se deu certo, 1 com o defeito e onde ele está, e 2 se foi chamado errado.
#include <cstdio>
#include <filesystem>

#include "atelie/character.h"

using namespace atelie;

static int refuse(const char* file, const Flaws& flaws) {
    for (const Flaw& f : flaws) printf("%s: %s\n", file, f.say().c_str());
    return 1;
}

static int inspect(const char* file) {
    Flaws flaws;
    const auto parts = load_parts(file, flaws);
    if (!parts) return refuse(file, flaws);
    size_t options = 0, pairs = 0;
    for (const CharacterPart& p : parts->parts) options += p.options.size(), pairs += p.holder.empty() ? 0 : p.options.size() * parts->find(p.holder)->options.size();
    printf("%s: quadro de %d x %d, %d por direção, %zu partes, %zu opções, %zu camadas", file, parts->width, parts->height, parts->frames, parts->parts.size(), options, parts->layers.size());
    printf(parts->ignored ? ", %zu delas fora da convenção\n" : "\n", parts->ignored);
    for (const CharacterPart& p : parts->parts) {
        std::string line = p.name + (p.holder.empty() ? "" : ", presa a " + p.holder) + ":";
        for (const PartOption& o : p.options) line += " " + o.name + (o.mirrored ? " (direita espelhada)" : "");
        printf("%s\n", line.c_str());
    }
    std::string unheld;
    for (const CharacterPart& p : parts->parts) if (p.holder.empty()) unheld += (unheld.empty() ? "" : ", ") + p.name;
    printf("sem âncora, não conferidas: %s\n", unheld.c_str());  // há sempre uma, que segura as outras; se aparece mais alguma, pode ser esquecimento
    flaws = loose_parts(*parts);
    if (!flaws.empty()) return refuse(file, flaws);
    if (pairs) printf("%s: certo, nenhuma parte se solta em %zu pares de opções\n", file, pairs);
    else printf("%s: nenhuma parte sai do quadro, e nenhuma tem âncora: não se sabe se alguma se solta\n", file);
    return 0;
}

int main(int argc, char** argv) {
    const std::string_view first = argc > 1 ? argv[1] : "";
    if (first == "--conferir" && argc == 3) return inspect(argv[2]);
    if (argc < 2 || argc > 3 || first.starts_with("--"))
        return fprintf(stderr, "uso: personagem RECEITA.personagem.toml [FOLHA.png]\n     personagem --conferir ARQUIVO.ora\n"), 2;
    const std::filesystem::path recipe_file(argv[1]);
    Flaws flaws;
    const auto recipe = load_recipe(argv[1], flaws);
    if (!recipe) return refuse(argv[1], flaws);
    const std::string painting = (recipe_file.parent_path() / recipe->file).string();
    const auto parts = load_parts(painting, flaws);
    if (!parts) return refuse(painting.c_str(), flaws);
    auto sheet = build_character(*parts, *recipe, flaws);
    if (!sheet) return refuse(argv[1], flaws);

    std::string name = recipe_file.filename().string();     // heroi.personagem.toml, ou heroi.toml, dá heroi.png
    for (const std::string_view end : {".toml", ".personagem"}) if (name.ends_with(end)) name.resize(name.size() - end.size());
    const std::string png = argc == 3 ? argv[2] : (recipe_file.parent_path() / (name + ".png")).string();
    const int wide = sheet->image.width, tall = sheet->image.height;
    const size_t clips = sheet->frames.clips.size();
    if (!save_character(std::move(*sheet), png, flaws)) return refuse(png.c_str(), flaws);
    printf("%s: %d x %d, quatro direções de %d %s de %d x %d, com %zu %s de %s\n", png.c_str(), wide, tall, parts->frames, parts->frames == 1 ? "quadro" : "quadros", parts->width, parts->height,
           recipe->options.size(), recipe->options.size() == 1 ? "parte" : "partes", painting.c_str());
    printf("%s: %zu animações, de %s a %s\n", std::filesystem::path(png).replace_extension(".quadros.toml").string().c_str(), clips, "para-baixo", "anda-cima");
    return 0;
}
