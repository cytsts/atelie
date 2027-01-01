// SPDX-License-Identifier: MIT
// Desenha malhas com os seus materiais, muitas cópias de cada vez. Cada cópia usa a versão mais leve que não se nota de onde se olha, e a
// que fica fora da vista não vai para a placa. A malha com ossos é dobrada na placa, cada cópia na sua pose. Exemplo em `exemplos/modelos`.
#pragma once
#include <map>

#include "atelie/gpu.h"
#include "atelie/mesh.h"

namespace atelie {
struct Camera { Vec3 eye, front{0, 1, 0}; float lens = 60, near = .05f; };  // lens: graus, na largura; near: o mais perto que aparece, em metros
struct Daylight { Vec3 to_sun{.4f, -.6f, .7f}, sun{9, 8.4f, 7.4f}, sky{1.1f, 1.5f, 2.2f}, ground{.5f, .45f, .38f}, haze{1.6f, 1.8f, 2}; float haze_per_metre = 0; };
// bones: a pose da cópia, na malha com ossos. É o que `skin`, de `animation.h`, devolve: um por osso que puxa a pele. Tem de durar até `draw` voltar; nulo: parada.
struct Copy { int model = 0; Affine at; const Affine* bones = nullptr; };

class Models {
public:
    void open(Renderer*, Queue*), close();
    void add_shaders(), remove_shaders();
    void add_pipelines(TinyImageFormat color, TinyImageFormat depth, SampleCount = SAMPLE_COUNT_1), remove_pipelines();
    int add(const Mesh&);                                   // leva para a placa, e devolve o número dela para `Copy::model`; fica até `close`. Fora do quadro
    void draw(Cmd*, int frame, const Camera&, const Daylight&, const std::vector<Copy>&, float width, float height);  // com as telas já presas; uma vez por quadro

    float slack = 1;                                        // quantos pontos da tela a forma pode se afastar da original; zero: sempre a inteira
    float smallest = 1;                                     // menor que isto na tela, em pontos, a cópia não é desenhada
    bool show_levels = false;                               // cada versão de uma cor
    bool skip_unseen = true;                                // falso desenha até as cópias fora da tela, para conferir que nenhuma faz falta
    struct Count { size_t copies = 0, triangles = 0, whole = 0, draws = 0; } count;  // do último quadro; `whole`: quantos triângulos seriam sem as versões de longe
    struct Weight { size_t points = 0, faces = 0, images = 0, copies = 0; size_t all() const { return points + faces + images + copies; } } weight;  // bytes na placa

private:
    struct Look { Buffer* numbers; Texture* images[6]; bool cut, two_sided; };  // um material na placa
    struct Model { Buffer *points, *indices, *pulls; bool small; std::vector<Mesh::Level> levels; int first_look; Vec3 middle; float radius; uint32_t joints; };  // small: índices de 16 bits; joints: quantos ossos a pose precisa trazer
    struct Instance;
    Texture* image(const Pixels&, int which);
    void add_look(const Mesh&, const Material&, std::map<std::pair<int, int>, Texture*>& ready);
    void describe();
    void grow_bones(int frame, size_t joints);

    Renderer* renderer = nullptr;
    Queue* queue = nullptr;
    std::vector<Model> models;
    std::vector<Look> looks;
    std::vector<Texture*> images;
    Texture *white = nullptr, *flat = nullptr;
    Buffer *frames[FramesInFlight] = {}, *chosen[FramesInFlight] = {}, *bones[FramesInFlight] = {};
    size_t room[FramesInFlight] = {}, bone_room[FramesInFlight] = {};  // quantas cópias e quantos ossos cabem
    std::vector<int> keys;
    Shader* shaders[2][2] = {};                             // [com ossos][recorta]
    Pipeline* pipelines[2][2][3] = {};                      // [com ossos][recorta][de um lado, espelhada, dos dois lados]
    DescriptorSet *per_frame = nullptr, *per_look = nullptr;
};
}  // namespace atelie
