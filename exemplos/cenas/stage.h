// SPDX-License-Identifier: MIT
// Leva um `World` para a placa de vídeo e o desenha: sombras do sol em quatro faixas, reflexo na água, cantos escuros, céu e brilho.
// É o bastante para as cenas de prova; o desenho de verdade do Ateliê é do marco 0.3.
#pragma once
#include <functional>

#include "atelie/gpu.h"
#include "sky.h"
#include "world.h"

struct Frame;
namespace scenes {
// O que se mexe no painel de ajustes. Nos valores de partida, a imagem é a das fotos de prova.
struct Tuning { float exposure = 1, sun = 1, sky = 1, lamps = 1, fog = 1, clouds = .575f, wind = 1; };

class Stage {
public:
    void open(Renderer*, Queue*, const World&), close();
    void add_shaders(), remove_shaders();
    void add_targets(int width, int height), remove_targets();
    void add_pipelines(), remove_pipelines();
    RenderTarget* draw(Cmd*, int frame, const View&, const std::function<void()>& on_top);  // `on_top` desenha por cima da imagem pronta
    Tuning tuning;
    GpuClock clock;
    size_t triangles = 0;                                   // do último quadro, com as sombras e o reflexo

private:
    struct Eye { Vec3 p, front, right, up; float tall, wide; };
    struct Band { Vec3 middle; float half; };
    struct Batch { uint32_t view, first_index, indices, first, count; };
    enum Recipe { Shadow, Depth, Mesh, MirrorMesh, Sky_, MirrorSky, Water, Corners, Glow, Final, Recipes };

    void aim(const View&, Frame&);
    void choose(int frame);
    void draw_batches(Cmd*, int frame, uint32_t view);
    void draw_meadows(Cmd*);
    void screen_pass(Cmd*, int frame, Recipe, uint32_t mode, RenderTarget* to);

    Renderer* renderer = nullptr;
    const World* world = nullptr;
    Sky sky;
    float sky_hour = -1;
    bool indoors = false;                                   // quem olha está na sala
    Eye eye;
    Band bands[4];
    std::vector<Batch> batches;

    Buffer *vertices = nullptr, *indices = nullptr, *sown = nullptr, *passes[6] = {}, *frames[FramesInFlight] = {}, *skies[FramesInFlight] = {}, *chosen[FramesInFlight] = {};
    Texture* noise = nullptr;
    RenderTarget *shadow = nullptr, *depth = nullptr, *corners[2] = {}, *mirror = nullptr, *mirror_depth = nullptr, *color = nullptr, *color_depth = nullptr, *glow[2] = {}, *image = nullptr;
    Shader* shaders[Recipes] = {};
    Pipeline* pipelines[Recipes] = {};
    DescriptorSet *per_frame = nullptr, *per_pass = nullptr;
};
}  // namespace scenes
