// SPDX-License-Identifier: MIT
// Personagem 2D por partes: dois personagens diferentes, tirados do mesmo arquivo de pintura, andam nas quatro direções, cada um com a folha de
// quadros que o Ateliê montou para ele.
//   personagens                                      abre a janela
//   personagens --sem-janela <foto.png> [segundos]   guarda a imagem de depois de andarem esse tempo, sem janela, e diz o quadro de cada um
//   personagens --ensaio <foto.png>                  abre a janela, guarda como ela aparece e fecha
//   personagens --folhas <pasta>                     grava a folha e as animações de cada personagem, sem abrir a placa de vídeo
//   personagens --boneco <pasta>                     grava o arquivo de pintura e as duas receitas, para abrir no Krita e montar com `personagem`
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>

#include "atelie/character.h"
#include "atelie/program.h"
#include "atelie/sprite_renderer.h"
#include "doll.h"

using namespace atelie;
static constexpr float Tall = 100, Step = 40;               // quantos pontos da cena cabem na altura da tela, e de um personagem ao vizinho

class Parade : public Program {
public:
    CharacterSheet cast[2];
    std::string rehearsal;
    float seconds = 0;                                      // quanto andam antes da foto sem janela

    bool open() override {
        on_gpu.open(renderer, queue);
        blank = on_gpu.add(Pixels{1, 1, 4, {255, 255, 255, 255}}, Filter::Point);
        for (int who = 0; who < 2; who++) {
            sheets[who] = on_gpu.add(cast[who].image, Filter::Point);  // pixel art: cada ponto da folha inteiro
            for (int facing = 0; facing < 4; facing++) walkers[who][facing].sheet = &cast[who].frames, walkers[who][facing].play(std::string("anda-") + facing_names[size_t(facing)]);
        }
        actions.bind(Fullscreen, {K_F11}), actions.bind(Quit, {K_ESCAPE, GPAD_START});
        return blank >= 0 && sheets[0] >= 0 && sheets[1] >= 0 ? true : fail("Não consegui levar as folhas para a placa de vídeo.");
    }
    void close() override { on_gpu.close(); }
    void add_shaders() override { on_gpu.add_shaders(); }
    void remove_shaders() override { on_gpu.remove_shaders(); }
    void add_targets(int w, int h) override { image = make_target(renderer, TinyImageFormat_R8G8B8A8_UNORM, w, h, "imagem pronta"); }
    void remove_targets() override { release(renderer, image); }
    void add_pipelines() override { on_gpu.add_pipelines(); }
    void remove_pipelines() override { on_gpu.remove_pipelines(); }

    void update(float dt) override {
        if (!rehearsal.empty()) {                           // o ensaio fica parado, para a foto sair igual à que não tem janela
            if ((waited += dt) > 1 && !asked) photograph_window(rehearsal), asked = true;
            if (waited > 1.5f) quit();
            return;
        }
        if (actions.pressed(Quit)) quit();
        if (actions.pressed(Fullscreen)) toggle_fullscreen();
        walk(dt);
    }
    RenderTarget* draw(Cmd* cmd, int frame) override {
        stage(), sprites.arrange(camera, on_gpu.sheets, scene_width(), scene_height());
        transition(cmd, {{image, RESOURCE_STATE_SHADER_RESOURCE, RESOURCE_STATE_RENDER_TARGET}}), bind_targets(cmd, {image}, LOAD_ACTION_CLEAR);
        on_gpu.draw(cmd, frame, sprites, scene_width(), scene_height());
        unbind_targets(cmd), transition(cmd, {{image, RESOURCE_STATE_RENDER_TARGET, RESOURCE_STATE_SHADER_RESOURCE}});
        return image;
    }
    int check(const std::vector<std::string>& requests) override {
        if (requests.empty()) return 1;
        for (long steps = std::lround(seconds * 120); steps > 0; steps--) walk(1 / 120.f);  // o mesmo tempo dá sempre a mesma foto
        render();
        for (int who = 0; who < 2; who++)
            for (int facing = 0; facing < 4; facing++) {      // o quadro da folha que a animação escolheu, e onde o canto dele caiu na foto
                const Vec2 corner = camera.to_screen(place(who, facing), sprites.layers[0], scene_width(), scene_height());
                printf("%s %s: quadro %d da folha, em %.0f %.0f, com zoom %.0f\n", DollNames[who], facing_names[size_t(facing)], walkers[who][facing].clip()->frames[size_t(walkers[who][facing].frame())].cell, double(corner.x), double(corner.y), double(camera.zoom));
            }
        printf("%d avisos de passo em %.2f s\n", steps_heard, double(seconds));
        return save_photo(requests[0]) ? 0 : 1;
    }

private:
    enum { Fullscreen, Quit };

