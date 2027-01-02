// SPDX-License-Identifier: MIT
// Uma parede e muitas peças atrás dela, feitas aqui. Sem janela, a câmera vira e anda em passos, e em cada um a foto do primeiro quadro, com a
// placa escolhendo o que se desenha, tem de ser a mesma de quando tudo vai para ela, ponto por ponto. De cara para a parede, quase nada é desenhado.
// No fim entram cópias de malha com ossos, atrás e na frente da parede: a foto continua a mesma, e a pose de quem está atrás aparece por cima dela.
//   atelie_hidden --sem-janela                     confere
//   atelie_hidden --sem-janela --fotos <pasta>     e guarda a foto de cada passo, dos dois jeitos, para olhar
//   atelie_hidden --sem-janela --sem-recurso       como numa placa que não pode escolher: tem de cair no desenho de antes, e dizer
//   atelie_hidden --sem-janela --medir [peças]     o tempo do quadro numa cena grande, com a placa escolhendo e sem
#include <chrono>
#include <cstdio>
#include <iterator>

#include "atelie/models.h"
#include "atelie/program.h"

using namespace atelie;
static constexpr auto Read = RESOURCE_STATE_SHADER_RESOURCE, Paint = RESOURCE_STATE_RENDER_TARGET, Sink = RESOURCE_STATE_DEPTH_WRITE;
static constexpr float Degree = 3.14159265f / 180;
static constexpr int Skipped = 77;                          // o que o ctest entende como pulado

static Mesh colored(Vec3 color) {
    Mesh m;
    m.materials.push_back({.name = "cor", .color = {color.x, color.y, color.z, 1}, .rough = .8f, .metal = 0});
    return m;
}
static void close(Mesh& m) { m.levels.push_back({{{0, 0, uint32_t(m.indices.size())}}, 0}), finish(m); }
static void face(Mesh& m, Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 n) {  // quatro cantos, no sentido contrário ao do relógio para quem vê de fora
    const uint32_t first = uint32_t(m.points.size());
    for (Vec3 p : {a, b, c, d}) m.points.push_back({p, {int8_t(n.x * 127), int8_t(n.y * 127), int8_t(n.z * 127), 0}});
    for (uint32_t k : {0u, 1u, 2u, 0u, 2u, 3u}) m.indices.push_back(first + k);
}
static Mesh box(Vec3 color) {                               // um metro de lado, de pé no chão
    Mesh m = colored(color);
    const float l = -.5f, h = .5f;
    face(m, {h, l, 0}, {h, h, 0}, {h, h, 1}, {h, l, 1}, {1, 0, 0}), face(m, {l, h, 0}, {l, l, 0}, {l, l, 1}, {l, h, 1}, {-1, 0, 0});
    face(m, {h, h, 0}, {l, h, 0}, {l, h, 1}, {h, h, 1}, {0, 1, 0}), face(m, {l, l, 0}, {h, l, 0}, {h, l, 1}, {l, l, 1}, {0, -1, 0});
    face(m, {l, l, 1}, {h, l, 1}, {h, h, 1}, {l, h, 1}, {0, 0, 1}), face(m, {l, h, 0}, {h, h, 0}, {h, l, 0}, {l, l, 0}, {0, 0, -1});
    return close(m), m;
}
static Mesh bendy(Vec3 color) {                             // a caixa com dois ossos: um puxa os pontos de baixo, o outro os de cima
    Mesh m = box(color);
    for (const Point& p : m.points) m.pulls.push_back({{uint16_t(p.p.z > .5f ? 1 : 0), 0, 0, 0}, {255, 0, 0, 0}});
    return m;
}
static Mesh pillar(Vec3 color) {                            // redondo, com faces de sobra, para ter versões de longe
    Mesh m = colored(color);
    constexpr int Sides = 32, Rings = 8;
    const auto around = [](int k, float z) { return Vec3{.5f * std::cos(float(k) * 2 * 3.14159265f / Sides), .5f * std::sin(float(k) * 2 * 3.14159265f / Sides), z}; };
    for (int r = 0; r < Rings; r++) for (int k = 0; k < Sides; k++) {
        const float low = float(r) / Rings, high = float(r + 1) / Rings;
        face(m, around(k, low), around(k + 1, low), around(k + 1, high), around(k, high), around(k, 0) * 2);
    }
    const uint32_t top = uint32_t(m.points.size());
    for (int k = 0; k < Sides; k++) m.points.push_back({around(k, 1), {0, 0, 127, 0}});
    for (uint32_t k = 1; k + 1 < Sides; k++) m.indices.insert(m.indices.end(), {top, top + k, top + k + 1});
    return close(m), add_levels(m), m;
}

