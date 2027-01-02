// SPDX-License-Identifier: MIT
// PNG e JPEG na memória. Arquivo de pintura (.kra, .ora, .psd) é em painting.h.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace atelie {

struct Pixels { int width = 0, height = 0, channels = 0; std::vector<uint8_t> data; };
std::vector<uint8_t> encode_png(const uint8_t* data, int width, int height, int channels);
std::vector<uint8_t> encode_jpeg(const uint8_t* data, int width, int height, int channels, int quality);
// Em `blocks`, quantos blocos do deflate ainda se pode abrir: sai com o que sobrou, e quem passa é recusado. Um bloco sem byte nenhum cabe em 10 bits e
// custa mais de um microssegundo: sem esse teto, um arquivo pequeno prende o programa.
// Vazio se não consegue ler. Com teto, de 1 MB para cima, a leitura que pedir um bloco de memória maior que ele também volta vazia: é o que segura o arquivo que mente o tamanho.
Pixels decode_image(const uint8_t* file, size_t size, int channels, size_t ceiling = 0, size_t* blocks = nullptr);
Pixels image_size(const uint8_t* file, size_t size);        // só a largura e a altura, sem abrir; zero se não consegue ler
std::vector<uint8_t> inflate_raw(const uint8_t* data, size_t size, size_t expected, size_t* blocks = nullptr);  // desfaz o deflate, como o de um zip; vazio se não sai exatamente o tamanho esperado
bool save_file(const std::string& path, const void* data, size_t size);  // tudo ou nada: grava ao lado e troca o nome
std::vector<uint8_t> load_file(const std::string& path);    // vazio se não consegue ler

}  // namespace atelie
