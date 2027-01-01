// SPDX-License-Identifier: MIT
// Confere as fichas do jogo de uma pasta, os tipos e as fichas de cada um, e diz cada defeito com o arquivo e a linha. Também as arruma, e faz nelas os
// mesmos comandos do editor.
#include <cstdio>

#include "atelie/commands.h"

using namespace atelie;

int main(int argc, char** argv) {
    const std::string first = argc > 1 ? argv[1] : "";
    const bool tidy = first == "--arrumar", make = first == "--fazer";
    if (argc < 2 + tidy + 2 * make || (!make && argc > 2 + tidy) || (first.starts_with("--") && !tidy && !make))
        return fprintf(stderr, "uso: fichas PASTA                       confere os NOME.tipo.toml e os NOME.fichas.toml da pasta\n     fichas --arrumar PASTA             e grava as fichas como o Ateliê gravaria\n"
                               "     fichas --fazer PASTA COMANDO...    muda por comandos, como 'mudar_ficha tipo=\"heroi\" nome=\"ana\" campo=\"vida\" valor=120'\n"), 2;
    const std::string folder = argv[1 + (tidy || make)];
    Flaws flaws;
    auto cards = Cards::load(folder, flaws);
    if (cards && make) {
        Editor editor({}, nullptr, {}, std::move(*cards));
        const Answer a = editor.run(std::vector<std::string>(argv + 3, argv + argc));
        if (!a.ok) return printf("%s: nada mudou: %s\n", folder.c_str(), a.said.c_str()), 1;
        if (!a.said.empty()) printf("%s\n", a.said.c_str());
        cards = editor.cards();
    }
    if (cards && (tidy || make)) cards->save(folder, flaws, tidy);
    for (const Flaw& f : flaws) printf("%s: %s\n", folder.c_str(), f.say().c_str());
    if (!cards || !flaws.empty()) return 1;
    for (const auto& [id, type] : cards->types) {
        const size_t fields = type.fields.size(), count = cards->count(id);
        printf("%s: certo, %s, %zu %s, %zu %s\n", id.c_str(), Value(type.name).write().c_str(), fields, fields == 1 ? "campo" : "campos", count, count == 1 ? "ficha" : "fichas");
    }
    if (cards->types.empty()) printf("%s: não há nenhum tipo de ficha aqui: cada um é um arquivo NOME.tipo.toml\n", folder.c_str());
    return 0;
}
