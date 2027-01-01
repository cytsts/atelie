// SPDX-License-Identifier: MIT
#include "atelie/brush.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "atelie/image.h"

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"
#pragma GCC diagnostic pop

namespace atelie {

static float to_srgb(float x) { return x <= .0031308f ? x * 12.92f : 1.055f * std::pow(x, 1 / 2.4f) - .055f; }
Color from_linear(float r, float g, float b) { return {to_srgb(r), to_srgb(g), to_srgb(b), 1}; }
Color mix(Color a, Color b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t}; }
static int rounded(float x) { return int(std::floor(x + .5f)); }

struct Brush::Font { std::vector<uint8_t> file; stbtt_fontinfo f = {}; int ascent = 0, descent = 0, gap = 0; };

Brush::Brush() : sheet(size_t(SheetSide) * SheetSide) {}
Brush::~Brush() = default;

bool Brush::open(const std::vector<std::string>& fonts, const std::string& picture_folder) {
    folder = picture_folder;
    if (fonts.empty()) return false;
    loaded = std::make_unique<Font[]>(Faces);
    for (size_t i = 0; i < Faces; i++) {
        Font& f = loaded[i];
        const std::string& path = i < fonts.size() ? fonts[i] : fonts[0];
        f.file = load_file(path);
        if (f.file.empty() || !stbtt_InitFont(&f.f, f.file.data(), 0)) return fprintf(stderr, "Falta a letra %s\n", path.c_str()), false;
        stbtt_GetFontVMetrics(&f.f, &f.ascent, &f.descent, &f.gap);
    }
    return true;
}

void Brush::begin(int w, int h) {
    quads.clear(), opacity = 1, offset_y = 0;
    // tudo cabe em 1920 × 1080: tela mais larga sobra dos lados, tela mais alta sobra em cima e embaixo
    const float fresh = std::max(std::min(float(w) / 1920, float(h) / 1080), .1f);
    if (fresh != scale || full) symbols.clear(), glyphs.clear(), sized.clear(), px = py = 1, row = 0, full = false;
    scale = fresh, width = float(w) / fresh, height = float(h) / fresh;
}

float Brush::snap_x(float x) const { return std::floor(x * scale + .5f); }
float Brush::snap_y(float y) const { return std::floor((y + offset_y) * scale + .5f); }
float Brush::hairline() const { return std::max(1.f, std::floor(scale + .25f)); }

bool Brush::fit(int w, int h, Place& o) {                   // em fileiras, da esquerda para a direita, com um ponto de folga
    if (px + w + 1 > SheetSide) px = 1, py += row + 1, row = 0;
    if (w + 2 > SheetSide || py + h + 1 > SheetSide) { full = true; return false; }
    o = {px, py, w, h}, px += w + 1, row = std::max(row, h);
    dirty_from = std::min(dirty_from, o.y), dirty_to = std::max(dirty_to, o.y + h);
    return true;
}

void Brush::put(Color c, float x, float y, float w, float h, const Place* q, float turn, bool flip_x, bool flip_y) {
    if (w <= 0 || h <= 0 || c.a * opacity <= 0 || quads.size() >= MaxQuads || (q && !q->w)) return;
    Quad o = {{x + w / 2, y + h / 2}, {w, h}, {c.r, c.g, c.b, c.a * opacity}, {}, turn, flip_x ? -1.f : 1.f, flip_y ? -1.f : 1.f, q ? 1.f : 0.f};
    if (q) o.on_sheet[0] = float(q->x), o.on_sheet[1] = float(q->y), o.on_sheet[2] = float(q->w), o.on_sheet[3] = float(q->h);
    quads.push_back(o);
}

void Brush::rect(Color c, float x, float y, float w, float h) { const float e = snap_x(x), d = snap_y(y); put(c, e, d, snap_x(x + w) - e, snap_y(y + h) - d, nullptr); }
void Brush::hline(Color c, float x, float y, float w) { const float e = snap_x(x); put(c, e, snap_y(y), snap_x(x + w) - e, hairline(), nullptr); }
void Brush::vline(Color c, float x, float y, float h) { const float d = snap_y(y); put(c, snap_x(x), d, hairline(), snap_y(y + h) - d, nullptr); }
void Brush::outline(Color c, float x, float y, float w, float h) {
    const float n = hairline() / scale;
    hline(c, x, y, w), hline(c, x, y + h - n, w);
    vline(c, x, y + n, h - 2 * n), vline(c, x + w - n, y + n, h - 2 * n);  // as de pé não passam por cima das deitadas: o canto sairia mais claro
}

