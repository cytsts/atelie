// SPDX-License-Identifier: MIT
// Compara duas fotos ponto a ponto.
//   atelie_compare <antes> <depois> [diferença.png]   diz quantos pontos mudaram, quanto e onde; na imagem, o que mudou fica claro
//   atelie_compare <foto>                             diz do escuro ao claro da foto, para achar a que saiu vazia
// Sai com 0 se são iguais, 1 se são diferentes e 2 se não dá para comparar.
#include <algorithm>
#include <cstdio>
#include <string>

#include "atelie/image.h"

using namespace atelie;

static Pixels open_photo(const char* path) {
    const auto file = load_file(path);
    Pixels p = decode_image(file.data(), file.size(), 3);
    if (p.width < 1 || p.height < 1) fprintf(stderr, "não abriu: %s\n", path), exit(2);
    return p;
}
static int light(const uint8_t* p) { return (p[0] * 54 + p[1] * 183 + p[2] * 19) / 256; }

static int describe(const Pixels& p) {
    size_t count[256] = {}, below = 0;
    const size_t points = p.data.size() / 3;
    for (size_t i = 0; i < points; i++) count[light(&p.data[3 * i])]++;
    int dark = -1, bright = 0;
    for (int k = 0; k < 256; k++) { below += count[k]; if (dark < 0 && below * 50 >= points) dark = k; if (below * 50 <= points * 49) bright = k + 1; }        // sem os 2% de cada ponta
    printf("%d x %d, do escuro %d ao claro %d\n", p.width, p.height, dark, std::min(bright, 255));
    return 0;
}

int main(int argc, char** argv) {
    if (argc < 2 || argc > 4) return fprintf(stderr, "uso: atelie_compare <antes> <depois> [diferença.png], ou só <foto>\n"), 2;
    const Pixels a = open_photo(argv[1]);
    if (argc == 2) return describe(a);
    const Pixels b = open_photo(argv[2]);
    if (a.width != b.width || a.height != b.height) return fprintf(stderr, "tamanhos diferentes: %d x %d e %d x %d\n", a.width, a.height, b.width, b.height), 2;

    Pixels shown{a.width, a.height, 3, std::vector<uint8_t>(a.data.size())};
    size_t changed = 0;
    int most = 0, at_x = 0, at_y = 0, left = a.width, top = a.height, right = 0, bottom = 0;
    double sum = 0;
    for (int y = 0; y < a.height; y++) for (int x = 0; x < a.width; x++) {
        const size_t i = (size_t(y) * size_t(a.width) + size_t(x)) * 3;
        int step = 0;                                       // a cor que mais mudou neste ponto
        for (size_t c = 0; c < 3; c++) { const int d = std::abs(int(a.data[i + c]) - int(b.data[i + c])); step = std::max(step, d), sum += d; }
        const int back = light(&a.data[i]) / 5;             // a foto de antes, bem escura, para se achar o lugar
        shown.data[i] = uint8_t(step ? std::min(255, 110 + step * 4) : back), shown.data[i + 1] = uint8_t(step ? std::min(255, step * 4) : back), shown.data[i + 2] = uint8_t(back);
        if (!step) continue;
        changed++, left = std::min(left, x), right = std::max(right, x), top = std::min(top, y), bottom = std::max(bottom, y);
        if (step > most) most = step, at_x = x, at_y = y;
    }
    if (argc == 4) {
        const auto png = encode_png(shown.data.data(), shown.width, shown.height, 3);
        if (!save_file(argv[3], png.data(), png.size())) return fprintf(stderr, "não gravou: %s\n", argv[3]), 2;
    }
    if (!changed) return puts("iguais"), 0;
    const double points = double(a.width) * double(a.height);
    printf("diferentes: %zu ponto(s), %.4f%%; até %d de 255, em %d,%d; em média %.4f; entre %d,%d e %d,%d\n", changed, double(changed) / points * 100, most, at_x, at_y, sum / points / 3, left, top, right, bottom);
    return 1;
}
