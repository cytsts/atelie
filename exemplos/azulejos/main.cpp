// SPDX-License-Identifier: MIT
// Um mapa de azulejos: uma ilha com grama, caminho, muro e piso, feita por comandos, em que a borda se acerta sozinha. E um de mil por mil, para medir.
//   azulejos                                   abre a janela
//   azulejos --sem-janela <foto.png>           guarda a imagem, sem janela nem teclado
//   azulejos --sem-janela --mil <foto.png>     com o mapa de 1000 × 1000: diz quanto custou de perto e de longe, e guarda a imagem de longe
//   azulejos --sem-janela --provas <pasta>     a foto e o tempo dos dois, para ferramentas/comparar.py
//   azulejos --ensaio <foto.png>               abre a janela, guarda como ela aparece e fecha
//   azulejos --mapa <arquivo.mapa.toml> ...    grava também o mapa da ilha, como o Ateliê o escreve
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>

#include "art.h"
#include "atelie/brush_renderer.h"
#include "atelie/program.h"
#include "atelie/proof.h"
#include "atelie/sprite_renderer.h"
#include "atelie/tilemap_commands.h"

using namespace atelie;
static constexpr float Tall = 256;                          // quantos pontos da cena cabem na altura da tela: dezesseis azulejos
static constexpr Effect Tiles{"azulejos", Level::Phone};
static double now_ms() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// A folha, os terrenos e as camadas, de trás para a frente. A grama e o caminho têm a beira transparente, e o que está embaixo aparece.
static const char* const Setup[] = {
    "folha colunas=16",
    "terreno numero=\"grama\" nome=\"Grama\" regra=\"vizinhos\" primeiro=1",
    "terreno numero=\"caminho\" nome=\"Caminho de terra\" regra=\"lados\" primeiro=48",
    "terreno numero=\"muro\" nome=\"Muro de pedra\" regra=\"lados\" primeiro=64 solido=true",
    "camada numero=\"agua\" nome=\"Água\" ordem=-4",
    "camada numero=\"chao\" nome=\"Chão\" ordem=-3",
    "camada numero=\"caminho\" nome=\"Caminhos\" ordem=-2",
    "camada numero=\"casa\" nome=\"Muros e piso\" ordem=-1",
};
// A ilha, como uma pessoa a pintaria: retângulos de terreno, um lago apagado no meio, um cercado fechado e o balde para o piso dele.
static const char* const Island[] = {
    "nomear nome=\"Ilha do exemplo\"",
    "pintar camada=\"agua\" em=[-14, -10] ate=[41, 24] azulejo=0",
    "pintar camada=\"chao\" em=[2, 2] ate=[22, 12] terreno=\"grama\"",
    "pintar camada=\"chao\" em=[5, 0] ate=[13, 3] terreno=\"grama\"",
    "pintar camada=\"chao\" em=[18, 5] ate=[26, 14] terreno=\"grama\"",
    "pintar camada=\"chao\" em=[0, 6] ate=[3, 9] terreno=\"grama\"",
    "pintar camada=\"chao\" em=[8, 12] ate=[12, 14] terreno=\"grama\"",
    "apagar camada=\"chao\" em=[6, 6] ate=[9, 8]",
    "apagar camada=\"chao\" em=[22, 2] ate=[22, 3]",
    "pintar camada=\"caminho\" em=[3, 10] ate=[21, 10] terreno=\"caminho\"",
    "pintar camada=\"caminho\" em=[11, 2] ate=[11, 13] terreno=\"caminho\"",
    "pintar camada=\"caminho\" em=[21, 10] ate=[21, 12] terreno=\"caminho\"",
    "pintar camada=\"casa\" em=[14, 4] ate=[20, 8] terreno=\"muro\"",
    "apagar camada=\"casa\" em=[15, 5] ate=[19, 7]",
    "preencher camada=\"casa\" em=[17, 6] azulejo=80",
    "pintar camada=\"casa\" em=[17, 8] azulejo=80",
    "pintar camada=\"caminho\" em=[17, 9] ate=[17, 10] terreno=\"caminho\"",
    "pintar camada=\"casa\" em=[4, 4] azulejo=82",
    "pintar camada=\"casa\" em=[24, 7] azulejo=82",
    "pintar camada=\"casa\" em=[13, 12] azulejo=81",
    "pintar camada=\"casa\" em=[7, 3] azulejo=81",
    "pintar camada=\"casa\" em=[23, 12] azulejo=81",
};