static bool stretches(Symbol s) { return s == Symbol::Shadow || s == Symbol::Rule || s == Symbol::FadeSide || s == Symbol::FadeTop || s == Symbol::Glow; }
Brush::Place Brush::find_symbol(Symbol s, int w, int h, int radius) {
    if (stretches(s)) w = s == Symbol::Glow ? 480 : s == Symbol::FadeTop ? 1 : 64, h = s == Symbol::Glow ? 270 : s == Symbol::Shadow ? 32 : s == Symbol::FadeTop ? 64 : 1;
    auto [i, fresh] = symbols.try_emplace({int(s), w, h, radius});
    if (!fresh || !fit(w, h, i->second)) return i->second;
    const Place o = i->second;
    const int n = s == Symbol::Glow ? 1 : w * h > 4096 ? 4 : 8;  // muitas amostras nos pequenos, que são os que mostram o serrilhado
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        float total = 0;
        for (int k = 0; k < n * n; k++) total += coverage(s, (float(x) + (float(k % n) + .5f) / float(n)) / float(w), (float(y) + (float(k / n) + .5f) / float(n)) / float(h), float(w), float(h), float(radius));
        sheet[size_t(o.y + y) * SheetSide + size_t(o.x + x)] = 0x00ffffffu | uint32_t(rounded(std::clamp(total / float(n * n), 0.f, 1.f) * 255)) << 24;
    }
    return o;
}
void Brush::symbol(Symbol s, Color c, float x, float y, float w, float h) {
    const int pw = std::max(rounded(w * scale), 1), ph = std::max(rounded(h * scale), 1);
    const Place q = find_symbol(s, pw, ph, s == Symbol::Ring ? std::max(rounded(1.5f * scale), 1) : 0);
    put(c, snap_x(x), snap_y(y), float(pw), float(ph), &q);
}
void Brush::symbol_turned(Symbol s, Color c, float mx, float my, float side, float degrees) {
    const int p = std::max(rounded(side * scale), 1);
    const Place q = find_symbol(s, p, p, 0);
    put(c, mx * scale - float(p) / 2, (my + offset_y) * scale - float(p) / 2, float(p), float(p), &q, degrees * 3.14159265f / 180);
}
void Brush::stroke(Color c, float x0, float y0, float x1, float y1, float thickness) {
    const float dx = (x1 - x0) * scale, dy = (y1 - y0) * scale, w = std::hypot(dx, dy), h = std::max(thickness * scale, 1.f);
    put(c, (x0 + x1) / 2 * scale - w / 2, ((y0 + y1) / 2 + offset_y) * scale - h / 2, w, h, nullptr, std::atan2(dy, dx));
}
void Brush::box(Color c, float x, float y, float wide, float size, float radius, bool filled) {
    const int w = std::max(rounded(wide * scale), 1), h = std::max(rounded(size * scale), 1), r = std::clamp(rounded(radius * scale), 0, std::min(w, h) / 2), n = int(hairline());
    const float ox = snap_x(x), oy = snap_y(y);
    auto strip = [&](int dx, int dy, int sw, int sh) { put(c, ox + float(dx), oy + float(dy), float(sw), float(sh), nullptr); };
    // só os cantos são figura, a mesma virada para os quatro lados; nada passa por cima de nada, senão a emenda aparece
    if (filled) strip(r, 0, w - 2 * r, h), strip(0, r, r, h - 2 * r), strip(w - r, r, r, h - 2 * r);
    else strip(r, 0, w - 2 * r, n), strip(r, h - n, w - 2 * r, n), strip(0, r, n, h - 2 * r), strip(w - n, r, n, h - 2 * r);
    if (!r) return;
    const Place q = find_symbol(filled ? Symbol::Corner : Symbol::CornerLine, r, r, filled ? 0 : n);
    for (int d : {0, 1}) for (int b : {0, 1}) put(c, ox + float(d ? w - r : 0), oy + float(b ? h - r : 0), float(r), float(r), &q, 0, d, b);
}
void Brush::fade(Color c, float x, float y, float w, float h, bool from_top, bool reversed) {
    const Place q = find_symbol(from_top ? Symbol::FadeTop : Symbol::FadeSide, 0, 0, 0);
    put(c, snap_x(x), snap_y(y), w * scale, h * scale, &q, 0, reversed, reversed);
}
void Brush::rule(Color c, float x, float y, float w, bool with_diamond) {
    const float n = hairline() / scale;
    symbol(Symbol::Rule, c, x, y, w, n);
    if (with_diamond) diamond(with(c, std::min(c.a * 1.6f, 1.f)), x + w / 2, y + n / 2, 7);
}
void Brush::diamond(Color c, float mx, float my, float side) { symbol(Symbol::Diamond, c, mx - side / 2, my - side / 2, side, side); }

