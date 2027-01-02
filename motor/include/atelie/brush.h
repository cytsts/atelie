// SPDX-License-Identifier: MIT
// O pincel das telas: tudo em unidades de 1920 × 1080, em qualquer tamanho de janela. Aqui só se monta uma lista de retângulos
// e uma folha com letras, símbolos e figuras no tamanho exato; quem os leva para a placa é `BrushRenderer`.
#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

namespace atelie {
struct Color { float r = 1, g = 1, b = 1, a = 1; };
constexpr Color hex(uint32_t c, float a = 1) { return {float(c >> 16 & 255) / 255, float(c >> 8 & 255) / 255, float(c & 255) / 255, a}; }
constexpr Color with(Color c, float a) { return {c.r, c.g, c.b, a}; }
Color from_linear(float r, float g, float b);
Color mix(Color a, Color b, float t);

// As cores com que o pincel monta painel, tecla, barra e sombra de letra. O jogo troca pelas dele.
struct Style { Color background = hex(0x14110D), text = hex(0xE9DDC2), accent = hex(0xB8924A); float small_text = 13, title_text = 26; };

enum class Symbol : uint8_t { Diamond, Disc, Ring, Arrow, Sun, Moon, Cloud, House, MouseLeft, MouseRight, Shadow, Glow, Rule, FadeSide, FadeTop, Corner, CornerLine };
float coverage(Symbol, float u, float v, float width, float height, float radius);

enum class Face : uint8_t { Body, Strong, Title, Mono, MonoStrong };  // o papel de cada letra; o arquivo é o jogo que diz
enum class Align : uint8_t { Left, Center, Right };

class Brush {
public:
    static constexpr int SheetSide = 2048, MaxQuads = 32768, Faces = 5;
    struct Quad { float center[2], size[2]; float color[4]; float on_sheet[4]; float turn, flip_x, flip_y, textured; };  // o que a placa recebe, em pontos da tela
    struct Extent { float x, y; };

    Brush();
    ~Brush();
    // Um arquivo por papel, na ordem de `Face`; o que faltar no fim usa o primeiro. `pictures`: a pasta dos <número>.png.
    bool open(const std::vector<std::string>& fonts, const std::string& pictures = {});
    void begin(int width, int height);
    Style style;
    float scale = 1, width = 1920, height = 1080, opacity = 1, offset_y = 0;
    std::vector<Quad> quads;
    std::vector<uint32_t> sheet;                            // RGBA; só se acrescenta, nunca se troca o que já está lá
    int dirty_from = 1 << 30, dirty_to = 0;                 // as linhas da folha que a placa ainda não tem

    void rect(Color, float x, float y, float w, float h);
    void hline(Color, float x, float y, float w);
    void vline(Color, float x, float y, float h);
    void outline(Color, float x, float y, float w, float h);
    void symbol(Symbol, Color, float x, float y, float w, float h);
    void symbol_turned(Symbol, Color, float center_x, float center_y, float side, float degrees);
    void stroke(Color, float x0, float y0, float x1, float y1, float thickness);
    void box(Color, float x, float y, float w, float h, float radius, bool filled);
    void fade(Color, float x, float y, float w, float h, bool from_top, bool reversed);
    void rule(Color, float x, float y, float w, bool diamond = false);
    void diamond(Color, float center_x, float center_y, float side);
    void panel(float x, float y, float w, float h);
    void panel_title(const std::string&, float x, float y, float w);

    Extent measure(const std::string&, float height, Face = Face::Body);
    void text(const std::string&, Color, float x, float y, float height, Face = Face::Body, Align = Align::Left, bool shadow = false);
    std::string shorten(const std::string&, float height, float width, Face = Face::Body);
    // Frase com teclas entre colchetes: "[R] girar  [G] largar".
    float measure_phrase(const std::string&, float height);
    void phrase(const std::string&, Color, float x, float center_y, float height, Align = Align::Left, bool shadow = false);
    void floating_phrase(const std::string&, Color, float center_x, float center_y, float height);
    float measure_key(const std::string&, float height);
    float key(const std::string&, float x, float center_y, float height, bool lit = false);
    void bar(Color, float x, float y, float w, float h, float part, float ceiling = 1);
    void cut(size_t from, float x, float y, float w, float h);  // do que foi desenhado desde `quads[from]`, só fica o que está dentro. O que está girado sai inteiro ou fica inteiro

    struct Cut { int x, y, w, h; };                         // um pedaço da figura, em pontos dela; sem largura, ela inteira
    void set_picture(int item, int width, int height, std::vector<uint8_t> rgba);  // a figura que não vem da pasta; a deste número é trocada
    bool has_picture(int item);
    Extent picture_size(int item);                          // em pontos dela; zero se não há
    void picture(int item, float x, float y, float w, float h, bool turned, float alpha = 1, Cut cut = {});
    void picture_in_frame(int item, float x, float y, float side, float alpha = 1);

private:
    struct Font;
    struct Place { int x = 0, y = 0, w = 0, h = 0; };
    struct Glyph { Place place; int dx = 0, dy = 0; float advance = 0; };
    struct Picture { int w = 0, h = 0; std::vector<uint8_t> p; };
    struct Piece { std::string text; bool key; };
    bool fit(int w, int h, Place&);
    float snap_x(float x) const, snap_y(float y) const, hairline() const;
    void put(Color, float x, float y, float w, float h, const Place*, float turn = 0, bool flip_x = false, bool flip_y = false);
    Place find_symbol(Symbol, int w, int h, int radius);
    const Glyph& glyph(Face, int size, int code);
    const Picture* open_picture(int item);
    Place find_picture(int item, int w, int h, bool turned, Cut cut);
    static std::vector<Piece> split(const std::string&);
    std::unique_ptr<Font[]> loaded;
    std::map<std::tuple<int, int, int, int>, Place> symbols;
    std::map<std::tuple<int, int, int>, Glyph> glyphs;
    std::map<std::tuple<int, int, int, bool, int, int, int, int>, Place> sized;
    std::map<int, Picture> pictures;
    std::string folder;
    int px = 1, py = 1, row = 0;                            // onde a folha está livre
    bool full = false;
};
}  // namespace atelie
