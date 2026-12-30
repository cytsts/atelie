// SPDX-License-Identifier: MIT
#include "atelie/compress.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "atelie/base.h"

namespace atelie {

// Um canal de um bloco de 4 × 4: duas pontas e oito passos entre elas.
static void block4(const uint8_t* v, uint8_t* out) {
    auto [lo, hi] = std::minmax_element(v, v + 16);
    const int a = *hi, b = *lo;
    out[0] = uint8_t(a), out[1] = uint8_t(b);
    uint64_t bits = 0;
    if (a > b) for (int i = 0; i < 16; i++) {
        const int step = ((v[i] - b) * 14 + (a - b)) / (2 * (a - b));  // 0 em b, 7 em a
        bits |= uint64_t(step == 7 ? 0 : step == 0 ? 1 : 8 - step) << (3 * i);
    }
    for (int k = 0; k < 6; k++) out[2 + k] = uint8_t(bits >> (8 * k));
}

// Bloco de cor, BC7 modo 6: duas pontas de 7 bits, mais um repartido, e dezesseis passos na linha entre elas.
static void block7(const Vec3* c, uint8_t* out) {
    static const int step[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};
    Vec3 mean{}, axis{1, 1, 1};
    for (int i = 0; i < 16; i++) mean += c[i] * (1 / 16.f);
    float xx = 0, xy = 0, xz = 0, yy = 0, yz = 0, zz = 0;
    for (int i = 0; i < 16; i++) { const Vec3 d = c[i] - mean; xx += d.x * d.x, xy += d.x * d.y, xz += d.x * d.z, yy += d.y * d.y, yz += d.y * d.z, zz += d.z * d.z; }
    for (int k = 0; k < 4; k++) {
        const Vec3 a{xx * axis.x + xy * axis.y + xz * axis.z, xy * axis.x + yy * axis.y + yz * axis.z, xz * axis.x + yz * axis.y + zz * axis.z};
        const float l = std::sqrt(dot(a, a));
        if (l < 1e-6f) break;
        axis = a * (1 / l);
    }
    axis = normalize(axis);
    float lo = 1e9f, hi = -1e9f;
    for (int i = 0; i < 16; i++) { const float t = dot(c[i] - mean, axis); lo = std::min(lo, t), hi = std::max(hi, t); }
    Vec3 e0 = mean + axis * lo, e1 = mean + axis * hi;
    int q0[3], q1[3], at[16];
    for (int pass = 0; pass < 2; pass++) {
        auto end = [](float v) { return std::clamp(int(std::lround((v - 1) / 2)), 0, 127); };
        q0[0] = end(e0.x), q0[1] = end(e0.y), q0[2] = end(e0.z), q1[0] = end(e1.x), q1[1] = end(e1.y), q1[2] = end(e1.z);
        const Vec3 a{float(2 * q0[0] + 1), float(2 * q0[1] + 1), float(2 * q0[2] + 1)}, b{float(2 * q1[0] + 1), float(2 * q1[1] + 1), float(2 * q1[2] + 1)}, d = b - a;
        const float l = dot(d, d);
        for (int i = 0; i < 16; i++) at[i] = l > 0 ? std::clamp(int(std::lround(dot(c[i] - a, d) / l * 15)), 0, 15) : 0;
        if (pass) break;
        float aa = 0, ab = 0, bb = 0;                       // as melhores pontas para estes passos
        Vec3 p{}, q{};
        for (int i = 0; i < 16; i++) { const float t = float(step[at[i]]) / 64, s = 1 - t; aa += s * s, ab += s * t, bb += t * t, p += c[i] * s, q += c[i] * t; }
        const float det = aa * bb - ab * ab;
        if (det < 1e-4f) break;
        e0 = (p * bb - q * ab) * (1 / det), e1 = (q * aa - p * ab) * (1 / det);
    }
    if (at[0] > 7) { for (int k = 0; k < 3; k++) std::swap(q0[k], q1[k]); for (int& i : at) i = 15 - i; }
    uint64_t w[2] = {};
    int bit = 0;
    auto put = [&](uint64_t v, int n) { for (int k = 0; k < n; k++, bit++) w[bit / 64] |= (v >> k & 1) << (bit % 64); };
    put(64, 7);
    for (int k = 0; k < 3; k++) put(uint64_t(q0[k]), 7), put(uint64_t(q1[k]), 7);
    put(127, 7), put(127, 7), put(1, 1), put(1, 1);
    for (int i = 0; i < 16; i++) put(uint64_t(at[i]), i ? 4 : 3);
    memcpy(out, w, 16);
}

static float to_light(float c) { return c <= .04045f ? c / 12.92f : std::pow((c + .055f) / 1.055f, 2.4f); }
static float to_screen(float c) { return c <= .0031308f ? c * 12.92f : 1.055f * std::pow(c, 1 / 2.4f) - .055f; }

// Todos os tamanhos de uma imagem, pela metade até caber num bloco: each(largura, altura, pontos)
template <class T, class F> static void sizes(std::vector<T> now, int w, int h, F&& each) {
    for (;; w /= 2, h /= 2) {
        each(w, h, now);
        if (w < 8 || h < 8) return;
        std::vector<T> half(size_t(w / 2) * size_t(h / 2));
        parallel(size_t(h / 2), [&](size_t y0, size_t y1) {
            for (size_t y = y0; y < y1; y++) for (size_t x = 0; x < size_t(w / 2); x++) {
                const T* r = &now[2 * y * size_t(w) + 2 * x];
                half[y * size_t(w / 2) + x] = (r[0] + r[1] + r[w] + r[w + 1]) * .25f;
            }
        }, 8);
        now = std::move(half);
    }
}

Packed pack_color(const Pixels& p) {
    Packed o{p.width, p.height, 0, {}};
    float light[256];
    std::vector<float> screen(4097);
    for (int i = 0; i < 256; i++) light[i] = to_light(float(i) / 255);
    for (int i = 0; i <= 4096; i++) screen[size_t(i)] = 255 * to_screen(float(i) / 4096 * float(i) / 4096);  // procurado pela raiz: passos iguais para as cores escuras
    std::vector<Vec3> now(size_t(p.width) * size_t(p.height));
    parallel(now.size(), [&](size_t a, size_t b) { for (size_t i = a; i < b; i++) { auto* q = &p.data[i * size_t(p.channels)]; now[i] = {light[q[0]], light[q[1]], light[q[2]]}; } });
    sizes(std::move(now), p.width, p.height, [&](int w, int h, const std::vector<Vec3>& v) {
        const int bw = (w + 3) / 4, bh = (h + 3) / 4;
        const size_t at = o.data.size();
        o.data.resize(at + size_t(bw) * size_t(bh) * 16), o.mips++;
        auto s = [&](float c) { const float r = std::sqrt(std::clamp(c, 0.f, 1.f)) * 4096; const size_t i = std::min(size_t(r), size_t(4095)); return screen[i] + (screen[i + 1] - screen[i]) * (r - float(i)); };
        parallel(size_t(bh), [&](size_t y0, size_t y1) {
            for (size_t y = y0; y < y1; y++) for (int x = 0; x < bw; x++) {
                Vec3 c[16];
                for (int k = 0; k < 16; k++) { const Vec3& n = v[size_t(std::min(int(y) * 4 + k / 4, h - 1)) * size_t(w) + size_t(std::min(x * 4 + k % 4, w - 1))]; c[k] = {s(n.x), s(n.y), s(n.z)}; }
                block7(c, &o.data[at + (y * size_t(bw) + size_t(x)) * 16]);
            }
        }, 8);
    });
    return o;
}

Packed pack_channel(const Pixels& p, int channel) {
    Packed o{p.width, p.height, 0, {}};
    std::vector<float> now(size_t(p.width) * size_t(p.height));
    parallel(now.size(), [&](size_t a, size_t b) { for (size_t i = a; i < b; i++) now[i] = p.data[i * size_t(p.channels) + size_t(channel)]; });
    sizes(std::move(now), p.width, p.height, [&](int w, int h, const std::vector<float>& v) {
        const int bw = (w + 3) / 4, bh = (h + 3) / 4;
        const size_t at = o.data.size();
        o.data.resize(at + size_t(bw) * size_t(bh) * 8), o.mips++;
        parallel(size_t(bh), [&](size_t y0, size_t y1) {
            for (size_t y = y0; y < y1; y++) for (int x = 0; x < bw; x++) {
                uint8_t c[16];
                for (int k = 0; k < 16; k++) c[k] = uint8_t(std::lround(v[size_t(std::min(int(y) * 4 + k / 4, h - 1)) * size_t(w) + size_t(std::min(x * 4 + k % 4, w - 1))]));
                block4(c, &o.data[at + (y * size_t(bw) + size_t(x)) * 8]);
            }
        }, 8);
    });
    return o;
}

Packed pack_plain(const Pixels& p) {
    Packed o{p.width, p.height, 0, {}};
    std::vector<Vec4> now(size_t(p.width) * size_t(p.height));
    for (size_t i = 0; i < now.size(); i++) { auto* q = &p.data[i * 4]; const float a = q[3] / 255.f; now[i] = {to_light(q[0] / 255.f) * a, to_light(q[1] / 255.f) * a, to_light(q[2] / 255.f) * a, a}; }
    sizes(std::move(now), p.width, p.height, [&](int, int, const std::vector<Vec4>& v) {
        o.mips++;
        for (auto& c : v) { const float k = c.w > 0 ? 1 / c.w : 0; for (float t : {to_screen(c.x * k), to_screen(c.y * k), to_screen(c.z * k), c.w}) o.data.push_back(uint8_t(std::lround(std::clamp(t, 0.f, 1.f) * 255))); }
    });
    return o;
}

Packed pack_normals(const Pixels& p) {
    Packed o{p.width, p.height, 0, {}};
    std::vector<Vec3> now(size_t(p.width) * size_t(p.height));
    parallel(now.size(), [&](size_t a, size_t b) { for (size_t i = a; i < b; i++) { auto* q = &p.data[i * size_t(p.channels)]; now[i] = {q[0] / 127.5f - 1, q[1] / 127.5f - 1, q[2] / 127.5f - 1}; } });
    for (int w = p.width, h = p.height;; w /= 2, h /= 2) {
        const int bw = (w + 3) / 4, bh = (h + 3) / 4;
        const size_t at = o.data.size();
        o.data.resize(at + size_t(bw) * size_t(bh) * 16);
        parallel(size_t(bh), [&](size_t y0, size_t y1) {
            for (size_t y = y0; y < y1; y++) for (int x = 0; x < bw; x++) {
                uint8_t u[16], v[16];
                for (int k = 0; k < 16; k++) {
                    const Vec3& n = now[size_t(std::min(int(y) * 4 + k / 4, h - 1)) * size_t(w) + size_t(std::min(x * 4 + k % 4, w - 1))];
                    u[k] = uint8_t(std::lround((n.x + 1) * 127.5f)), v[k] = uint8_t(std::lround((n.y + 1) * 127.5f));
                }
                uint8_t* to = &o.data[at + (y * size_t(bw) + size_t(x)) * 16];
                block4(u, to), block4(v, to + 8);
            }
        }, 8);
        o.mips++;
        if (w < 8 || h < 8) return o;
        std::vector<Vec3> half(size_t(w / 2) * size_t(h / 2));
        parallel(size_t(h / 2), [&](size_t y0, size_t y1) {
            for (size_t y = y0; y < y1; y++) for (size_t x = 0; x < size_t(w / 2); x++) {
                const Vec3* r = &now[2 * y * size_t(w) + 2 * x];
                half[y * size_t(w / 2) + x] = normalize(r[0] + r[1] + r[w] + r[w + 1]);
            }
        }, 8);
        now = std::move(half);
    }
}

size_t ImageHeader::expected() const {
    if (format > 3 || !width || !height || width > 16384 || height > 16384 || !layers || layers > 2048 || !mips || mips > 15 || !(std::max(width, height) >> (mips - 1))) return 0;
    size_t blocks = 0;
    for (uint32_t n = 0; n < mips; n++) blocks += size_t((std::max(width >> n, 1u) + 3) / 4) * ((std::max(height >> n, 1u) + 3) / 4);
    return blocks * (format == 3 ? 8 : 16) * layers;
}

}  // namespace atelie