void Brush::panel(float x, float y, float w, float h) {
    constexpr float R = 8;
    const Color background = with(style.background, .92f), line = with(style.accent, .55f);
    rect(background, x + R, y, w - 2 * R, h), rect(background, x, y + R, R, h - 2 * R), rect(background, x + w - R, y + R, R, h - 2 * R);
    const float n = hairline() / scale, right = x + w - n, bottom = y + h - n;
    hline(line, x + R, y, w - 2 * R), hline(line, x + R, bottom, w - 2 * R), vline(line, x, y + R, h - 2 * R), vline(line, right, y + R, h - 2 * R);
    for (bool b : {false, true}) for (bool d : {false, true}) {  // o degrau do canto: a linha entra no painel e volta
        const float hy = b ? bottom - R : y + R, vx = d ? right - R : x + R;
        hline(line, d ? vx : x, hy, R + n), vline(line, vx, b ? hy + n : y, R);
        diamond(with(style.accent, .85f), d ? right - 2 : x + 2.5f, b ? bottom - 2 : y + 2.5f, 5);
    }
}
void Brush::panel_title(const std::string& s, float x, float y, float w) {
    const std::string room = shorten(s, style.title_text, w - 48, Face::Title);
    text(room, style.accent, x + w / 2, y + 28 - measure(room, style.title_text, Face::Title).y / 2, style.title_text, Face::Title, Align::Center);
    rule(with(style.accent, .6f), x + 24, y + 50, w - 48, true);
}

