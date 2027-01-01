// SPDX-License-Identifier: MIT
// Confere os textos de um projeto: cada idioma contra o de base, e as chaves que as telas e os scripts pedem. Sai com erro se falta algum.
#include <cstdio>

#include "atelie/language.h"

int main(int argc, char** argv) {
    if (argc != 2) return fprintf(stderr, "uso: idiomas PASTA     a pasta do projeto, com os idiomas em idiomas/CÓDIGO.idioma.toml\n"), 2;
    const auto flaws = atelie::language_flaws(argv[1]);
    for (const std::string& f : flaws) printf("%s\n", f.c_str());
    if (flaws.empty()) printf("%s: certo, nenhum texto falta\n", argv[1]);
    return flaws.empty() ? 0 : 1;
}
