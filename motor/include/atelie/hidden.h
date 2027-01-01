// SPDX-License-Identifier: MIT
// O que está tapado não precisa ser desenhado. Aqui está a conta, só com números: a caixa de cada peça, onde ela cai na tela e a pirâmide de
// fundos que diz se há algo na frente. A placa faz a mesma conta em `shaders/Hidden*.fsl`, e quem a usa é `models.h`. Guia em docs/tapado.md.
#pragma once
#include "atelie/mesh.h"

namespace atelie {
struct Box { Vec3 low, high; };                             // no espaço da peça, em metros
Box box_of(const std::vector<Point>&);                      // tudo zero se não há pontos

// De onde se olha: três eixos de tamanho um e em esquadro, e a abertura. `wide` e `tall` são a tangente de meia lente, na largura e na altura.
struct Sight { Vec3 eye, front{0, 1, 0}, right{1, 0, 0}, up{0, 0, 1}; float wide = 1, tall = 1, near = .05f; };
Sight sight(Vec3 eye, Vec3 front, float lens, float near, float width, float height);  // `lens` em graus, na largura

// O retângulo da tela que guarda a caixa inteira: de 0 a 1, a partir do canto de cima, à esquerda. `depth` é o fundo do ponto mais perto dela, como
// a placa o guarda: 1 encostado em quem olha, 0 no infinito. Sai com uma folga, para o arredondamento nunca esconder o que aparece.
struct Patch { float left = 0, top = 0, right = 1, bottom = 1, depth = 1; };
// Falso se a caixa encosta no plano de perto, ou passa dele: aí não há como julgar, e a peça é desenhada.
bool project(const Box&, const Affine&, const Sight&, Patch&);

// A pirâmide de fundos (Hi-Z). Cada ponto do nível 0 guarda o fundo mais distante de quatro pontos da tela, dois de cada lado, em todas as
// amostras; cada nível acima tem a metade, e guarda o mais distante de quatro do de baixo. Na beira ímpar, o que sobra vale sozinho.
struct Pyramid {
    int screen_width = 0, screen_height = 0;
    int width = 0, height = 0;                              // do nível 0: a metade da tela, para cima
    std::vector<std::vector<float>> levels;                 // vazios, se só as medidas interessam; o último tem um ponto só
    int wide(int level) const { return (width + (1 << level) - 1) >> level; }
    int tall(int level) const { return (height + (1 << level) - 1) >> level; }
    float at(int level, int x, int y) const { return levels[size_t(level)][size_t(y) * size_t(wide(level)) + size_t(x)]; }
};
Pyramid pyramid_for(int screen_width, int screen_height);   // as medidas e quantos níveis, ainda sem fundos
Pyramid build_pyramid(const float* depth, int width, int height, int samples = 1);  // `depth`: linha a linha, as amostras de cada ponto em seguida
// Os quatro pontos da pirâmide que guardam o retângulo inteiro: o nível é o primeiro em que ele não passa de dois pontos em cada lado.
struct Cover { int level, x0, y0, x1, y1; };
Cover cover(const Patch&, const Pyramid&);
bool covered(const Pyramid&, const Patch&);                 // verdade se tudo o que já foi desenhado ali está na frente da caixa inteira
}  // namespace atelie
