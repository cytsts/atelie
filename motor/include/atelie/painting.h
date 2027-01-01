// SPDX-License-Identifier: MIT
// Arquivos de pintura: .png, .psd, .kra e .ora viram pontos sem o programa que os gravou.
#pragma once
#include <string>

#include "atelie/image.h"

namespace atelie {

constexpr int painting_side = 16384;                        // o maior lado que se abre
constexpr size_t painting_points = size_t(1) << 26;         // e o maior número de pontos: 8192 × 8192, que em RGBA são 256 MB
constexpr size_t painting_bytes = size_t(256) << 20;        // o maior PNG, solto ou tirado de dentro de um .kra ou .ora
constexpr size_t painting_file = size_t(1) << 30;           // o maior arquivo que load_painting traz para a memória

// A imagem juntada, a que se vê com todas as camadas, em RGBA de 8 bits, de cima para baixo; as camadas não são lidas.
// O formato sai do conteúdo, e não do nome. Se não dá para ler, volta vazio e `why` diz o motivo.
// O .kra e o .ora são zip: daqui nada é gravado em disco, e só o `mergedimage.png` da raiz é aberto. O .psd é o de RGB com 8 bits por canal.
Pixels decode_painting(const uint8_t* file, size_t size, std::string& why);
Pixels load_painting(const std::string& path, std::string& why);
// O mesmo, e também o JPEG: toda imagem que um material pode usar. O JPEG cortado é recusado, em vez de vir com a parte de baixo cinza.
Pixels decode_picture(const uint8_t* file, size_t size, std::string& why);
Pixels load_picture(const std::string& path, std::string& why);

}  // namespace atelie
