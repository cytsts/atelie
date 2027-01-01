// SPDX-License-Identifier: MIT
// Confere o começo de um Ogg Vorbis antes de ele chegar ao stb_vorbis, que acredita nos números do arquivo na hora de reservar memória.
#pragma once
#include <cstddef>
#include <cstdint>
#include <span>

namespace atelie {

constexpr size_t OggMost = size_t(1) << 20;                 // até onde o cabeçalho tem de acabar. Um de verdade tem uns 5 mil bytes

enum class Ogg { Fits, Broken, Long };
Ogg ogg_start(std::span<const uint8_t> bytes);              // os primeiros OggMost bytes, ou o arquivo inteiro, se for menor

}  // namespace atelie
