// SPDX-License-Identifier: MIT
// Comprime as texturas em blocos, para a placa de vídeo, com todos os tamanhos menores.
#pragma once
#include "atelie/image.h"

namespace atelie {

struct Packed { int width = 0, height = 0, mips = 0; std::vector<uint8_t> data; };
Packed pack_color(const Pixels& p);                         // BC7, sRGB: os tamanhos menores são a média da luz
Packed pack_channel(const Pixels& p, int channel);          // BC4: um canal só
Packed pack_plain(const Pixels& p);                         // RGBA como está, para imagem pequena com transparência
Packed pack_normals(const Pixels& p);                       // BC5: x e y da normal; os tamanhos menores são a média das direções

// O começo de um arquivo .img; os níveis de cada camada vêm depois, do maior para o menor. Quem grava e quem lê usam a mesma conta.
struct ImageHeader {
    uint32_t magic = 0x31474d49, format = 0, width = 0, height = 0, mips = 0, layers = 0, bytes = 0;  // magic é "IMG1"; format: 0 cor, 1 máscaras, 2 normal, 3 recorte
    size_t expected() const;                                // quantos bytes essas medidas pedem; zero se não fazem sentido
    bool fits(size_t after) const { return magic == 0x31474d49 && bytes && bytes == expected() && bytes <= after; }  // `after`: quantos bytes há depois do começo
};

}  // namespace atelie