class HiddenTest : public Program {
public:
    bool no_feature = false, measuring = false;
    std::string photos;
    size_t many = 960;

    bool open() override {
        models.open(renderer, queue), clock.open(renderer, queue, quality);
        const int wall = models.add(box({.55f, .55f, .55f}));
        for (Vec3 color : {Vec3{.8f, .1f, .1f}, Vec3{.1f, .7f, .1f}, Vec3{.1f, .2f, .9f}}) models.add(box(color));
        const int round = models.add(pillar({.9f, .8f, .1f}));
        bent = models.add(bendy({.9f, .1f, .8f}));
        // A parede atravessa a cena; as peças ficam atrás, e também além das duas pontas dela. Umas passam da altura da parede.
        const float reach = measuring ? 60.f : 30.f, length = measuring ? 100.f : 16.f;
        copies.push_back({wall, {{length, 0, 0}, {0, .4f, 0}, {0, 0, 5}, {0, 10, 0}}});
        uint32_t seed = 7;
        const auto random = [&] { return float((seed = seed * 1664525u + 1013904223u) >> 8) / 16777216.f; };
        const size_t rows = size_t(std::sqrt(double(many) * .6)), columns = (many + rows - 1) / rows;
        for (size_t k = 0; k < many; k++) {
            const float x = -reach + 2 * reach * (float(k % columns) + random() * .6f) / float(columns), y = 13 + 50 * (float(k / columns) + random() * .6f) / float(rows);
            const float turn = random() * 6.2831853f, wide = .4f + .8f * random(), tall = k % 7 ? .5f + 2.5f * random() : 7, c = std::cos(turn) * wide, s = std::sin(turn) * wide;
            const float flip = k % 5 ? 1.f : -1.f;          // uma em cada cinco, espelhada
            copies.push_back({k % 3 ? 1 + int(k % 4) % 3 : round, {{c * flip, s * flip, 0}, {-s, c, 0}, {0, 0, tall}, {x, y, 0}}});
        }
        if (no_feature) models.cannot_hide = "o teste pediu";
        return true;
    }
    void close() override { models.close(), clock.close(); }
    void add_shaders() override { models.add_shaders(); }
    void remove_shaders() override { models.remove_shaders(); }
    void add_targets(int w, int h) override { image = make_target(renderer, TinyImageFormat_R8G8B8A8_UNORM, w, h, "imagem pronta"), depth = make_target(renderer, TinyImageFormat_D32_SFLOAT, w, h, "fundo"); }
    void remove_targets() override { release(renderer, image), release(renderer, depth); }
    void add_pipelines() override { models.add_pipelines(TinyImageFormat_R8G8B8A8_UNORM, TinyImageFormat_D32_SFLOAT); }
    void remove_pipelines() override { models.remove_pipelines(); }