static int next_code(const char*& s) {                      // o código da próxima letra em UTF-8; 0 no fim
    const auto c = uint8_t(*s);
    if (!c) return 0;
    s++;
    int n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0, o = n == 3 ? c & 7 : n == 2 ? c & 15 : n == 1 ? c & 31 : c;
    while (n-- && *s) o = o << 6 | (uint8_t(*s++) & 63);
    return o;
}
const Brush::Glyph& Brush::glyph(Face face, int size, int code) {
    auto [i, fresh] = glyphs.try_emplace({int(face), size, code});
    Glyph& g = i->second;
    if (!fresh) return g;
    const Font& f = loaded[size_t(face)];
    const float e = stbtt_ScaleForMappingEmToPixels(&f.f, float(size) / 4);
    const int index = stbtt_FindGlyphIndex(&f.f, code);
    int advance, x0, y0, x1, y1;
    stbtt_GetGlyphHMetrics(&f.f, index, &advance, nullptr), stbtt_GetGlyphBitmapBox(&f.f, index, e, e, &x0, &y0, &x1, &y1);
    g.advance = float(advance) * e, g.dx = x0, g.dy = y0;
    if (x1 <= x0 || y1 <= y0 || !fit(x1 - x0, y1 - y0, g.place)) return g;
    std::vector<uint8_t> m(size_t(g.place.w) * size_t(g.place.h));
    stbtt_MakeGlyphBitmap(&f.f, m.data(), g.place.w, g.place.h, g.place.w, e, e, index);
    for (int y = 0; y < g.place.h; y++) for (int x = 0; x < g.place.w; x++) sheet[size_t(g.place.y + y) * SheetSide + size_t(g.place.x + x)] = 0x00ffffffu | uint32_t(m[size_t(y * g.place.w + x)]) << 24;
    return g;
}
Brush::Extent Brush::measure(const std::string& s, float size, Face face) {
    const int t = std::max(rounded(size * scale * 4), 4);
    const Font& f = loaded[size_t(face)];
    const float e = stbtt_ScaleForMappingEmToPixels(&f.f, float(t) / 4);
    float x = 0;
    for (const char* p = s.c_str(); int c = next_code(p);) { x += glyph(face, t, c).advance; const char* q = p; if (const int d = next_code(q)) x += float(stbtt_GetCodepointKernAdvance(&f.f, c, d)) * e; }
    return {std::ceil(x) / scale, std::ceil(float(f.ascent - f.descent) * e) / scale};
}
void Brush::text(const std::string& s, Color color, float x, float y, float size, Face face, Align side, bool shadow) {
    if (s.empty()) return;
    if (side != Align::Left) x -= measure(s, size, face).x * (side == Align::Center ? .5f : 1);
    const int t = std::max(rounded(size * scale * 4), 4);
    const Font& f = loaded[size_t(face)];
    const float e = stbtt_ScaleForMappingEmToPixels(&f.f, float(t) / 4), base = snap_y(y) + std::floor(float(f.ascent) * e + .5f), start = snap_x(x);
    for (int pass = shadow ? 0 : 1; pass < 2; pass++) {
        float advance = start + (pass ? 0 : hairline());
        for (const char* p = s.c_str(); int c = next_code(p);) {
            const Glyph& g = glyph(face, t, c);
            put(pass ? color : with(style.background, color.a), std::floor(advance + .5f) + float(g.dx), base + (pass ? 0 : hairline()) + float(g.dy), float(g.place.w), float(g.place.h), &g.place);
            advance += g.advance;
            const char* q = p;
            if (const int d = next_code(q)) advance += float(stbtt_GetCodepointKernAdvance(&f.f, c, d)) * e;
        }
    }
}
std::string Brush::shorten(const std::string& s, float size, float room, Face face) {
    if (measure(s, size, face).x <= room) return s;
    std::string cut = s;
    while (!cut.empty()) {
        do { const auto c = uint8_t(cut.back()); cut.pop_back(); if ((c & 0xc0) != 0x80) break; } while (!cut.empty());
        while (!cut.empty() && cut.back() == ' ') cut.pop_back();
        if (measure(cut + "…", size, face).x <= room) break;
    }
    return cut + "…";
}

