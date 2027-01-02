// SPDX-License-Identifier: MIT
// A base de um jogo 2D: imagens recortadas de uma folha, postas em camadas e vistas por uma câmera. Aqui só se fazem as contas: onde cada
// imagem cai na tela, em que ordem e em quantos desenhos; quem as leva para a placa é `SpriteRenderer`. Medidas em pontos da cena, com y
// para baixo. Guia em docs/imagens-2d.md.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "atelie/base.h"
#include "atelie/brush.h"

namespace atelie {
enum class Filter : uint8_t { Point, Linear };              // ponto: pixel art, cada ponto da imagem inteiro; linear: o resto, alisado
struct Sheet { int width = 0, height = 0; Filter filter = Filter::Point; };  // o que as contas precisam saber de uma imagem que está na placa

struct Region {                                            // um pedaço da folha, em pontos dela; vazio: a imagem inteira
    float x = 0, y = 0, w = 0, h = 0;
    bool operator==(const Region&) const = default;
};
// O pedaço de número `index` de uma folha em grade, contado da esquerda para a direita e de cima para baixo. É de onde saem os azulejos de um
// mapa e os quadros de uma animação. `margin`: a beira da folha; `gap`: o espaço entre dois vizinhos.
Region cell(int index, int columns, int w, int h, int margin = 0, int gap = 0);

struct Sprite {
    int image = 0;                                          // o número que `SpriteRenderer::add` devolveu
    int layer = 0;                                          // o número que `Sprites::add_layer` devolveu
    Region region;
    Vec2 at;                                                // onde fica o ponto de apoio, em pontos da cena
    Vec2 size;                                              // em pontos da cena; zero: o tamanho do pedaço
    Vec2 anchor{.5f, .5f};                                  // o ponto de apoio dentro da imagem: 0 0 é o canto de cima à esquerda, 1 1 o de baixo à direita
    float turn = 0;                                         // graus em volta do ponto de apoio; positivo gira de x para y
    Color color;                                            // multiplica a da imagem; o alfa a deixa transparente
    bool flip_x = false, flip_y = false;
    float order = 0;                                        // dentro da camada: o maior fica na frente
};

struct Layer {
    std::string name;
    int order = 0;                                          // a maior fica na frente; iguais, na ordem em que foram postas
    Vec2 parallax{1, 1};                                    // quanto da câmera ela acompanha: 1 é o mundo, 0.5 anda a metade, 0 fica presa na tela
    Vec2 offset;                                            // deslocamento próprio, em pontos da cena
    float opacity = 1;
    bool visible = true;
    bool from_map = false;                                  // criada por `show`, do mapa de azulejos, que acerta a ordem e a paralaxe dela a cada quadro
};

struct Camera2D {
    Vec2 at;                                                // o ponto da cena que fica no meio da tela
    float zoom = 1;                                         // quantos pontos da tela vale um ponto da cena
    float turn = 0;                                         // graus; positivo gira a câmera de x para y
    float points_per_metre = 100;                           // é o projeto que diz: a física e as peças 3D medem em metros
    bool snap = true;                                       // encaixa em ponto inteiro da tela quando `whole`; falso desliza, e pode borrar

    // Zoom inteiro e sem giro: é quando um ponto da imagem pode cair inteiro em pontos da tela, sem borrar nem tremer.
    bool whole() const;
    // De um ponto da cena, numa camada, para o ponto da tela, e de volta. `to_scene` serve para saber onde o mouse ou o dedo está.
    Vec2 to_screen(Vec2 point, const Layer&, int width, int height) const;
    Vec2 to_scene(Vec2 pixel, const Layer&, int width, int height) const;
    Vec2 points(Vec2 metres) const { return {metres.x * points_per_metre, metres.y * points_per_metre}; }
    Vec2 metres(Vec2 points) const { return {points.x / points_per_metre, points.y / points_per_metre}; }
    // O maior zoom inteiro em que `tall` pontos da cena ainda cabem na altura da tela; no mínimo um.
    static float fit(int screen_height, float tall);
};

// As imagens de um quadro. O jogo enche `list`, ou guarda e só muda o que mexeu, e chama `arrange` antes de desenhar.
class Sprites {
public:
    // O que a placa recebe de cada imagem: os quatro cantos já em pontos da tela, e de onde ler na folha.
    struct Quad { float corners[8]; float on_sheet[4]; float texel[2]; uint8_t color[4]; float spare; };
    struct Batch { int image; uint32_t first, count; };     // um desenho: imagens seguidas da mesma folha
    struct Count { size_t seen = 0, draws = 0; };

    Sprites();                                              // já com a camada 0, sem nome
    int add_layer(const Layer&);                            // devolve o número dela, para `Sprite::layer`
    int find_layer(const std::string& name) const;          // -1 se não há
    // Põe em `quads` o que aparece na tela, de trás para a frente, e em `batches` os desenhos. A ordem: a camada, `order` e a folha. Dentro
    // da mesma camada e do mesmo `order`, as imagens de uma folha vão juntas, na ordem de `list`: é o que deixa poucos desenhos.
    void arrange(const Camera2D&, const std::vector<Sheet>&, int width, int height);

    std::vector<Layer> layers;
    std::vector<Sprite> list;
    std::vector<Quad> quads;
    std::vector<Batch> batches;
    bool only_middle = false;                               // `show` não pôs o mapa até a beira da tela, para caber na memória; desligue ao limpar `list`
    Count count;                                            // do último `arrange`

private:
    struct Key { uint64_t order; uint32_t made; };
    std::vector<Key> keys;
    std::vector<Quad> made;
};
}  // namespace atelie
