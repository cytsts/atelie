// SPDX-License-Identifier: MIT
// Leva o `Brush` para a placa de vídeo. As cores dele já estão em sRGB: desenhe numa tela R8G8B8A8_UNORM que guarde a imagem
// pronta, depois do ajuste de luz e antes de ela ir para a janela.
#pragma once
#include "atelie/brush.h"
#include "atelie/gpu.h"

namespace atelie {
class BrushRenderer {
public:
    void open(Renderer*, const Brush&), close();
    void add_shaders(), remove_shaders();
    void add_pipelines(TinyImageFormat target_format = TinyImageFormat_R8G8B8A8_UNORM), remove_pipelines();
    void draw(Cmd*, int frame, Brush&, int width, int height);  // com a tela já presa; uma vez por quadro

private:
    Renderer* renderer = nullptr;
    Buffer *sheet = nullptr, *quads[FramesInFlight] = {}, *sizes[FramesInFlight] = {};
    Shader* shader = nullptr;
    DescriptorSet* descriptors = nullptr;
    Pipeline* pipeline = nullptr;
};
}  // namespace atelie
