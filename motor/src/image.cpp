// SPDX-License-Identifier: MIT
#include "atelie/image.h"

#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>

// Toda memória que o stb_image pede passa por aqui, e o pedido maior que o teto é negado: ele trata como falta de memória e desiste do arquivo.
static thread_local size_t stb_ceiling = SIZE_MAX;
static void* stb_grab(void* old, size_t size) { return size > stb_ceiling ? nullptr : realloc(old, size); }
// E cada bloco do deflate também: um bloco sem byte nenhum cabe em 10 bits e custa montar as tabelas de novo.
static thread_local size_t stb_blocks = SIZE_MAX;
static bool stb_block() { return stb_blocks && stb_blocks--; }
#define STBI_ZLIB_BLOCK() stb_block()
#define STBI_MALLOC(size) stb_grab(nullptr, size)
#define STBI_REALLOC(old, size) stb_grab(old, size)
#define STBI_FREE(old) free(old)
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#include "stb_image_write.h"

namespace atelie {

static void put(void* to, void* data, int size) {
    auto& v = *static_cast<std::vector<uint8_t>*>(to);
    auto* p = static_cast<const uint8_t*>(data);
    v.insert(v.end(), p, p + size);
}

std::vector<uint8_t> encode_png(const uint8_t* d, int w, int h, int c) {
    stbi_write_png_compression_level = 6;
    std::vector<uint8_t> out;
    stbi_write_png_to_func(put, &out, w, h, c, d, w * c);
    return out;
}

std::vector<uint8_t> encode_jpeg(const uint8_t* d, int w, int h, int c, int q) {
    std::vector<uint8_t> out;
    stbi_write_jpg_to_func(put, &out, w, h, c, d, q);
    return out;
}

Pixels decode_image(const uint8_t* f, size_t n, int c, size_t ceiling, size_t* blocks) {
    Pixels p;
    int had = 0;
    if (n > INT_MAX) return {};                             // o stb_image conta em int
    stb_ceiling = ceiling ? std::max(ceiling, size_t(1) << 20) : SIZE_MAX;  // nunca abaixo de 1 MB: os pedidos pequenos e fixos, o stb_image não confere se vieram
    if (blocks) stb_blocks = *blocks;
    unsigned char* d = stbi_load_from_memory(f, int(n), &p.width, &p.height, &had, c);
    if (blocks) *blocks = stb_blocks;
    stb_ceiling = stb_blocks = SIZE_MAX;
    if (!d) return {};
    p.channels = c;
    p.data.assign(d, d + size_t(p.width) * size_t(p.height) * size_t(c));
    stbi_image_free(d);
    return p;
}

Pixels image_size(const uint8_t* f, size_t n) {
    Pixels p;
    if (n > INT_MAX || !stbi_info_from_memory(f, int(n), &p.width, &p.height, &p.channels)) return {};
    return p;
}

std::vector<uint8_t> inflate_raw(const uint8_t* d, size_t n, size_t expected, size_t* blocks) {
    std::vector<uint8_t> out;
    if (!expected || n > INT_MAX || expected > INT_MAX) return out;
    out.resize(expected);                                   // a saída é fixa: o que tentar passar dela para, e não cresce
    if (blocks) stb_blocks = *blocks;
    if (stbi_zlib_decode_noheader_buffer(reinterpret_cast<char*>(out.data()), int(expected), reinterpret_cast<const char*>(d), int(n)) != int(expected)) out.clear();
    if (blocks) *blocks = stb_blocks;
    stb_blocks = SIZE_MAX;
    return out;
}

bool save_file(const std::string& path, const void* data, size_t size) {
    const std::string part = path + ".parte";
    FILE* f = fopen(part.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(data, 1, size, f) == size;
    ok = fclose(f) == 0 && ok;
    if (ok && rename(part.c_str(), path.c_str()) == 0) return true;
    remove(part.c_str());
    return false;
}

std::vector<uint8_t> load_file(const std::string& path) {
    std::vector<uint8_t> v;
    std::error_code bad;
    if (std::filesystem::is_directory(path, bad)) return v;  // o Linux abre uma pasta como se fosse arquivo, e diz que ela não tem fim
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return v;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    v.resize(n > 0 ? size_t(n) : 0);
    if (fread(v.data(), 1, v.size(), f) != v.size()) v.clear();
    fclose(f);
    return v;
}

}  // namespace atelie