class Tiles2D : public Program {
public:
    std::string rehearsal, save_map;
    bool proofs = false, many = false;

    bool open() override {
        if (!brush.open({"Fonts/NotoSans-Regular.ttf"})) return fail("Falta a letra NotoSans-Regular.ttf ao lado do programa.");
        on_gpu.open(renderer, queue), words.open(renderer, brush), clock.open(renderer, queue, quality);
        sheet = on_gpu.add(paint_tiles(), Filter::Point);
        for (const char* line : Setup) if (const Answer a = island.run(line); !a.ok) return fail(a.said);
        if (const Answer a = island.run(std::vector<std::string>(std::begin(Island), std::end(Island))); !a.ok) return fail(a.said);
        Flaws flaws;
        if (!save_map.empty() && !island.map().save(save_map, flaws)) return fail(flaws[0].say());
        marks = sprites.add_layer({.name = "marca", .order = 10});
        actions.bind(Left, {K_A, K_LEFTARROW, GPAD_LEFT, Source::stick(GPAD_LX, -1), Source::pull(Way::Left)});
        actions.bind(Right, {K_D, K_RIGHTARROW, GPAD_RIGHT, Source::stick(GPAD_LX, 1), Source::pull(Way::Right)});
        actions.bind(Up, {K_W, K_UPARROW, GPAD_UP, Source::stick(GPAD_LY, 1), Source::pull(Way::Up)});
        actions.bind(Down, {K_S, K_DOWNARROW, GPAD_DOWN, Source::stick(GPAD_LY, -1), Source::pull(Way::Down)});
        actions.bind(Nearer, {K_E, GPAD_R1}), actions.bind(Farther, {K_Q, GPAD_L1});
        actions.bind(PaintGrass, {K_1, GPAD_A}), actions.bind(PaintPath, {K_2, GPAD_B}), actions.bind(PaintWall, {K_3, GPAD_Y}), actions.bind(Erase, {K_X, GPAD_X}), actions.bind(Bucket, {K_B});
        actions.bind(Undo, {K_Z}), actions.bind(Redo, {K_Y}), actions.bind(Many, {K_T}), actions.bind(Reset, {K_R}), actions.bind(Fullscreen, {K_F11}), actions.bind(Quit, {K_ESCAPE, GPAD_START});
        return true;
    }
    void close() override { clock.close(), words.close(), on_gpu.close(); }
    void add_shaders() override { on_gpu.add_shaders(), words.add_shaders(); }
    void remove_shaders() override { words.remove_shaders(), on_gpu.remove_shaders(); }
    void add_targets(int w, int h) override { image = make_target(renderer, TinyImageFormat_R8G8B8A8_UNORM, w, h, "imagem pronta"); }
    void remove_targets() override { release(renderer, image); }
    void add_pipelines() override { on_gpu.add_pipelines(), words.add_pipelines(); }
    void remove_pipelines() override { words.remove_pipelines(), on_gpu.remove_pipelines(); }

