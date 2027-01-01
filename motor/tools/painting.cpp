// SPDX-License-Identifier: MIT
// Abre um arquivo de pintura (.kra, .ora, .psd ou .png) sem o programa que o gravou.
//   atelie_painting <arquivo>               diz o tamanho da imagem
//   atelie_painting <arquivo> <saída.png>   grava em PNG a imagem juntada, a que se vê com todas as camadas
// Sai com 0 se abriu, 1 se não abriu ou não gravou, e diz por quê; 2 se foi chamado errado.
#include <cstdio>

#include "atelie/painting.h"

using namespace atelie;

int main(int argc, char** argv) {
    if (argc < 2 || argc > 3) return fprintf(stderr, "uso: atelie_painting <arquivo> [saída.png]\n"), 2;
    std::string why;
    const Pixels p = load_painting(argv[1], why);
    if (!p.width) return fprintf(stderr, "não abriu: %s: %s\n", argv[1], why.c_str()), 1;
    if (argc == 3) {
        const auto png = encode_png(p.data.data(), p.width, p.height, p.channels);
        if (png.empty() || !save_file(argv[2], png.data(), png.size())) return fprintf(stderr, "não gravou: %s\n", argv[2]), 1;
    }
    printf("%d x %d\n", p.width, p.height);
    return 0;
}
