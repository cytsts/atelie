// SPDX-License-Identifier: MIT
// Para os testes que precisam de um modelo: um .glb montado na hora, sem arquivo guardado nem programa de fora.
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "atelie/image.h"

// Um .glb montado aqui: os números vão para o pedaço binário, e o resto é o JSON escrito no teste.
struct Glb {
    std::string bytes, views, lists;
    int count = 0;
    template <class T> int put(const std::vector<T>& v, int kind, const char* shape, size_t each) {
        const std::string comma = count ? "," : "";
        views += comma + "{\"buffer\":0,\"byteOffset\":" + std::to_string(bytes.size()) + ",\"byteLength\":" + std::to_string(v.size() * sizeof(T)) + "}";
        if (shape) lists += (lists.empty() ? "" : ",") + ("{\"bufferView\":" + std::to_string(count)) + ",\"componentType\":" + std::to_string(kind) + ",\"type\":\"" + shape + "\",\"count\":" + std::to_string(v.size() / each) + "}";
        bytes.append(reinterpret_cast<const char*>(v.data()), v.size() * sizeof(T)), bytes.resize((bytes.size() + 3) / 4 * 4);
        return count++;
    }
    void save(const std::string& path, const std::string& rest) const {
        std::string json = "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":" + std::to_string(bytes.size()) + "}],\"bufferViews\":[" + views + "],\"accessors\":[" + lists + "]," + rest + "}", out;
        json.resize((json.size() + 3) / 4 * 4, ' ');
        const auto word = [&](size_t n) { const uint32_t w = uint32_t(n); out.append(reinterpret_cast<const char*>(&w), 4); };
        word(0x46546C67), word(2), word(28 + json.size() + bytes.size()), word(json.size()), word(0x4E4F534A), out += json, word(bytes.size()), word(0x004E4942), out += bytes;
        atelie::save_file(path, out.data(), out.size());
    }
};
inline const std::vector<float> Corners = {0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0};  // no glTF: um metro para o lado e um para cima, visto de frente
inline const std::vector<uint16_t> Two = {0, 1, 2, 0, 2, 3};

inline std::string base64(const std::vector<uint8_t>& v) {
    static const char* const abc = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (size_t i = 0; i < v.size(); i += 3) {
        const uint32_t n = uint32_t(v[i] << 16) | uint32_t(i + 1 < v.size() ? v[i + 1] << 8 : 0) | uint32_t(i + 2 < v.size() ? v[i + 2] : 0);
        for (int k = 0; k < 4; k++) out += k <= int(std::min<size_t>(v.size() - i, 3)) ? abc[n >> (18 - 6 * k) & 63] : '=';
    }
    return out;
}
