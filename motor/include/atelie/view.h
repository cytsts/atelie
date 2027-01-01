// SPDX-License-Identifier: MIT
// O céu atrás dos modelos e o filme que leva a luz deles para a tela: o que todo programa repete em volta de `Models`. As sombras estão em
// `view/shaders/view.list`, que o programa junta às dele em `atelie_program`. Exemplos em `exemplos/modelos` e `tools/photo.cpp`.
#pragma once
#include "atelie/models.h"

namespace atelie {
class View {
public:
    void open(Renderer*), close();
    void add_shaders(), remove_shaders();
    // `light`: a tela onde os modelos são desenhados, com quatro amostras; `depth`: o formato do fundo dela; `ready`: o da tela pronta.
    void add_pipelines(RenderTarget* light, TinyImageFormat depth, TinyImageFormat ready), remove_pipelines();
    void look(int frame, const Camera&, const Daylight&, float width, float height);  // uma vez por quadro, antes dos dois; `front` com tamanho um
    void sky(Cmd*, int frame);                              // com as telas da luz presas, depois dos modelos: enche o que eles não cobriram
    void film(Cmd*, int frame);                             // com a tela pronta presa: a luz vira cor, em sRGB

    float exposure = .42f;                                  // quanto da luz chega ao filme

private:
    void cover(Cmd*, int frame, int which);
    Renderer* renderer = nullptr;
    Buffer* numbers[FramesInFlight] = {};
    Shader* shaders[2] = {};                                // o céu, e o filme
    Pipeline* pipelines[2] = {};
    DescriptorSet* descriptors = nullptr;
};
}  // namespace atelie
