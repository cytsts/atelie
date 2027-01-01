// SPDX-License-Identifier: MIT
// Desenha malhas com os seus materiais, muitas cópias de cada vez. Cada cópia usa a versão mais leve que não se nota de onde se olha, e a
// que fica fora da vista, ou tapada por outra, não é desenhada. A malha com ossos é dobrada na placa, cada cópia na sua pose. Exemplo em
// `exemplos/modelos`; o que está tapado, em docs/tapado.md.
#pragma once
#include <map>
#include <utility>

#include "atelie/compress.h"
#include "atelie/gpu.h"
#include "atelie/hidden.h"
#include "atelie/mesh.h"

namespace atelie {
struct Camera { Vec3 eye, front{0, 1, 0}; float lens = 60, near = .05f; };  // lens: graus, na largura; near: o mais perto que aparece, em metros
struct Daylight { Vec3 to_sun{.4f, -.6f, .7f}, sun{9, 8.4f, 7.4f}, sky{1.1f, 1.5f, 2.2f}, ground{.5f, .45f, .38f}, haze{1.6f, 1.8f, 2}; float haze_per_metre = 0; };
// bones: a pose da cópia, na malha com ossos. É o que `skin`, de `animation.h`, devolve: um por osso que puxa a pele. Tem de durar até `draw` voltar; nulo: parada.
struct Copy { int model = 0; Affine at; const Affine* bones = nullptr; };

// Para que um material usa uma imagem. A mesma pode servir a mais de um: a da cor também diz onde recorta, e a da superfície traz a aspereza e o metal.
enum ImageUse { ColorImage, CutImage, RoughImage, MetalImage, NormalImage, GlowImage, ImageUses };
Packed pack_image(const Pixels&, ImageUse);                 // como ela vai para a placa; não precisa dela, e serve em qualquer thread

class Models {
public:
    void open(Renderer*, Queue*), close();
    void add_shaders(), remove_shaders();
    void add_pipelines(TinyImageFormat color, TinyImageFormat depth, SampleCount = SAMPLE_COUNT_1), remove_pipelines();
    int add(const Mesh&);                                   // leva para a placa, e devolve o número dela para `Copy::model`; fica até `close`. Fora do quadro
    // Troca a imagem de arquivo `file` (um de `files`) em todos os materiais que a usam, todos no mesmo quadro. Um quadro que a placa ainda faz
    // continua com a antiga, que só é solta quando nenhum a usa. Falso se ninguém usa. Fora do quadro.
    bool repaint(const std::string& file, const std::vector<std::pair<ImageUse, Packed>>&);
    std::map<std::string, uint32_t> files;                  // os arquivos de `Mesh::image_files` que estão na placa, com um bit ligado para cada `ImageUse`
    void draw(Cmd*, int frame, const Camera&, const Daylight&, const std::vector<Copy>&, float width, float height);  // com as telas já presas; uma vez por quadro
    // O mesmo desenho, com a placa escolhendo as cópias e deixando de fora as que estão tapadas. As telas chegam soltas, prontas para o desenho, e
    // saem presas; `start` diz se elas são limpas antes. O que já estiver nelas também tapa. Sem `hide_covered`, sem `skip_unseen` ou com
    // `cannot_hide`, quem escolhe é o processador, como no desenho de cima, e a foto é a mesma.
    void draw(Cmd*, int frame, const Camera&, const Daylight&, const std::vector<Copy>&, RenderTarget* color, RenderTarget* depth, LoadActionType start = LOAD_ACTION_CLEAR);
    void recount();                                         // espera a placa e põe em `count` o quadro que ela acabou de desenhar

    float slack = 1;                                        // quantos pontos da tela a forma pode se afastar da original; zero: sempre a inteira
    float smallest = 1;                                     // menor que isto na tela, em pontos, a cópia não é desenhada
    bool show_levels = false;                               // cada versão de uma cor
    bool skip_unseen = true;                                // falso desenha até as cópias fora da tela, para conferir que nenhuma faz falta
    bool hide_covered = true;                               // falso: o processador escolhe, e o que está tapado também é desenhado
    std::string cannot_hide;                                // o que falta à placa para ela escolher; vazio se ela pode
    // Do último quadro; `whole`: quantos triângulos seriam sem as versões de longe; `late`: das cópias, as que estavam tapadas no quadro anterior.
    // Quando a placa escolhe, a conta chega dois quadros depois: `recount` traz a do último.
    struct Count { size_t copies = 0, triangles = 0, whole = 0, draws = 0, late = 0; } count;
    struct Weight { size_t points = 0, faces = 0, images = 0, copies = 0; size_t all() const { return points + faces + images + copies; } } weight;  // bytes na placa; images: também as trocadas que ainda não se soltaram

private:
    struct Look { Buffer* numbers; Texture* images[ImageUses]; bool cut, two_sided; };  // um material na placa
    struct Model { Buffer *points, *indices, *pulls; bool small; std::vector<Mesh::Level> levels; int first_look; Vec3 middle; float radius; Box box; uint32_t joints; };  // small: índices de 16 bits; joints: quantos ossos a pose precisa trazer
    struct Instance;
    struct Hiding;
    struct Image { Texture* texture; std::string file; ImageUse use; size_t bytes; };  // file: vazio se não veio de um
    struct Retired { Texture* texture; uint32_t waits; size_t bytes; };   // waits: os quadros, um bit cada, que ainda a podem ter na lista
    Texture* upload(const Packed&, ImageUse);
    void add_look(const Mesh&, const Material&, std::map<std::pair<int, int>, Texture*>& ready);
    void describe(), describe(int frame), refresh(int frame), drop_retired();
    void grow_bones(int frame, size_t joints);
    void light(int frame, const Sight&, const Camera&, const Daylight&);
    Count pick(Cmd*, int frame, const Sight&, const Camera&, const std::vector<Copy>&, bool only_boned, float width);
    void arrange(size_t copies, RenderTarget* depth);
    void paint(Cmd*, int frame, uint32_t pass);
    void tell(int frame);

    Renderer* renderer = nullptr;
    Queue* queue = nullptr;
    std::vector<Model> models;
    std::vector<Look> looks;
    std::vector<Image> images;
    std::vector<Retired> retired;
    uint32_t stale = 0;                                     // os quadros, um bit cada, cuja lista de imagens ficou velha
    Texture *white = nullptr, *flat = nullptr;
    Buffer *frames[FramesInFlight] = {}, *chosen[FramesInFlight] = {}, *bones[FramesInFlight] = {};
    size_t room[FramesInFlight] = {}, bone_room[FramesInFlight] = {};  // quantas cópias e quantos ossos cabem
    std::vector<int> keys;
    Shader* shaders[2][2] = {};                             // [com ossos][recorta]
    Pipeline* pipelines[2][2][3] = {};                      // [com ossos][recorta][de um lado, espelhada, dos dois lados]
    DescriptorSet *per_frame = nullptr, *per_look = nullptr;
    Hiding* hiding = nullptr;                               // o que a placa usa para escolher
};
}  // namespace atelie
