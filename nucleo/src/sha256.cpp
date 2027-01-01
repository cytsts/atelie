// SPDX-License-Identifier: MIT
#include "atelie/sha256.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace atelie {
std::string sha256(const std::vector<uint8_t>& file) {
    static const auto K = [] {                              // as raízes cúbicas dos 64 primeiros primos, como a norma manda
        std::array<uint32_t, 64> k{};
        for (uint32_t n = 2, i = 0; i < 64; n++) {
            bool prime = true;
            for (uint32_t d = 2; d * d <= n; d++) prime &= n % d != 0;
            if (prime) { const long double r = std::cbrt((long double)n); k[i++] = uint32_t((r - std::floor(r)) * 4294967296.0L); }
        }
        return k;
    }();
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    const size_t whole = file.size() / 64 * 64;
    std::vector<uint8_t> tail(file.begin() + ptrdiff_t(whole), file.end());
    tail.push_back(0x80);
    while (tail.size() % 64 != 56) tail.push_back(0);
    for (int i = 7; i >= 0; i--) tail.push_back(uint8_t(uint64_t(file.size()) * 8 >> (i * 8)));
    const auto turn = [](uint32_t x, int n) { return x >> n | x << (32 - n); };
    const auto block = [&](const uint8_t* p) {
        uint32_t w[64], v[8];
        for (int i = 0; i < 16; i++) w[i] = uint32_t(p[i * 4]) << 24 | uint32_t(p[i * 4 + 1]) << 16 | uint32_t(p[i * 4 + 2]) << 8 | p[i * 4 + 3];
        for (int i = 16; i < 64; i++) w[i] = w[i - 16] + (turn(w[i - 15], 7) ^ turn(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (turn(w[i - 2], 17) ^ turn(w[i - 2], 19) ^ w[i - 2] >> 10);
        std::copy(h, h + 8, v);
        for (size_t i = 0; i < 64; i++) {
            const uint32_t a = v[7] + (turn(v[4], 6) ^ turn(v[4], 11) ^ turn(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
            const uint32_t b = (turn(v[0], 2) ^ turn(v[0], 13) ^ turn(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
            std::copy_backward(v, v + 7, v + 8);
            v[4] += a, v[0] = a + b;
        }
        for (int i = 0; i < 8; i++) h[i] += v[i];
    };
    for (size_t i = 0; i < whole; i += 64) block(&file[i]);
    for (size_t i = 0; i < tail.size(); i += 64) block(&tail[i]);
    std::string out;
    for (const uint32_t x : h) for (int i = 28; i >= 0; i -= 4) out += "0123456789abcdef"[x >> i & 15];
    return out;
}
}  // namespace atelie
