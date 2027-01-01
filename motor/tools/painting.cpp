// SPDX-License-Identifier: MIT
// Abre um arquivo de pintura (.kra, .ora, .psd ou .png) sem o programa que o gravou.
//   atelie_painting <arquivo>               diz o tamanho da imagem
//   atelie_painting <arquivo> <saída.png>   grava em PNG a imagem juntada, a que se vê com todas as camadas
//   atelie_painting --camadas <arquivo.ora> [pasta]   diz as camadas, da de baixo para a de cima, uma por linha; com a pasta, grava cada uma em PNG
// Sai com 0 se abriu, 1 se não abriu ou não gravou, e diz por quê; 2 se foi chamado errado.
#include <cstdio>
#include <cstring>

#include "atelie/painting.h"

using namespace atelie;

static bool save_png(const Pixels& p, const std::string& path) {
    const auto png = encode_png(p.data.data(), p.width, p.height, p.channels);
    return !png.empty() && save_file(path, png.data(), png.size());
}

// Cada linha: o número, o nome, o lugar, o tamanho, a opacidade de 0 a 255, se aparece e, quando não é a normal, a mistura. Separados por tab.
static int layers(int argc, char** argv) {
    if (argc < 3 || argc > 4) return fprintf(stderr, "uso: atelie_painting --camadas <arquivo.ora> [pasta]\n"), 2;
    std::string why;
    const Layered all = load_layers(argv[2], why);
    if (!all.width) return fprintf(stderr, "não abriu: %s: %s\n", argv[2], why.c_str()), 1;
    printf("%d x %d, %zu %s\n", all.width, all.height, all.layers.size(), all.layers.size() == 1 ? "camada" : "camadas");
    for (size_t i = 0; i < all.layers.size(); i++) {
        const PaintLayer& l = all.layers[i];
        std::string name = l.name;
        for (char& c : name) if (uint8_t(c) < 0x20 || c == 0x7F) c = '?';  // o nome vem do arquivo: nada dele mexe no terminal nem quebra a linha
        printf("%zu\t%s\t%d\t%d\t%d x %d\t%d\t%s%s%s\n", i, name.c_str(), l.x, l.y, l.image.width, l.image.height, l.opacity, l.visible ? "aparece" : "escondida", l.blend.empty() ? "" : "\t", l.blend.c_str());
        if (argc == 4 && !save_png(l.image, std::string(argv[3]) + "/camada-" + std::to_string(i) + ".png")) return fprintf(stderr, "não gravou a camada %zu em %s\n", i, argv[3]), 1;
    }
    return 0;
}

int main(int argc, char** argv) {
    if (argc > 1 && !strcmp(argv[1], "--camadas")) return layers(argc, argv);
    if (argc < 2 || argc > 3) return fprintf(stderr, "uso: atelie_painting <arquivo> [saída.png]\n     atelie_painting --camadas <arquivo.ora> [pasta]\n"), 2;
    std::string why;
    const Pixels p = load_painting(argv[1], why);
    if (!p.width) return fprintf(stderr, "não abriu: %s: %s\n", argv[1], why.c_str()), 1;
    if (argc == 3 && !save_png(p, argv[2])) return fprintf(stderr, "não gravou: %s\n", argv[2]), 1;
    printf("%d x %d\n", p.width, p.height);
    return 0;
}
