// SPDX-License-Identifier: MIT
// Desenha a cena 3D do editor na placa de vídeo, dentro de um retângulo da janela: as peças com a malha delas, as que não têm malha como caixas, e um
// chão quadriculado no passo da grade. Aqui só se mostra a lista de `targets_of`, seja a da cena que se monta, seja a da que se joga. Guia em docs/montar.md.
#pragma once
#include <map>

#include "atelie/live_images.h"
#include "atelie/shapes.h"
#include "atelie/models.h"

namespace atelie {
class SceneView {
public:
    void open(Renderer*, Queue*), close();
    void add_shaders(), remove_shaders();
    void add_targets(int width, int height), remove_targets();  // do tamanho da janela: a vista é um pedaço dela
    void add_pipelines(), remove_pipelines();

    // Fora do quadro: leva para a placa as malhas que ainda não estão lá, e o chão no passo da grade. `from` é de onde elas vêm: com outro, as de antes saem. E as imagens salvas desde o último quadro.
    void sync(const Shapes& from, const std::vector<Target>&, double step);
    void draw(Cmd*, int frame, const std::vector<Target>&, const Viewpoint&, Rect pixels);  // a cena, nas telas de luz; antes de prender a imagem pronta
    void show(Cmd*, int frame, Rect pixels);                // com a imagem pronta presa: põe a cena nesse pedaço dela
    Models models;
    LiveImages live;                                        // o que não deu para reler está em `live.broken`

private:
    const Shapes* synced = nullptr;
    std::map<const Mesh*, int> known;                       // a malha de cada arquivo, já na placa
    std::map<double, int> grounds;                          // um chão para cada passo de grade que já se viu
    int box = -1, mark = -1, ground = -1;
    std::vector<Copy> copies;
    Renderer* renderer = nullptr;
    RenderTarget *light = nullptr, *depth = nullptr;
    Buffer* numbers[FramesInFlight] = {};
    Shader* shaders[2] = {};
    Pipeline* pipelines[2] = {};
    DescriptorSet* descriptors = nullptr;
    int width = 1, height = 1;
};
}  // namespace atelie
