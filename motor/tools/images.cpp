// SPDX-License-Identifier: MIT
// Comprime as imagens da lista para a placa de vídeo: cor e máscaras em BC7, normal em BC5, recorte em BC4.
// Uso: atelie_images <lista> <pasta de saída>. Cada linha da lista: papel|maior lado|nome|arquivo, com mais arquivos se houver camadas.
// O papel é cor, orm, normal, normal_dx ou opacidade.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

#include "atelie/base.h"
#include "atelie/compress.h"

using namespace atelie;

static Pixels open_image(const std::string& file, int channels, int largest) {
    auto raw = load_file(file);
    Pixels p = decode_image(raw.data(), raw.size(), channels);
    while (p.width > largest || p.height > largest) {
        Pixels m{std::max(1, p.width / 2), std::max(1, p.height / 2), channels, {}};  // a imagem fina para em um ponto e só encurta
        m.data.resize(size_t(m.width) * size_t(m.height) * size_t(channels));
        for (int y = 0; y < m.height; y++) for (int x = 0; x < m.width; x++) for (int c = 0; c < channels; c++) {
            auto read = [&](int dx, int dy) { return int(p.data[(size_t(std::min(2 * y + dy, p.height - 1)) * size_t(p.width) + size_t(std::min(2 * x + dx, p.width - 1))) * size_t(channels) + size_t(c)]); };
            m.data[(size_t(y) * size_t(m.width) + size_t(x)) * size_t(channels) + size_t(c)] = uint8_t((read(0, 0) + read(1, 0) + read(0, 1) + read(1, 1) + 2) / 4);
        }
        p = std::move(m);
    }
    return p;
}

// O recorte da folha: em cada tamanho menor a mesma parte da folha continua passando do limite, senão a copa some de longe.
static Packed cutout(const Pixels& p) {
    constexpr float limit = .35f * 255;
    auto covered = [](const std::vector<float>& v, float scale) { size_t n = 0; for (float x : v) n += x * scale > limit; return float(n) / float(v.size()); };
    std::vector<float> now(p.data.begin(), p.data.end());
    const float target = covered(now, 1);
    Packed o{p.width, p.height, 0, {}};
    for (int w = p.width, h = p.height;; w /= 2, h /= 2) {
        float a = .25f, b = 6;
        for (int i = 0; i < 16; i++) { const float m = (a + b) / 2; (covered(now, m) < target ? a : b) = m; }
        Pixels q{w, h, 1, {}};
        for (float x : now) q.data.push_back(uint8_t(std::clamp(x * (o.mips ? (a + b) / 2 : 1.f), 0.f, 255.f)));
        const Packed single = pack_channel(q, 0);
        o.data.insert(o.data.end(), single.data.begin(), single.data.begin() + long((w + 3) / 4) * ((h + 3) / 4) * 8), o.mips++;
        if (w < 8 || h < 8) return o;
        std::vector<float> m(size_t(w / 2) * size_t(h / 2));
        for (int y = 0; y < h / 2; y++) for (int x = 0; x < w / 2; x++) {
            const float* r = &now[size_t(2 * y) * size_t(w) + size_t(2 * x)];
            m[size_t(y) * size_t(w / 2) + size_t(x)] = (r[0] + r[1] + r[w] + r[w + 1]) / 4;
        }
        now = std::move(m);
    }
}

int main(int argc, char** argv) {
    if (argc < 3) return 1;
    std::filesystem::create_directories(argv[2]);
    std::ifstream list(argv[1]);
    int made = 0;
    for (std::string line; std::getline(list, line);) {
        std::stringstream s(line);
        std::string role, largest, name, file;
        std::getline(s, role, '|'), std::getline(s, largest, '|'), std::getline(s, name, '|');
        const std::string output = std::string(argv[2]) + "/" + name + ".img";
        if (std::filesystem::exists(output)) continue;
        const int limit = atoi(largest.c_str());
        if (limit < 1 || name.empty()) { fprintf(stderr, "a linha é papel|maior lado|nome|arquivo: %s\n", line.c_str()); return 1; }
        ImageHeader header;
        std::vector<uint8_t> all;
        while (std::getline(s, file, '|')) {
            const bool single = role == "opacidade";
            Pixels p = open_image(file, 3, limit);
            if (single) {                                   // o recorte está no vermelho: há arquivo com os outros canais vazios
                for (size_t i = 0; i < p.data.size() / 3; i++) p.data[i] = p.data[3 * i];
                p.data.resize(p.data.size() / 3), p.channels = 1;
            }
            if (!p.width) { fprintf(stderr, "não abriu: %s\n", file.c_str()); return 1; }
            if (role == "normal_dx") for (size_t i = 1; i < p.data.size(); i += 3) p.data[i] = uint8_t(255 - p.data[i]);
            const Packed q = single ? cutout(p) : role.starts_with("normal") ? pack_normals(p) : pack_color(p);
            if (header.layers && (header.width != uint32_t(q.width) || header.height != uint32_t(q.height))) { fprintf(stderr, "as camadas de %s têm tamanhos diferentes: %s\n", name.c_str(), file.c_str()); return 1; }
            header.format = single ? 3 : role.starts_with("normal") ? 2 : role == "orm" ? 1 : 0;
            header.width = uint32_t(q.width), header.height = uint32_t(q.height), header.mips = uint32_t(q.mips), header.layers++;
            all.insert(all.end(), q.data.begin(), q.data.end());
        }
        header.bytes = uint32_t(all.size());
        if (!header.fits(all.size())) { fprintf(stderr, "não dá para gravar: %s\n", name.c_str()); return 1; }
        std::vector<uint8_t> f(sizeof header);
        memcpy(f.data(), &header, sizeof header);
        f.insert(f.end(), all.begin(), all.end());
        if (!save_file(output, f.data(), f.size())) return 1;
        made++;
    }
    printf("Imagens: %d feitas\n", made);
}
