// SPDX-License-Identifier: MIT
// Arquivos de pintura: .png, .psd, .kra e .ora viram pontos sem o programa que os gravou, e o .ora também camada por camada.
#pragma once
#include <string>
#include <vector>

#include "atelie/image.h"

namespace atelie {

constexpr int painting_side = 16384;                        // o maior lado que se abre
constexpr size_t painting_points = size_t(1) << 26;         // e o maior número de pontos: 8192 × 8192, que em RGBA são 256 MB
constexpr size_t painting_bytes = size_t(256) << 20;        // o maior PNG ou JPEG, solto ou tirado de um .kra ou .ora; e o máximo de todas as camadas, somadas
constexpr size_t painting_file = size_t(1) << 30;           // o maior arquivo que load_painting traz para a memória
constexpr size_t painting_blocks = size_t(1) << 20;         // quantos blocos do deflate um arquivo abre ao todo, no zip e nos PNG; a zlib fecha um a cada 16 mil letras
constexpr size_t painting_layers = 4096;                    // quantas camadas decode_layers aceita; os pontos de todas somam no máximo `painting_points`
constexpr size_t painting_stack = size_t(4) << 20;          // a maior lista de camadas de um .ora, o stack.xml

// A imagem juntada, a que se vê com todas as camadas, em RGBA de 8 bits, de cima para baixo; as camadas são de `decode_layers`.
// O formato sai do conteúdo, e não do nome. Se não dá para ler, volta vazio e `why` diz o motivo.
// O .kra e o .ora são zip: daqui nada é gravado em disco, e só o `mergedimage.png` da raiz é aberto. O .psd é o de RGB com 8 bits por canal.
Pixels decode_painting(const uint8_t* file, size_t size, std::string& why);
Pixels load_painting(const std::string& path, std::string& why);
// O mesmo, e também o JPEG: toda imagem que um material pode usar. O JPEG cortado é recusado, em vez de vir com a parte de baixo cinza.
// Valem os mesmos tetos: de lado, de pontos, de bytes e de blocos do deflate.
Pixels decode_picture(const uint8_t* file, size_t size, std::string& why);
Pixels load_picture(const std::string& path, std::string& why);

// Uma camada, com os pontos só do pedaço que ela ocupa.
struct PaintLayer {
    std::string name;                                       // os nomes dos grupos, de fora para dentro, e o dela, juntados por "/": "cabelo/curto/baixo/1"
    int x = 0, y = 0;                                       // onde o canto dela fica na imagem; a camada pode sair da imagem
    int opacity = 255;                                      // de 0 a 255, já com a dos grupos em que ela está
    bool visible = true;                                    // falso se ela, ou um grupo em que ela está, está escondida
    std::string blend;                                      // vazio: a mistura normal; senão, o nome que o arquivo dá a ela, ou à do grupo em que está, como "svg:multiply"
    Pixels image;                                           // RGBA de 8 bits, com a transparência solta das cores
};
struct Layered { int width = 0, height = 0; std::vector<PaintLayer> layers; };  // a imagem e as camadas dela, da de baixo para a de cima

// As camadas de um .ora (OpenRaster), que o Krita e o GIMP gravam: os pontos de cada uma, sem juntar. O nome do grupo de fora não entra no
// caminho, e o lugar de um grupo não conta: quem diz onde fica é cada camada. Dos outros formatos as camadas não são lidas, e `why` diz isso.
// Nem os textos das camadas nem `why` trazem letra de controle: podem ir para o terminal.
// Sem largura se não dá para ler. Nada é gravado em disco, e só se abre o que o stack.xml cita, pelo nome exato.
Layered decode_layers(const uint8_t* file, size_t size, std::string& why);
Layered load_layers(const std::string& path, std::string& why);

}  // namespace atelie
