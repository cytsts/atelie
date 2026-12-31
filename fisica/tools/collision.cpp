// SPDX-License-Identifier: MIT
// Mostra o que para quem anda numa cena: os números, e uma foto feita só de raios, sem placa de vídeo.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>

#include "atelie/image.h"
#include "atelie/library.h"
#include "atelie/model.h"
#include "atelie/solids.h"

using namespace atelie;
namespace fs = std::filesystem;

static bool numbers(const char* text, Vec3& v) { return text && sscanf(text, "%f,%f,%f", &v.x, &v.y, &v.z) == 3; }

int main(int argc, char** argv) {
    std::string file, photo;
    Vec3 eye, to;
    bool has_eye = false, has_to = false, bad = argc < 2;
    for (int i = 1; i < argc; i++) {
        const std::string_view a = argv[i];
        if (a == "--de") bad |= !(has_eye = numbers(argv[++i], eye));
        else if (a == "--para") bad |= !(has_to = numbers(argv[++i], to));
        else if (a.starts_with('-') || !photo.empty()) bad = true;
        else (file.empty() ? file : photo) = a;
        if (i >= argc) break;
    }
    if (bad || file.empty()) return fprintf(stderr, "uso: colisao CENA_OU_MODELO [FOTO.png] [--de x,y,z] [--para x,y,z]\n"), 2;

    const std::string folder = fs::path(file).has_parent_path() ? fs::path(file).parent_path().generic_string() : ".", name = fs::path(file).filename().generic_string();
    Library library(folder);
    Flaws flaws;
    Scene all;
    if (name.ends_with(".cena.toml")) {
        std::string why;
        const Scene* scene = library.find(name, why);
        if (!scene) return printf("%s: %s\n", file.c_str(), why.c_str()), 1;
        all = library.whole(*scene, name, flaws);
    } else all.pieces["modelo"].fields.emplace("malha.arquivo", name);

    World world;
    const Solids solids(world, all, [&](const std::string& path, std::string& why) { return load_mesh(library.path(path), why); }, flaws);
    for (const auto& f : flaws) printf("%s\n", f.say().c_str());
    if (solids.bodies.empty()) return printf("%s: nada aqui para quem anda\n", file.c_str()), 1;
    const Vec3 size = solids.high - solids.low;
    printf("%zu corpos de %zu formas, com %zu triângulos, em %.1f x %.1f x %.1f m\n", solids.bodies.size(), solids.shapes, solids.triangles, double(size.x), double(size.y), double(size.z));
    std::map<std::string, size_t> each;                     // o que mais enche a cena é o primeiro a rever
    for (const auto& [id, body] : solids.bodies) each[all.pieces.at(id).text("malha.arquivo", "(só colisao.medida)")]++;
    std::vector<std::pair<size_t, std::string>> most;
    for (const auto& [path, times] : each) most.emplace_back(times, path);
    std::sort(most.rbegin(), most.rend());
    for (size_t i = 0; i < most.size() && i < 10; i++) printf("%6zu x %s\n", most[i].first, most[i].second.c_str());
    printf("ler os arquivos    %7.1f ms\nfazer as formas    %7.1f ms\npôr no mundo       %7.1f ms\n", double(solids.reading * 1000), double(solids.making * 1000), double(solids.placing * 1000));
    if (photo.empty()) return !flaws.empty();

    constexpr int Wide = 1280, High = 720;
    if (!has_to) to = (solids.low + solids.high) * .5f;
    if (!has_eye) eye = to + normalize(Vec3{-.7f, -1, .55f}) * (length(size) * .8f);
    const Vec3 ahead = normalize(to - eye), right = normalize(cross(ahead, {0, 0, 1})), up = cross(right, ahead), sun = normalize(Vec3{-.6f, -.35f, .75f});
    const float far = length(eye - to) + length(size) * 2, open = std::tan(.45f);
    std::vector<uint8_t> image(size_t(Wide) * High * 3);
    const auto start = std::chrono::steady_clock::now();
    size_t rays = 0;
    for (int y = 0; y < High; y++) for (int x = 0; x < Wide; x++) {
        const Vec3 way = normalize(ahead + right * ((float(x) + .5f) / Wide * 2 - 1) * open + up * ((1 - (float(y) + .5f) / High * 2) * open * High / Wide));
        Vec3 color{.62f, .72f, .82f};
        if (const auto hit = world.ray(eye, way * far); rays++, hit) {
            const Vec3 n = dot(hit->normal, way) > 0 ? -hit->normal : hit->normal;
            float light = std::max(0.f, dot(n, sun));
            if (light > 0) light *= world.ray(hit->at + n * .02f, sun * far) ? 0.f : 1.f, rays++;
            const uint64_t k = (hit->body.id >> 32) * 0x9E3779B97F4A7C15u;  // cada corpo com um tom
            const Vec3 tint{.62f + float(k >> 56) / 1200, .60f + float(k >> 48 & 255) / 1200, .56f + float(k >> 40 & 255) / 1200};
            color = tint * (.30f + .14f * n.z + .75f * light);
        }
        for (int c = 0; c < 3; c++) image[(size_t(y) * Wide + size_t(x)) * 3 + size_t(c)] = uint8_t(std::pow(std::clamp(color[c], 0.f, 1.f), 1 / 1.6f) * 255);
    }
    printf("%zu raios           %7.1f ms\n", rays, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    const auto png = encode_png(image.data(), Wide, High, 3);
    if (!save_file(photo, png.data(), png.size())) return printf("%s: não consegui gravar\n", photo.c_str()), 1;
    return !flaws.empty();
}