    void update(float dt) override {
        if (!rehearsal.empty()) {                           // o ensaio fica parado, para a foto sair igual à que não tem janela
            if ((waited += dt) > 1 && !asked) photograph_window(rehearsal), asked = true;
            if (waited > 1.5f) quit();
            return;
        }
        if (actions.pressed(Quit)) quit();
        if (actions.pressed(Fullscreen)) toggle_fullscreen();
        if (actions.pressed(Many)) many = !many;
        if (actions.pressed(Reset)) at = Middle, nearer = 0;
        nearer = std::clamp(nearer + int(actions.pressed(Nearer)) - int(actions.pressed(Farther)), -3, 6);
        at.x += (actions.value(Right) - actions.value(Left)) * 120 * dt, at.y += (actions.value(Down) - actions.value(Up)) * 120 * dt;
        // Pintar com o mouse é do editor. Aqui as teclas chamam os mesmos comandos, no lugar do meio da tela, para ver a borda se acertar.
        const std::string here = " em=[" + std::to_string(int(std::floor(at.x / 16))) + ", " + std::to_string(int(std::floor(at.y / 16))) + "]";
        const auto does = [&](const std::vector<std::string>& lines) { const Answer a = editor().run(lines); said = a.ok ? a.said + (a.said == "1" ? " lugar mudou" : " lugares mudaram") : a.said; };
        if (actions.pressed(PaintGrass)) does({"pintar camada=\"chao\"" + here + " terreno=\"grama\""});
        if (actions.pressed(PaintPath)) does({"pintar camada=\"caminho\"" + here + " terreno=\"caminho\""});
        if (actions.pressed(PaintWall)) does({"pintar camada=\"casa\"" + here + " terreno=\"muro\""});
        if (actions.pressed(Erase)) does({"apagar camada=\"casa\"" + here, "apagar camada=\"caminho\"" + here, "apagar camada=\"chao\"" + here});
        if (actions.pressed(Bucket)) does({"preencher camada=\"chao\"" + here + " terreno=\"grama\""});
        if (actions.pressed(Undo)) said = "desfeito: " + editor().undo();
        if (actions.pressed(Redo)) said = "refeito: " + editor().redo();
    }
    RenderTarget* draw(Cmd* cmd, int frame) override {
        const double start = now_ms();
        camera.zoom = far ? 1 : std::max(1.f, Camera2D::fit(scene_height(), Tall) + float(nearer)), camera.at = at, camera.points_per_metre = 16;  // um azulejo vale um metro
        sprites.list.clear();
        const size_t shown = show(editor().map(), sprites, camera, scene_width(), scene_height(), sheet);
        choosing = now_ms() - start;
        if (has_window() && rehearsal.empty()) sprites.list.push_back({.image = sheet, .layer = marks, .region = cell(Mark, 16, 16, 16), .at = {std::floor(at.x / 16) * 16, std::floor(at.y / 16) * 16}, .anchor = {0, 0}});
        sprites.arrange(camera, on_gpu.sheets, scene_width(), scene_height());
        seen = shown;
        clock.begin(cmd, frame);
        transition(cmd, {{image, RESOURCE_STATE_SHADER_RESOURCE, RESOURCE_STATE_RENDER_TARGET}}), bind_targets(cmd, {image}, LOAD_ACTION_CLEAR);
        clock.measure(cmd, Tiles, [&] { on_gpu.draw(cmd, frame, sprites, scene_width(), scene_height()); });
        arranging = now_ms() - start;
        unbind_targets(cmd), transition(cmd, {{image, RESOURCE_STATE_RENDER_TARGET, RESOURCE_STATE_SHADER_RESOURCE}}), clock.end(cmd);
        return image;
    }
    void draw_on_top(Cmd* cmd, int frame) override {        // as letras, no tamanho da tela: não borram com a cena menor
        brush.begin(width(), height());
        if (has_window() && rehearsal.empty()) paint_words();
        words.draw(cmd, frame, brush, width(), height());
    }
    int check(const std::vector<std::string>& requests) override {
        if (requests.empty()) return 1;
        if (proofs) return prove(*this, clock, {{"azulejos-ilha", [this] { many = far = false; }}, {"azulejos-mil", [this] { many = far = true; }}}, requests[0]);
        size_t tiles = 0;
        for (const auto& [id, layer] : editor().map().layers) for (const auto& [key, chunk] : layer.chunks()) tiles += size_t(chunk.used);
        for (const bool away : {false, true}) {             // o mapa grande é medido duas vezes: como se joga, e com zoom 1, em que cabe mais na tela
            if (away && !many) break;
            far = away;
            double choose = 1e9, cpu = 1e9, gpu = 1e9;
            for (int i = 0; i < 40; i++) { render(); if (i > 3) choose = std::min(choose, choosing), cpu = std::min(cpu, arranging), gpu = std::min(gpu, clock.total()); }
            printf("%zu azulejos à vista de %zu no mapa, em %zu camadas, %zu desenhos, com zoom %.0f: %.3f ms a escolher, %.3f ms no processador ao todo, %.3f ms na placa\n", seen, tiles, editor().map().layers.size(), sprites.count.draws, double(camera.zoom), choose, cpu, gpu);
        }
        return save_photo(requests[0]) ? 0 : 1;
    }

private:
    enum { Left, Right, Up, Down, Nearer, Farther, PaintGrass, PaintPath, PaintWall, Erase, Bucket, Undo, Redo, Many, Reset, Fullscreen, Quit };
    static constexpr Vec2 Middle{13.5f * 16, 7 * 16};       // o meio da ilha

