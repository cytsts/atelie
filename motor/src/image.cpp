// SPDX-License-Identifier: MIT
#include "atelie/image.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#ifdef __ANDROID__
#include <android/asset_manager.h>
#endif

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

Pixels decode_image(const uint8_t* f, size_t n, int c) {
    Pixels p;
    int had = 0;
    unsigned char* d = stbi_load_from_memory(f, int(n), &p.width, &p.height, &had, c);
    if (!d) return {};
    p.channels = c;
    p.data.assign(d, d + size_t(p.width) * size_t(p.height) * size_t(c));
    stbi_image_free(d);
    return p;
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

#ifdef __ANDROID__
AAssetManager* package_files;                               // android.cpp diz qual é, antes de o jogo começar
static std::vector<uint8_t> load_packed(const std::string& path) {
    std::vector<uint8_t> v;
    AAsset* a = package_files && !path.starts_with('/') ? AAssetManager_open(package_files, path.c_str(), AASSET_MODE_STREAMING) : nullptr;
    if (!a) return v;
    v.resize(size_t(AAsset_getLength64(a)));
    size_t got = 0;
    for (int n; got < v.size() && (n = AAsset_read(a, v.data() + got, v.size() - got)) > 0;) got += size_t(n);
    AAsset_close(a);
    if (got != v.size()) v.clear();
    return v;
}
#endif

std::vector<uint8_t> load_file(const std::string& path) {
    std::vector<uint8_t> v;
#ifdef __ANDROID__
    if (v = load_packed(path); !v.empty()) return v;        // o que veio dentro do aplicativo; o que o jogo gravou é arquivo comum
#endif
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
