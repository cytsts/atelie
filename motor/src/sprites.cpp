// SPDX-License-Identifier: MIT
#include "atelie/sprites.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numeric>

namespace atelie {
static constexpr float Degree = 3.14159265f / 180;

Region cell(int index, int columns, int w, int h, int margin, int gap) {
    columns = std::max(columns, 1), index = std::max(index, 0);
    return {float(margin + index % columns * (w + gap)), float(margin + index / columns * (h + gap)), float(w), float(h)};
}

// O ponto inteiro da tela mais perto de `zoom * v`. É a única regra de encaixe: a câmera, o lugar da imagem e os cantos dela passam todos por aqui,
// um de cada vez. Assim quem anda junto com a câmera arredonda igual a ela e fica parado na tela, e a imagem não muda de tamanho ao andar.
static float nearest(float zoom, float v) { return std::floor(std::fma(zoom, v, .5f)); }

// Da cena para a tela, numa camada: tela = giro e zoom vezes o ponto, mais `t`.
struct View { float xx, xy, yx, yy, tx, ty; bool snapped; };
static View view(const Camera2D& c, const Layer& l, int width, int height) {
    View v = {};
    v.snapped = c.snap && c.whole();
    const float zoom = v.snapped ? std::round(c.zoom) : c.zoom, a = v.snapped ? 0 : c.turn * Degree, k = std::cos(a) * zoom, s = std::sin(a) * zoom;
    v.xx = k, v.xy = s, v.yx = -s, v.yy = k;                // a câmera gira para um lado, e o que ela vê, para o outro
    if (v.snapped) {
        // A camada inteira anda de ponto em ponto da tela: as imagens dela não mudam de distância umas das outras, e a linear não é lida entre dois pontos.
        // O meio da tela, o deslocamento da camada e a câmera viram ponto inteiro cada um por si, e só então se somam: ver `nearest`.
        v.tx = std::floor(float(width) / 2) + nearest(zoom, l.offset.x) - nearest(zoom, c.at.x * l.parallax.x);
        v.ty = std::floor(float(height) / 2) + nearest(zoom, l.offset.y) - nearest(zoom, c.at.y * l.parallax.y);
    } else {
        const float x = l.offset.x - c.at.x * l.parallax.x, y = l.offset.y - c.at.y * l.parallax.y;
        v.tx = float(width) / 2 + v.xx * x + v.xy * y, v.ty = float(height) / 2 + v.yx * x + v.yy * y;
    }
    return v;
}
// Com `fma` escrito, a conta é sempre a mesma: o canto que dois azulejos vizinhos dividem sai igual nos dois, bit a bit, e não abre fresta.
static float across(const View& v, float x, float y) { return std::fma(v.xx, x, std::fma(v.xy, y, v.tx)); }
static float down(const View& v, float x, float y) { return std::fma(v.yx, x, std::fma(v.yy, y, v.ty)); }

bool Camera2D::whole() const { return zoom > .5f && std::fabs(zoom - std::round(zoom)) < 1e-4f && std::fmod(turn, 360.f) == 0; }
Vec2 Camera2D::to_screen(Vec2 p, const Layer& l, int width, int height) const {
    const View v = view(*this, l, width, height);
    return {across(v, p.x, p.y), down(v, p.x, p.y)};
}
Vec2 Camera2D::to_scene(Vec2 p, const Layer& l, int width, int height) const {
    const View v = view(*this, l, width, height);
    const float x = p.x - v.tx, y = p.y - v.ty, all = v.xx * v.yy - v.xy * v.yx;
    return {(v.yy * x - v.xy * y) / all, (v.xx * y - v.yx * x) / all};
}
float Camera2D::fit(int screen_height, float tall) { return tall > 0 ? std::max(1.f, std::floor(float(screen_height) / tall)) : 1; }

Sprites::Sprites() : layers(1) {}
int Sprites::add_layer(const Layer& l) { layers.push_back(l); return int(layers.size()) - 1; }
int Sprites::find_layer(const std::string& name) const {
    for (size_t i = 0; i < layers.size(); i++) if (layers[i].name == name) return int(i);
    return -1;
}

static uint8_t byte(float v) { return uint8_t(std::clamp(v, 0.f, 1.f) * 255 + .5f); }
static uint32_t sortable(float v) {                         // os números em ordem viram inteiros na mesma ordem
    const uint32_t u = std::bit_cast<uint32_t>(v + 0.f);    // a soma tira o sinal do zero
    return u & 0x80000000u ? ~u : u | 0x80000000u;
}

void Sprites::arrange(const Camera2D& camera, const std::vector<Sheet>& sheets, int width, int height) {
    std::vector<uint32_t> by(layers.size()), rank(layers.size());
    std::iota(by.begin(), by.end(), 0u);
    std::stable_sort(by.begin(), by.end(), [&](uint32_t a, uint32_t b) { return layers[a].order < layers[b].order; });
    std::vector<View> views(layers.size());
    for (size_t k = 0; k < by.size(); k++) rank[by[k]] = uint32_t(k), views[k] = view(camera, layers[k], width, height);

    keys.clear(), made.clear(), quads.clear(), batches.clear();
    const float right = float(width), bottom = float(height);
    for (const Sprite& s : list) {
        if (s.layer < 0 || size_t(s.layer) >= layers.size() || s.image < 0 || size_t(s.image) >= sheets.size() || s.image > 0xFFFF) continue;
        const Layer& layer = layers[size_t(s.layer)];
        const Sheet& sheet = sheets[size_t(s.image)];
        const float alpha = s.color.a * layer.opacity;
        if (!layer.visible || !(alpha > 0) || sheet.width < 1 || sheet.height < 1) continue;
        const View& v = views[size_t(s.layer)];
        const Region r = s.region.w > 0 && s.region.h > 0 ? s.region : Region{0, 0, float(sheet.width), float(sheet.height)};
        const float w = s.size.x != 0 ? s.size.x : r.w, h = s.size.y != 0 ? s.size.y : r.h;
        const float x0 = -s.anchor.x * w, y0 = -s.anchor.y * h, x1 = x0 + w, y1 = y0 + h;
        Quad q = {};
        float* const c = q.corners;                         // em cima à esquerda, em cima à direita, embaixo à esquerda, embaixo à direita
        if (s.turn == 0 && v.snapped) {                     // o lugar da imagem em ponto inteiro, e os cantos a uma distância inteira dele: nada treme nem muda de tamanho
            const float x = v.tx + nearest(v.xx, s.at.x), y = v.ty + nearest(v.yy, s.at.y);
            c[0] = c[4] = x + nearest(v.xx, x0), c[2] = c[6] = x + nearest(v.xx, x1);
            c[1] = c[3] = y + nearest(v.yy, y0), c[5] = c[7] = y + nearest(v.yy, y1);
        } else {
            const float a = s.turn * Degree, k = s.turn == 0 ? 1 : std::cos(a), t = s.turn == 0 ? 0 : std::sin(a);
            const float local[4][2] = {{x0, y0}, {x1, y0}, {x0, y1}, {x1, y1}};
            for (int i = 0; i < 4; i++) {
                const float x = s.at.x + (local[i][0] * k - local[i][1] * t), y = s.at.y + (local[i][0] * t + local[i][1] * k);
                c[2 * i] = across(v, x, y), c[2 * i + 1] = down(v, x, y);
            }
        }
        if (std::max({c[0], c[2], c[4], c[6]}) <= 0 || std::min({c[0], c[2], c[4], c[6]}) >= right || std::max({c[1], c[3], c[5], c[7]}) <= 0 || std::min({c[1], c[3], c[5], c[7]}) >= bottom) continue;
        q.texel[0] = 1 / float(sheet.width), q.texel[1] = 1 / float(sheet.height);
        const float u0 = r.x * q.texel[0], u1 = (r.x + r.w) * q.texel[0], v0 = r.y * q.texel[1], v1 = (r.y + r.h) * q.texel[1];
        q.on_sheet[0] = s.flip_x ? u1 : u0, q.on_sheet[2] = s.flip_x ? u0 : u1, q.on_sheet[1] = s.flip_y ? v1 : v0, q.on_sheet[3] = s.flip_y ? v0 : v1;
        q.color[0] = byte(s.color.r), q.color[1] = byte(s.color.g), q.color[2] = byte(s.color.b), q.color[3] = byte(alpha);
        keys.push_back({uint64_t(rank[size_t(s.layer)]) << 48 | uint64_t(sortable(s.order)) << 16 | uint64_t(s.image), uint32_t(made.size())});
        made.push_back(q);
    }
    // Quem enche a lista já na ordem não paga por ela.
    const auto before = [](const Key& a, const Key& b) { return a.order < b.order; };
    if (std::is_sorted(keys.begin(), keys.end(), before)) quads.swap(made);
    else {
        std::stable_sort(keys.begin(), keys.end(), before);
        quads.resize(made.size());
        for (size_t i = 0; i < keys.size(); i++) quads[i] = made[keys[i].made];
    }
    for (size_t i = 0; i < keys.size(); i++) {
        const int image = int(keys[i].order & 0xFFFF);
        if (batches.empty() || batches.back().image != image) batches.push_back({image, uint32_t(i), 0});
        batches.back().count++;
    }
    count = {quads.size(), batches.size()};
}
}  // namespace atelie
