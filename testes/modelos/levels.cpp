// SPDX-License-Identifier: MIT
// Uma cena 3D que se abre num nível e troca de nível e de tamanho com ela aberta, para `levels.py` conferir pela foto.
//   atelie_levels --sem-janela <foto.png>     a foto de quem abriu já assim: o nível e a tela vêm de --nivel e --tela
//   atelie_levels <pasta>                     1, 2 e 3 trocam o nível, F10 guarda a foto da janela em niveis-N.png, Esc fecha
#include <cstdio>
#include <filesystem>

#include "../motor/seen.h"
#include "atelie/models.h"
#include "atelie/program.h"
#include "atelie/view.h"

using namespace atelie;
static constexpr TinyImageFormat Light = TinyImageFormat_R16G16B16A16_SFLOAT, Far = TinyImageFormat_D32_SFLOAT, Ready = TinyImageFormat_R8G8B8A8_UNORM;
static constexpr auto Read = RESOURCE_STATE_SHADER_RESOURCE, Paint = RESOURCE_STATE_RENDER_TARGET, Sink = RESOURCE_STATE_DEPTH_WRITE;
static constexpr Effect Shapes{"modelos", Level::Phone}, Final{"tela", Level::Phone};

static Mesh box(Vec3 color) {                               // um metro de lado, com o meio na origem
    Mesh m;
    m.materials.push_back({.name = "cor", .color = {color.x, color.y, color.z, 1}, .rough = .8f, .metal = 0});
    for (int axis = 0; axis < 3; axis++) for (const float side : {-.5f, .5f}) {
        Vec3 n, u, v;
        n[axis] = side * 2, u[(axis + 1) % 3] = .5f, v[(axis + 2) % 3] = side;  // o sentido dos cantos acompanha o lado
        const uint32_t first = uint32_t(m.points.size());
        for (const Vec3 p : {-u - v, u - v, u + v, v - u}) m.points.push_back({n * .5f + p, {int8_t(n.x * 127), int8_t(n.y * 127), int8_t(n.z * 127), 0}});
        for (const uint32_t k : {0u, 1u, 2u, 0u, 2u, 3u}) m.indices.push_back(first + k);
    }
    m.levels.push_back({{{0, 0, uint32_t(m.indices.size())}}, 0}), finish(m);
    return m;
}

class Levels : public Program {
public:
    std::string folder;

    bool open() override {
        quality.limits.phone = {30, .75f};
        models.open(renderer, queue), view.open(renderer), clock.open(renderer, queue, quality);
        for (const Vec3 color : {Vec3{.8f, .1f, .05f}, Vec3{.1f, .5f, .9f}, Vec3{.5f, .5f, .4f}}) models.add(box(color));
        copies = {{0, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {-.8f, 0, .5f}}}, {1, {{.7f, .7f, 0}, {-.7f, .7f, 0}, {0, 0, 1.6f}, {.8f, .6f, .8f}}}, {2, {{9, 0, 0}, {0, 9, 0}, {0, 0, .2f}, {0, 0, -.1f}}}};
        camera.eye = {1.2f, -4.5f, 2.2f}, camera.front = normalize(Vec3{0, 0, .6f} - camera.eye);
        return true;
    }
    void close() override { clock.close(), view.close(), models.close(); }
    void add_shaders() override { models.add_shaders(), view.add_shaders(); }
    void remove_shaders() override { view.remove_shaders(), models.remove_shaders(); }
    void add_targets(int w, int h) override { light = make_target(renderer, Light, w, h, "luz", SAMPLE_COUNT_4), depth = make_target(renderer, Far, w, h, "fundo", SAMPLE_COUNT_4), image = make_target(renderer, Ready, w, h, "imagem pronta"); }
    void remove_targets() override { release(renderer, light), release(renderer, depth), release(renderer, image); }
    void add_pipelines() override { models.add_pipelines(Light, Far, SAMPLE_COUNT_4), view.add_pipelines(light, Far, Ready); }
    void remove_pipelines() override { view.remove_pipelines(), models.remove_pipelines(); }

    void update(float dt) override {
        if ((elapsed += dt) > 200) quit();                  // se o teste morrer, o programa não fica aberto
        if (!ready && elapsed > .3f) ready = true, puts("PRONTO");
        for (const auto& [key, level] : {std::pair{K_1, Level::Phone}, {K_2, Level::Medium}, {K_3, Level::High}}) if (keyboard.pressed(key)) set_level(level);
        if (keyboard.pressed(K_ESCAPE)) quit();
        if (waiting && !--waiting) printf("foto %d\n", taken);  // a foto é do quadro seguinte ao pedido
        if (keyboard.pressed(K_F10)) photograph_window(folder + "/niveis-" + std::to_string(++taken) + ".png"), waiting = 3;
        char now[120];
        snprintf(now, sizeof now, "nível %s, tela %dx%d, cena %dx%d", name_of(quality.level), width(), height(), scene_width(), scene_height());
        if (now != state) state = now, puts(now);
        seen.end_of_frame();
    }
    RenderTarget* draw(Cmd* cmd, int f) override {
        view.look(f, camera, day, float(scene_width()), float(scene_height())), clock.begin(cmd, f);
        clock.measure(cmd, Shapes, [&] {
            transition(cmd, {{light, Read, Paint}, {depth, Read, Sink}});
            models.draw(cmd, f, camera, day, copies, light, depth), view.sky(cmd, f);
            unbind_targets(cmd), transition(cmd, {{light, Paint, Read}, {depth, Sink, Read}});
        });
        clock.measure(cmd, Final, [&] {
            transition(cmd, {{image, Read, Paint}}), bind_targets(cmd, {image}, LOAD_ACTION_DONTCARE), view.film(cmd, f);
            unbind_targets(cmd), transition(cmd, {{image, Paint, Read}});
        });
        clock.end(cmd);
        return image;
    }
    int check(const std::vector<std::string>& requests) override {
        for (int i = 0; i < 4; i++) render();
        return !requests.empty() && save_photo(requests[0]) ? 0 : 1;
    }

private:
    Models models;
    View view;
    GpuClock clock;
    Camera camera;
    Daylight day{.to_sun = {-.5f, -.7f, .8f}, .haze = {1.5f, 1.6f, 1.7f}};
    std::vector<Copy> copies;
    RenderTarget *light = nullptr, *depth = nullptr, *image = nullptr;
    std::string state;
    Seen seen;
    float elapsed = 0;
    int taken = 0, waiting = 0;
    bool ready = false;
};

int main(int argc, char** argv) {
    Options options;
    options.name = "atelie-levels", options.width = 640, options.height = 480;
    auto requests = read_options(argc, argv, options);
    static Levels levels;
    for (std::string& r : requests) r = std::filesystem::absolute(r).string();
    if (!requests.empty()) levels.folder = requests[0];
    return run(argc, argv, levels, options, requests);
}