    RenderTarget* draw(Cmd* cmd, int f) override {
        clock.begin(cmd, f);
        clock.measure(cmd, Effect("modelos", Level::Phone), [&] {
            transition(cmd, {{image, Read, Paint}, {depth, Read, Sink}});
            const auto start = std::chrono::steady_clock::now();
            models.draw(cmd, f, camera, day, copies, image, depth);
            choosing = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            unbind_targets(cmd), transition(cmd, {{image, Paint, Read}, {depth, Sink, Read}});
        });
        clock.end(cmd);
        return image;
    }
    int check(const std::vector<std::string>&) override {
        if (!no_feature && !models.cannot_hide.empty()) { printf("pulado: aqui a placa não pode escolher, e o desenho é o de antes: %s\n", models.cannot_hide.c_str()); return Skipped; }
        return measuring ? measure() : turn();
    }

private:
    struct Stand { Vec3 eye; float yaw, pitch; };
    static constexpr Stand Facing{{0, 6, 1.7f}, 0, 0};      // de cara para a parede, que toma a tela inteira
    void stand(const Stand& s) { camera.eye = s.eye, camera.front = {std::cos(s.pitch * Degree) * std::sin(s.yaw * Degree), std::cos(s.pitch * Degree) * std::cos(s.yaw * Degree), std::sin(s.pitch * Degree)}; }
    Models::Count shoot(bool hide, std::vector<unsigned char>& picture) {  // um quadro só, e quantas cópias foram nele
        models.hide_covered = hide, render(), picture = photo(), models.recount();
        if (!photos.empty()) save_photo(photos + "/passo-" + std::to_string(shot++ / 2) + (hide ? "-placa.png" : "-processador.png"));
        return models.count;
    }
    int turn() {
        int errors = 0;
        const auto expect = [&](bool ok, const char* what) { printf("%s %s\n", ok ? "certo:" : "ERRO:", what), errors += !ok; };
        static constexpr Stand steps[] = {
            {{0, 0, 1.7f}, 0, 0}, {{0, 0, 1.7f}, 12, 0}, {{0, 0, 1.7f}, 24, 2}, {{0, 0, 1.7f}, 36, 4}, {{0, 0, 1.7f}, 48, 4}, {{0, 0, 1.7f}, 62, 0}, {{0, 0, 1.7f}, 80, 0},  // vira para a direita, até a ponta da parede
            {{0, 0, 1.7f}, 20, 0}, {{0, 0, 1.7f}, -45, 8}, {{0, 0, 1.7f}, -75, 0},                                                                                           // volta de uma vez, para o outro lado
            {{3, 0, 1.7f}, 0, 0}, {{6, 0, 1.7f}, 0, 0}, {{9, 0, 1.7f}, 0, 0}, {{12, 2, 1.7f}, -10, 0},                                                                       // anda de lado, até passar da quina
            {{0, 40, 14}, 180, -35}, {{0, 11.5f, 1.7f}, 0, 0}, {{-9, 8, .6f}, 30, 12}, Facing};                                                                               // pula para trás da parede, e volta
        std::vector<unsigned char> with, without, before;
        bool same = true, fewer = true, moved = true;
        size_t late = 0;
        for (size_t k = 0; k < std::size(steps); k++) {
            stand(steps[k]);
            const auto chosen = shoot(true, with), all = shoot(false, without);
            if (k % 2) render();                            // assim a placa escolhe ora no quadro de um número, ora no do outro
            size_t different = with.size() == without.size() && !with.empty() ? 0 : 1;
            for (size_t i = 0; i < with.size() && i < without.size(); i++) different += with[i] != without[i];
            printf("passo %2zu: %4zu cópias com o processador escolhendo, %4zu com a placa, %3zu delas na segunda passada; %zu pontos diferentes\n", k, all.copies, chosen.copies, chosen.late, different);
            same &= !different, fewer &= chosen.copies <= all.copies && chosen.copies > 0, moved &= with != before, late += chosen.late, before = with;
        }
        expect(same, "em todo passo, o primeiro quadro com a placa escolhendo é a mesma foto de quando tudo é desenhado");
        expect(fewer && moved, "a placa nunca desenha mais cópias do que o processador mandaria, e cada passo mostra outra coisa");
        Models::Count chosen, all;
        for (int i = 0; i < 3; i++) chosen = shoot(true, with);  // parado: o que ficou tapado sai da lista, e nada mais aparece
        all = shoot(false, without);
        printf("de cara para a parede: %zu cópias com o processador escolhendo, %zu com a placa\n", all.copies, chosen.copies);
        if (no_feature) {
            expect(chosen.copies == all.copies && late == 0 && with == without, "sem o recurso, o desenho é o de antes: as mesmas cópias e a mesma foto");
            return errors + bones();
        }
        expect(all.copies > 100 && chosen.copies <= 2 && chosen.late == 0 && with == without, "de cara para a parede, as cópias atrás dela não são desenhadas, e a foto é a mesma");
        expect(late > 20, "o que aparece ao virar é desenhado no mesmo quadro, na segunda passada");
        return errors + bones();
    }
    // Cópias de malha com ossos: quem as escolhe é o processador, no mesmo quadro em que a placa escolhe as outras. A de trás da parede, parada,
    // fica inteira atrás dela; na pose, os pontos de cima sobem seis metros e aparecem por cima. Julgada pela caixa da malha parada, ela sumiria.
    int bones() {
        int errors = 0;
        const auto expect = [&](bool ok, const char* what) { printf("%s %s\n", ok ? "certo:" : "ERRO:", what), errors += !ok; };
        static const Affine rising[2] = {{}, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0, 0, 6}}}, leaning[2] = {{}, {{1, 0, 0}, {0, 1, 0}, {.6f, 0, 1}, {0, 0, 1.5f}}};
        std::vector<unsigned char> with, without;
        Models::Count alone, chosen, all;
        stand(Facing);
        for (int i = 0; i < 2; i++) alone = shoot(true, with);  // antes de elas entrarem
        const size_t behind = copies.size();
        copies.push_back({bent, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0, 13, 0}}, rising});    // atrás da parede
        copies.push_back({bent, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {-2, 5, 0}}, leaning});   // na frente dela, inclinada
        copies.push_back({bent, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {2.5f, 6, 0}}});          // na frente, sem pose
        static constexpr Stand Over{{0, 0, 1.7f}, 0, 8};    // de frente, olhando um pouco para cima: as três na tela, e a parede não a toma inteira
        static constexpr Stand stands[] = {Over, {{0, 0, 1.7f}, 30, 6}, {{12, 2, 1.7f}, -10, 0}, {{0, 40, 14}, 180, -35}, {{-9, 8, .6f}, 30, 12}, Facing};
        bool same = true;
        for (const Stand& s : stands) {
            stand(s);
            for (int again = 0; again < 2; again++) {       // o primeiro quadro de cada lugar, e o seguinte
                chosen = shoot(true, with), all = shoot(false, without);
                size_t different = with.size() == without.size() && !with.empty() ? 0 : 1;
                for (size_t i = 0; i < with.size() && i < without.size(); i++) different += with[i] != without[i];
                printf("com ossos: %4zu cópias com o processador escolhendo, %4zu com a placa; %zu pontos diferentes\n", all.copies, chosen.copies, different);
                same &= !different;
            }
        }
        expect(same, "com cópias de malha com ossos atrás e na frente da parede, a foto com a placa escolhendo é a mesma");
        expect(chosen.copies == alone.copies + 1 && chosen.copies <= all.copies, "de cara para a parede, a cópia com ossos atrás dela entra na conta: é desenhada, e mais nenhuma");
        stand(Over), shoot(true, with);
        copies[behind].bones = nullptr;                     // parada, a de trás some atrás da parede
        shoot(true, without), copies[behind].bones = rising;
        size_t risen = 0;
        for (size_t i = 0; i + 2 < with.size() && i + 2 < without.size(); i += 3) risen += with[i] != without[i] || with[i + 1] != without[i + 1] || with[i + 2] != without[i + 2];  // três números por ponto
        printf("a pose da cópia de trás muda %zu pontos da foto\n", risen);
        expect(risen > 200, "a cópia atrás da parede aparece por cima dela na pose, e não é dada como tapada pela caixa da malha parada");
        copies.resize(behind);
        return errors;
    }
    int measure() {
        printf("%zu cópias, em %dx%d\n", copies.size(), width(), height());
        static constexpr std::pair<const char*, Stand> stands[] = {{"atrás da parede", {{0, 4, 1.7f}, 0, 0}}, {"pela ponta da parede", {{55, 4, 1.7f}, -30, 0}}, {"de cima, por cima da parede", {{0, -20, 45}, 0, -35}}};
        for (const auto& [name, where] : stands) for (bool hide : {false, true}) {
            stand(where), models.hide_covered = hide;
            std::vector<double> card, processor;
            for (const auto start = std::chrono::steady_clock::now(); std::chrono::steady_clock::now() - start < std::chrono::milliseconds(400);) render();  // a placa parada anda devagar: primeiro ela acorda
            for (int i = 0; i < 80; i++) render(), card.push_back(clock.total()), processor.push_back(choosing);
            std::sort(card.begin(), card.end()), std::sort(processor.begin(), processor.end()), models.recount();
            printf("%-26s %-22s %7.3f ms na placa, %6.3f ms no processador, %6zu cópias, %7.2f milhões de triângulos, %4zu desenhos\n", name, hide ? "a placa escolhe" : "o processador escolhe", card[card.size() / 2], processor[processor.size() / 2],
                   models.count.copies, double(models.count.triangles) / 1e6, models.count.draws);
        }
        return 0;
    }

    Models models;
    GpuClock clock;
    Camera camera{.lens = 70};
    Daylight day{.to_sun = {-.5f, -.6f, .7f}, .sun = {1.1f, 1.f, .9f}, .sky = {.22f, .26f, .34f}, .ground = {.12f, .11f, .1f}};
    std::vector<Copy> copies;
    RenderTarget *image = nullptr, *depth = nullptr;
    double choosing = 0;
    int shot = 0, bent = 0;
};

int main(int argc, char** argv) {
    Options options;
    options.name = "Tapado", options.width = 640, options.height = 360;
    static HiddenTest test;
    bool folder = false;
    for (const auto& r : read_options(argc, argv, options)) {
        if (folder) test.photos = std::filesystem::absolute(r).string(), std::filesystem::create_directories(test.photos), folder = false;
        else if (r == "--fotos") folder = true;
        else if (r == "--sem-recurso") test.no_feature = true;
        else if (r == "--medir") test.measuring = true, test.many = 20000;
        else if (test.measuring && atol(r.c_str()) > 0) test.many = size_t(atol(r.c_str()));
    }
    return run(argc, argv, test, options, {"conferir"});
}