std::vector<Brush::Piece> Brush::split(const std::string& s) {
    std::vector<Piece> o;
    for (size_t i = 0; i < s.size();) {
        const size_t h = s.find('[', i), f = h == std::string::npos ? h : s.find(']', h);
        if (f == std::string::npos) { o.push_back({s.substr(i), false}); break; }
        if (h > i) o.push_back({s.substr(i, h - i), false});
        o.push_back({s.substr(h + 1, f - h - 1), true}), i = f + 1;
    }
    for (size_t i = 0; i < o.size(); i++) if (!o[i].key) {  // os espaços junto da etiqueta são dela
        auto& t = o[i].text;
        if (i) t.erase(0, std::min(t.find_first_not_of(' '), t.size()));
        if (i + 1 < o.size()) t.erase(t.find_last_not_of(' ') + 1);
    }
    std::erase_if(o, [](const Piece& p) { return !p.key && p.text.empty(); });
    return o;
}
static float gap(bool after_key, float size) { return size * (after_key ? .45f : .95f); }
static bool is_mouse(const std::string& s) { return s == "Botão esquerdo" || s == "Botão direito"; }
float Brush::measure_key(const std::string& s, float size) {
    const float side = std::floor(size * 1.4f + .5f);
    return is_mouse(s) ? side : std::max(side, measure(s, std::max(size * .82f, style.small_text), Face::Strong).x + 12);
}
float Brush::key(const std::string& s, float x, float my, float size, bool lit) {
    const float side = std::floor(size * 1.4f + .5f), w = measure_key(s, size), top = my - side / 2, text_size = std::max(size * .82f, style.small_text);
    if (is_mouse(s)) { symbol(s == "Botão esquerdo" ? Symbol::MouseLeft : Symbol::MouseRight, style.accent, x, top, side, side); return w; }
    box(with(style.background, .6f), x, top, w, side, 3, true), box(with(style.accent, lit ? 1 : .7f), x, top, w, side, 3, false);
    const Extent m = measure(s, text_size, Face::Strong);
    text(s, lit ? style.accent : style.text, x + (w - m.x) / 2, my - m.y / 2, text_size, Face::Strong);
    return w;
}
float Brush::measure_phrase(const std::string& s, float size) {
    float w = 0, f = 0;
    for (auto& p : split(s)) w += f + (p.key ? measure_key(p.text, size) : measure(p.text, size).x), f = gap(p.key, size);
    return w;
}
void Brush::phrase(const std::string& s, Color c, float x, float my, float size, Align side, bool shadow) {
    if (side != Align::Left) x -= measure_phrase(s, size) * (side == Align::Center ? .5f : 1);
    for (auto& p : split(s)) {
        if (p.key) { x += key(p.text, x, my, size) + gap(true, size); continue; }
        const Extent m = measure(p.text, size);
        text(p.text, c, x, my - m.y / 2, size, Face::Body, Align::Left, shadow), x += m.x + gap(false, size);
    }
}
void Brush::floating_phrase(const std::string& s, Color c, float mx, float my, float size) {
    const float w = measure_phrase(s, size), blot = w * 1.35f + 90;  // a mancha passa bem das pontas: a parte cheia dela é que fica debaixo das letras
    symbol(Symbol::Shadow, with(style.background, .72f), mx - blot / 2, my - size * 1.5f, blot, size * 3);
    phrase(s, c, mx - w / 2, my, size, Align::Left, true);
}
void Brush::bar(Color c, float x, float y, float w, float h, float part, float ceiling) {
    ceiling = std::max(ceiling, 1.f);
    const float whole = w * ceiling;
    rect(with(style.background, .72f), x - 1, y - 1, whole + 2, h + 2);
    if (ceiling > 1) rect(with(style.accent, .22f), x + w, y, whole - w, h);
    rect(c, x, y, w * std::clamp(part, 0.f, ceiling), h), outline(with(style.accent, .4f), x - 2, y - 2, whole + 4, h + 4);
    if (ceiling > 1) vline(style.accent, x + w, y - 4, h + 8);
}

void Brush::cut(size_t from, float x, float y, float w, float h) {
    const float lo[2] = {snap_x(x), snap_y(y)}, hi[2] = {snap_x(x + w), snap_y(y + h)};
    size_t kept = std::min(from, quads.size());
    for (size_t i = kept; i < quads.size(); i++) {
        Quad q = quads[i];
        bool in = true;
        for (int k = 0; k < 2 && in; k++) {
            const float a = q.center[k] - q.size[k] / 2, b = a + q.size[k], a2 = std::max(a, lo[k]), b2 = std::min(b, hi[k]);
            if (q.turn != 0) { in = q.center[k] >= lo[k] && q.center[k] < hi[k]; continue; }
            if (!(in = b2 > a2)) break;
            const float part = q.on_sheet[2 + k] / q.size[k];  // pontos da folha por ponto da tela
            q.on_sheet[k] += ((k ? q.flip_y : q.flip_x) < 0 ? b - b2 : a2 - a) * part;
            q.center[k] = (a2 + b2) / 2, q.size[k] = b2 - a2, q.on_sheet[2 + k] = (b2 - a2) * part;
        }
        if (in) quads[kept++] = q;
    }
    quads.resize(kept);
}