    static Vec2 place(int who, int facing) { return {-76 + float(facing) * Step, -36 + float(who) * Step}; }  // o canto de cima à esquerda de cada um
    void walk(float dt) {                                   // quem manda é o tempo: cada um troca de quadro no tempo da receita dele
        for (auto& row : walkers) for (FramePlayer& walker : row) {
            walker.advance(dt);
            for (const std::string& cue : walker.cues) steps_heard += cue == "passo";
        }
    }
    // Uma linha por personagem e uma coluna por direção, na ordem da folha: baixo, esquerda, direita e cima.
    void stage() {
        camera.zoom = Camera2D::fit(scene_height(), Tall), camera.at = {0, 0}, camera.points_per_metre = 16;
        sprites.list.clear();
        sprites.list.push_back({.image = blank, .size = {float(scene_width()), float(scene_height())}, .color = hex(0x20263A)});
        for (int who = 0; who < 2; who++) {
            sprites.list.push_back({.image = blank, .at = {-84, -38 + float(who) * Step}, .size = {168, 36}, .anchor = {0, 0}, .color = hex(who ? 0x4A4458 : 0x3F5148), .order = 1});
            for (int facing = 0; facing < 4; facing++) sprites.list.push_back({.image = sheets[who], .region = walkers[who][facing].region(), .at = place(who, facing), .anchor = {0, 0}, .order = 2});
        }
    }

    Sprites sprites;
    SpriteRenderer on_gpu;
    FramePlayer walkers[2][4];
    Camera2D camera;
    RenderTarget* image = nullptr;
    int blank = 0, sheets[2] = {}, steps_heard = 0;
    float waited = 0;
    bool asked = false;
};

static int refuse(const Flaws& flaws) {
    for (const Flaw& f : flaws) fprintf(stderr, "%s\n", f.say().c_str());
    return 1;
}

int main(int argc, char** argv) {
    Options options;
    options.name = "Personagens por partes", options.width = 1600, options.height = 900;
    const auto requests = read_options(argc, argv, options);
    const std::string first = requests.empty() ? "" : requests[0], second = requests.size() > 1 ? std::filesystem::absolute(requests[1]).string() : "";
    const std::vector<uint8_t> painting = pack_ora(DollSide, DollSide, doll_layers());
    if (first == "--boneco") {
        bool saved = !second.empty() && save_file(second + "/boneco.ora", painting.data(), painting.size());
        for (int who = 0; who < 2; who++) saved = saved && save_file(second + "/" + DollNames[who] + ".personagem.toml", doll_recipe(who), strlen(doll_recipe(who)));
        return saved ? printf("%s: boneco.ora, %s.personagem.toml e %s.personagem.toml\n", second.c_str(), DollNames[0], DollNames[1]), 0 : (fprintf(stderr, "uso: personagens --boneco <pasta que já existe>\n"), 2);
    }

    // Do mesmo arquivo de pintura, na memória, saem os dois personagens: cada receita escolhe as opções e as cores dela.
    static Parade parade;
    std::string why;
    Flaws flaws;
    const auto parts = read_parts(decode_layers(painting.data(), painting.size(), why), flaws);
    if (!parts) return fprintf(stderr, "%s\n", why.c_str()), refuse(flaws);
    for (int who = 0; who < 2; who++) {
        const auto recipe = read_recipe(doll_recipe(who), flaws);
        auto sheet = recipe ? build_character(*parts, *recipe, flaws) : std::nullopt;
        if (!sheet) return refuse(flaws);
        if (first == "--folhas" && !save_character(*sheet, second + "/" + DollNames[who] + ".png", flaws)) return refuse(flaws);
        parade.cast[who] = std::move(*sheet);
    }
    if (first == "--folhas") return printf("%s: %s.png e %s.png, cada uma com o .quadros.toml ao lado\n", second.c_str(), DollNames[0], DollNames[1]), 0;

    std::vector<std::string> photo;
    if (first == "--ensaio") parade.rehearsal = second;
    else if (!first.empty()) photo.push_back(std::filesystem::absolute(first).string()), parade.seconds = requests.size() > 1 ? strtof(requests[1].c_str(), nullptr) : 0;
    return run(argc, argv, parade, options, photo);
}
