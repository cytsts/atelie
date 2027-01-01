// SPDX-License-Identifier: MIT
// Desenha a cena 3D do editor na placa de vídeo, dentro de um retângulo da janela: as peças com a malha delas, as que não têm malha como caixas, e um
// chão quadriculado no passo da grade. As contas de escolher e mover estão em `arrange.h`; aqui só se mostra o que ela diz. Guia em docs/montar.md.
#pragma once
#include <map>

#include "atelie/arrange.h"
#include "atelie/live_images.h"
#include "atelie/models.h"

namespace atelie {
class SceneView {
public:
    void open(Renderer*, Queue*), close();
    void add_shaders(), remove_shaders();
    void add_targets(int width, int height), remove_targets();  // do tamanho da janela: a vista é um pedaço dela
    void add_pipelines(), remove_pipelines();

    void sync(const Arrange&);                              // fora do quadro: leva para a placa as malhas que ainda não estão lá, e o chão no passo da cena; e as imagens salvas desde o último quadro
    void draw(Cmd*, int frame, const Arrange&, Rect pixels);  // a cena, nas telas de luz; antes de prender a imagem pronta
    void show(Cmd*, int frame, Rect pixels);                // com a imagem pronta presa: põe a cena nesse pedaço dela
    Models models;
    LiveImages live;                                        // o que não deu para reler está em `live.broken`

private:
    const Arrange* synced = nullptr;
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