const Brush::Picture* Brush::open_picture(int item) {
    auto [i, fresh] = pictures.try_emplace(item);
    if (fresh) {
        const auto b = load_file(folder + "/" + std::to_string(item) + ".png");
        if (auto p = b.empty() ? Pixels{} : decode_image(b.data(), b.size(), 4); p.width) i->second = {p.width, p.height, std::move(p.data)};
    }
    return i->second.w ? &i->second : nullptr;
}
void Brush::set_picture(int item, int width, int height, std::vector<uint8_t> rgba) {
    const bool whole = width > 0 && height > 0 && rgba.size() == size_t(width) * size_t(height) * 4;
    pictures.insert_or_assign(item, whole ? Picture{width, height, std::move(rgba)} : Picture{});
    std::erase_if(sized, [&](const auto& s) { return std::get<0>(s.first) == item; });
}
Brush::Extent Brush::picture_size(int item) { const Picture* f = open_picture(item); return f ? Extent{float(f->w), float(f->h)} : Extent{}; }
bool Brush::has_picture(int item) { return open_picture(item); }
Brush::Place Brush::find_picture(int item, int w, int h, bool turned, Cut cut) {
    const Picture* f = open_picture(item);
    if (f) {                                                // o pedaço que passa da beira para nela
        cut.x = std::clamp(cut.x, 0, f->w - 1), cut.y = std::clamp(cut.y, 0, f->h - 1);
        cut.w = cut.w > 0 ? std::min(cut.w, f->w - cut.x) : f->w - cut.x, cut.h = cut.h > 0 ? std::min(cut.h, f->h - cut.y) : f->h - cut.y;
    }
    auto [i, fresh] = sized.try_emplace({item, w, h, turned, cut.x, cut.y, cut.w, cut.h});
    if (!fresh || !f || !fit(w, h, i->second)) return i->second;
    const Place o = i->second;
    // a média, pesada pela cobertura, do que cai em cada ponto; girada, a figura dá um quarto de volta no sentido do relógio
    const int sw = turned ? h : w, sh = turned ? w : h;
    const float px_ = float(cut.w) / float(sw), py_ = float(cut.h) / float(sh);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        const float u = turned ? float(y) : float(x), v = turned ? float(w - 1 - x) : float(y);
        const float u0 = u * px_, u1 = std::max((u + 1) * px_, u0 + 1), v0 = v * py_, v1 = std::max((v + 1) * py_, v0 + 1);
        float s[4] = {}, weight_sum = 0;
        for (int fy = int(v0); fy < std::min(int(std::ceil(v1)), cut.h); fy++) for (int fx = int(u0); fx < std::min(int(std::ceil(u1)), cut.w); fx++) {
            const float weight = (std::min(float(fx + 1), u1) - std::max(float(fx), u0)) * (std::min(float(fy + 1), v1) - std::max(float(fy), v0));
            const uint8_t* q = &f->p[(size_t(cut.y + fy) * size_t(f->w) + size_t(cut.x + fx)) * 4];
            for (int k = 0; k < 3; k++) s[k] += float(q[k]) * float(q[3]) * weight;
            s[3] += float(q[3]) * weight, weight_sum += weight;
        }
        uint32_t c = uint32_t(rounded(s[3] / std::max(weight_sum, 1e-6f))) << 24;
        for (int k = 0; k < 3; k++) c |= uint32_t(std::clamp(rounded(s[k] / std::max(s[3], 1e-3f)), 0, 255)) << (8 * k);
        sheet[size_t(o.y + y) * SheetSide + size_t(o.x + x)] = c;
    }
    return o;
}
void Brush::picture(int item, float x, float y, float w, float h, bool turned, float alpha, Cut cut) {
    const Place q = find_picture(item, std::max(rounded(w * scale), 1), std::max(rounded(h * scale), 1), turned, cut);
    put({1, 1, 1, alpha}, snap_x(x), snap_y(y), float(q.w), float(q.h), &q);
}
void Brush::picture_in_frame(int item, float x, float y, float side, float alpha) {
    const Picture* f = open_picture(item);
    if (!f) return;
    const float wide = float(f->w), size = float(f->h), longest = std::max(wide, size), thin = std::min(wide, size) / longest;
    const bool diagonal = thin < .6f;                       // o que é comprido vai atravessado, para aparecer
    const float long_side = diagonal ? side * 1.41421356f / (1 + thin) : side;
    const int w = std::max(rounded(wide * long_side * scale / longest), 1), h = std::max(rounded(size * long_side * scale / longest), 1);
    const Place q = find_picture(item, w, h, false, {});
    const float mx = (x + side / 2) * scale, my = (y + offset_y + side / 2) * scale, cx = mx - float(w) / 2, cy = my - float(h) / 2;
    put({1, 1, 1, alpha}, diagonal ? cx : std::floor(cx + .5f), diagonal ? cy : std::floor(cy + .5f), float(w), float(h), &q, diagonal ? (size > wide ? .78539816f : -.78539816f) : 0);
}
}  // namespace atelie
