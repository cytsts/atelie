// SPDX-License-Identifier: MIT
// O boneco do exemplo de personagem por partes, todo feito por código: nada foi baixado. É um arquivo de pintura .ora como o que um artista
// gravaria no Krita, com as camadas na convenção `parte/opcao/direcao/quadro`: corpo, roupa, cabeça e cabelo, com duas ou três opções cada,
// quatro quadros de quem anda e três direções pintadas; a direita é a esquerda espelhada. Os testes estragam as camadas antes de empacotar.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

inline constexpr int DollSide = 32, DollFrames = 4;         // o lado de um quadro, em pontos, e quantos quadros cada direção tem

struct DollLayer {
    std::string name;                                       // com os grupos: "cabelo/curto/baixo/1"
    int x = 0, y = 0, w = 0, h = 0;                         // o pedaço da imagem que ela ocupa
    std::vector<uint8_t> rgba;
    bool visible = false;                                   // no arquivo, só aparece um personagem parado; o resto fica escondido, como quem pinta deixa
    int opacity = 255;                                      // de 0 a 255
    std::string blend = "svg:src-over";                     // a mistura normal, com o nome que o .ora lhe dá
};
std::vector<DollLayer> doll_layers();                       // da de baixo para a de cima
// O .ora: um zip sem compressão com a lista de camadas, um PNG por camada e a imagem juntada. Os mesmos dados dão os mesmos bytes.
std::vector<uint8_t> pack_ora(int width, int height, const std::vector<DollLayer>&);
// As duas receitas do exemplo, que tiram do mesmo arquivo dois personagens diferentes: 0 é a ruiva, 1 é o guarda.
inline constexpr const char* DollNames[2] = {"ruiva", "guarda"};
const char* doll_recipe(int which);
