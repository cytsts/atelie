// SPDX-License-Identifier: MIT
// Leva as imagens 2D de `Sprites` para a placa de vídeo: guarda as folhas e desenha cada lote de uma vez. As cores ficam como estão no
// arquivo, em sRGB: desenhe numa tela R8G8B8A8_UNORM que guarde a imagem pronta, como a do `BrushRenderer`. Exemplo em `exemplos/imagens`.
#pragma once
#include <string>
#include <vector>

#include "atelie/gpu.h"
#include "atelie/image.h"
#include "atelie/sprites.h"

namespace atelie {
class SpriteRenderer {
public:
    void open(Renderer*, Queue*), close();
    void add_shaders(), remove_shaders();
    void add_pipelines(TinyImageFormat target_format = TinyImageFormat_R8G8B8A8_UNORM), remove_pipelines();
    // Sobem uma folha e devolvem o número dela, para `Sprite::image`; -1 se não deu. Fora do quadro; fica até `close`. Com 3 ou 4 canais.
    int add(const Pixels&, Filter);
    int add_file(const std::string& png_or_jpeg, Filter);
    bool change(int at, const std::string& png_or_jpeg);    // põe a de agora no lugar de uma que já subiu; falso se ela não abre, e fica a de antes
    void draw(Cmd*, int frame, const Sprites&, int width, int height);  // depois de `Sprites::arrange`, com a tela já presa; uma vez por quadro

    std::vector<Sheet> sheets;                              // uma por folha, para `Sprites::arrange`
    size_t bytes = 0;                                       // quanto as folhas ocupam na placa

private:
    void describe();
    Renderer* renderer = nullptr;
    Queue* queue = nullptr;
    std::vector<Texture*> images;
    Buffer *sizes[FramesInFlight] = {}, *quads[FramesInFlight] = {};
    size_t room[FramesInFlight] = {};
    Shader* shaders[2] = {};
    Pipeline* pipelines[2] = {};
    DescriptorSet *per_frame = nullptr, *per_image = nullptr;
};
}  // namespace atelie
