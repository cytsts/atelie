// SPDX-License-Identifier: MIT
// A arte de começo, lida pelo motor: cada folha de quadros cabe na imagem dela e nenhum quadro é vazio, e cada azulejo tem a borda que os
// vizinhos pedem.
#include <cstdio>
#include <set>

#include "atelie/frames_file.h"
#include "atelie/image.h"
#include "atelie/tilemap.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }

static Pixels open(const std::string& path) {
    const std::vector<uint8_t> file = load_file(path);
    Pixels image = decode_image(file.data(), file.size(), 4);
    check(image.width > 0 && image.channels == 4, path + ": o motor abre a imagem");
    return image;
}
static int alpha(const Pixels& image, int x, int y) { return x < 0 || y < 0 || x >= image.width || y >= image.height ? -1 : image.data[size_t(y * image.width + x) * 4 + 3]; }

static void frames(const std::string& folder, const std::string& name, const std::set<std::string>& wanted) {
    Flaws flaws;
    const std::optional<FrameSheet> sheet = load_frames(folder + name + ".quadros.toml", flaws);
    for (const Flaw& f : flaws) printf("%s: %s\n", name.c_str(), f.say().c_str());
    check(sheet.has_value(), name + ": a folha de quadros se lê");
    if (!sheet) return;
    const Pixels image = open(folder + sheet->image);
    std::set<std::string> found;
    for (const FrameClip& clip : sheet->clips) {
        found.insert(clip.name);
        for (const FrameClip::Frame& frame : clip.frames) {
            const Region r = sheet->region(frame);
            bool inside = r.x >= 0 && r.y >= 0 && r.x + r.w <= float(image.width) && r.y + r.h <= float(image.height), drawn = false, loose = true;
            for (int y = 0; inside && y < int(r.h); y++) for (int x = 0; x < int(r.w); x++) {
                const int a = alpha(image, int(r.x) + x, int(r.y) + y);
                drawn |= a == 255;
                if ((x == 0 || x == int(r.w) - 1 || y == 0 || y == int(r.h) - 1) && a > 127) loose = false;
            }
            check(inside && drawn, name + ", " + clip.name + ": o quadro está na imagem e tem desenho");
            check(loose, name + ", " + clip.name + ": o desenho não é cortado pela beira do quadro");
        }
    }
    check(found == wanted, name + ": tem as animações que promete");
}

static void tiles(const std::string& folder) {
    Flaws flaws;
    const std::optional<TileMap> map = TileMap::load(folder + "azulejos/ilha.mapa.toml", flaws);
    for (const Flaw& f : flaws) printf("%s\n", f.say().c_str());
    check(map.has_value(), "o mapa de exemplo se lê");
    if (!map) return;
    check(map->tiles.file == "arte/azulejos/terrenos.png", "e aponta para a folha");
    const Pixels image = open(folder + "azulejos/terrenos.png");
    int around = 0, sides = 0;
    for (const auto& [id, terrain] : map->terrains) {
        if (terrain.rule == Terrain::One) continue;
        const bool full = terrain.rule == Terrain::Around;
        (full ? around : sides)++;
        for (int i = 0; i < terrain.tiles(); i++) {
            unsigned mask = 0;
            if (full) mask = around_mask(i);
            else for (int side = 0; side < 4; side++) if (i >> side & 1) mask |= 1u << 2 * side;
            const Region r = map->tiles.region(terrain.first + i);
            const int w = int(r.w), h = int(r.h);
            // Do lado em que há vizinho, o desenho chega à beira; onde não há, ela é vazia. Nos cantos, só na regra dos vizinhos.
            const int spots[8][2] = {{w / 2, 0}, {w - 1, 0}, {w - 1, h / 2}, {w - 1, h - 1}, {w / 2, h - 1}, {0, h - 1}, {0, h / 2}, {0, 0}};
            bool good = alpha(image, int(r.x) + w / 2, int(r.y) + h / 2) == 255;
            for (int k = 0; k < 8; k++) good &= alpha(image, int(r.x) + spots[k][0], int(r.y) + spots[k][1]) == (mask >> k & 1 ? 255 : 0);
            check(good, id + ": o azulejo " + std::to_string(i) + " tem a borda que os vizinhos pedem");
        }
    }
    check(around == 4 && sides == 4, "são quatro terrenos em cada regra");
}

int main(int argc, char** argv) {
    if (argc != 2) return fprintf(stderr, "uso: art PASTA-DA-ARTE\n"), 2;
    const std::string folder = std::string(argv[1]) + "/";
    std::set<std::string> walks;
    for (const char* facing : {"baixo", "cima", "esquerda", "direita"}) walks.insert(std::string("para-") + facing), walks.insert(std::string("anda-") + facing);
    for (const char* who : {"heroi", "heroina", "anciao", "guarda"}) frames(folder + "personagens/", who, walks);
    frames(folder + "personagens/", "heroi-de-lado", {"para", "anda", "pula", "cai", "pousa", "golpe", "machuca"});
    frames(folder + "personagens/", "inimigos", {"geleia", "morcego", "besouro"});
    tiles(folder);
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
