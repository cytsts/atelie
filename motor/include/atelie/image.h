// SPDX-License-Identifier: MIT
// PNG e JPEG na memória.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace atelie {

struct Pixels { int width = 0, height = 0, channels = 0; std::vector<uint8_t> data; };
std::vector<uint8_t> encode_png(const uint8_t* data, int width, int height, int channels);
std::vector<uint8_t> encode_jpeg(const uint8_t* data, int width, int height, int channels, int quality);
Pixels decode_image(const uint8_t* file, size_t size, int channels);  // vazio se não consegue ler
Pixels image_size(const uint8_t* file, size_t size);        // só a largura e a altura, sem abrir; zero se não consegue ler
bool save_file(const std::string& path, const void* data, size_t size);  // tudo ou nada: grava ao lado e troca o nome
std::vector<uint8_t> load_file(const std::string& path);    // vazio se não consegue ler

}  // namespace atelie
