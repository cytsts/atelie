// SPDX-License-Identifier: MIT
// Confere o começo de um Ogg Vorbis antes de ele chegar ao stb_vorbis, que acredita nos números do arquivo na hora de reservar memória, e tira as anotações.
#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace atelie {

enum class Ogg { Fits, Broken, Cut };                       // Cut: o cabeçalho não acaba nestes bytes
struct OggStart {
    Ogg said = Ogg::Broken;
    std::vector<uint8_t> head;                              // o que entregar no lugar do começo do arquivo: o mesmo cabeçalho, com as anotações vazias
    size_t rest = 0;                                        // de onde o arquivo segue igual
};
OggStart ogg_start(std::span<const uint8_t> bytes);         // os primeiros bytes do arquivo

}  // namespace atelie