    MapEditor& editor() {
        if (many && big.map().layers.empty()) build_big();
        return many ? big : island;
    }
    // Mil por mil: água por baixo, e por cima milhares de retângulos de grama, caminho e muro, sorteados sempre do mesmo jeito. Aqui as operações
    // são chamadas como funções, sem guardar o desfazer: o mapa já nasce assim.
    void build_big() {
        MapEditor setup;
        for (const char* line : Setup) setup.run(line);
        TileMap map = setup.map();
        const auto rect = [&](const char* layer, const char* land, int i, int which, int w, int h) {
            const int x = int(chance(i, which) * 1000) - 500, y = int(chance(i, which + 1) * 1000) - 500;
            map.paint_terrain(layer, {x, y, std::min(499, x + w), std::min(499, y + h)}, land);
        };
        map.paint("agua", {-500, -500, 499, 499}, Water);
        for (int i = 0; i < 6000; i++) rect("chao", "grama", i, 1, 3 + int(chance(i, 3) * 24), 3 + int(chance(i, 4) * 18));
        for (int i = 0; i < 1500; i++) rect("caminho", "caminho", i, 5, i % 2 ? 0 : 6 + int(chance(i, 7) * 30), i % 2 ? 6 + int(chance(i, 7) * 30) : 0);
        for (int i = 0; i < 1500; i++) rect("casa", "muro", i, 8, i % 3 ? 0 : 2 + int(chance(i, 10) * 6), i % 3 ? 2 + int(chance(i, 10) * 6) : 0);
        big = MapEditor(std::move(map));
    }
    void paint_words() {
        const Color ink = hex(0xFFF8E7);
        char text[240];
        snprintf(text, sizeof text, "%zu azulejos à vista, %zu desenhos    %.2f ms a escolher, %.2f ms no processador, %.2f ms na placa    %s", seen, sprites.count.draws, choosing, arranging, clock.total(), said.c_str());
        brush.text(text, with(ink, .95f), 36, 28, 24, Face::Body, Align::Left, true);
        brush.floating_phrase("[W] [A] [S] [D] andar  [Q] [E] zoom  [1] grama  [2] caminho  [3] muro  [X] apagar  [B] balde  [Z] desfazer  [Y] refazer  [T] mil por mil  [R] voltar  [Esc] sair", ink, brush.width / 2, brush.height - 52, 20);
    }

    MapEditor island, big;
    Sprites sprites;
    SpriteRenderer on_gpu;
    Camera2D camera;
    Brush brush;
    BrushRenderer words;
    GpuClock clock;
    RenderTarget* image = nullptr;
    Vec2 at = Middle;
    std::string said;
    size_t seen = 0;
    int sheet = 0, marks = 0, nearer = 0;
    float waited = 0;
    double choosing = 0, arranging = 0;
    bool asked = false, far = false;
};

int main(int argc, char** argv) {
    Options options;
    options.name = "Mapa de azulejos", options.width = 1600, options.height = 900;
    const auto requests = read_options(argc, argv, options);
    static Tiles2D tiles;
    std::vector<std::string> photo;
    bool rehearsal = false;
    for (size_t i = 0; i < requests.size(); i++) {
        const std::string& r = requests[i];
        if (r == "--ensaio") rehearsal = true;
        else if (r == "--provas") tiles.proofs = true;
        else if (r == "--mil") tiles.many = true;
        else if (r == "--mapa" && i + 1 < requests.size()) tiles.save_map = std::filesystem::absolute(requests[++i]).string();
        else if (photo.empty()) photo.push_back(std::filesystem::absolute(r).string());
    }
    if (rehearsal && !photo.empty()) tiles.rehearsal = photo[0];
    return run(argc, argv, tiles, options, photo);
}
