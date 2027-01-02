// SPDX-License-Identifier: MIT
#include "doll.h"

#include <algorithm>
#include <array>

#include "atelie/image.h"

namespace {
struct Ink { uint8_t r, g, b; };
struct Shades { Ink base, light, dark; };                   // a cor principal da parte, a do brilho e a da sombra
constexpr Shades Skin{{236, 188, 140}, {250, 214, 176}, {200, 150, 105}}, Hair{{150, 90, 40}, {190, 130, 70}, {105, 60, 25}}, Cloth{{60, 100, 200}, {120, 160, 240}, {40, 65, 140}};
constexpr Ink Dark{40, 30, 30}, Shoe{70, 50, 40}, Mark{255, 0, 255};
enum View { Front, Side, Back };                            // baixo, esquerda e cima
constexpr const char* Views[3] = {"baixo", "esquerda", "cima"};

// Um quadro em branco, onde se pintam retângulos; os cantos são de dentro, os dois contados.
struct Canvas {
    std::vector<uint8_t> rgba = std::vector<uint8_t>(size_t(DollSide) * DollSide * 4);
    void point(int x, int y, Ink c) {
        if (x < 0 || y < 0 || x >= DollSide || y >= DollSide) return;
        uint8_t* p = &rgba[size_t(y * DollSide + x) * 4];
        p[0] = c.r, p[1] = c.g, p[2] = c.b, p[3] = 255;
    }
    void clear(int x, int y) { if (x >= 0 && y >= 0 && x < DollSide && y < DollSide) rgba[size_t(y * DollSide + x) * 4 + 3] = 0; }
    void rect(int x0, int y0, int x1, int y1, Ink c) { for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) point(x, y, c); }
    // O retângulo na cor principal, com um brilho no meio da linha de cima e a linha de baixo na sombra: é o claro e escuro que a troca de cor guarda.
    void shaded(int x0, int y0, int x1, int y1, const Shades& s) {
        rect(x0, y0, x1, y1, s.base);
        if (y1 > y0) rect(x0, y1, x1, y1, s.dark);
        const int third = (x1 - x0 + 1) / 3;
        if (third) rect(x0 + third, y0, x0 + 2 * third - 1, y0, s.light);
    }
    // A camada: só o pedaço pintado.
    DollLayer layer(std::string name) const {
        int x0 = DollSide, y0 = DollSide, x1 = -1, y1 = -1;
        for (int y = 0; y < DollSide; y++) for (int x = 0; x < DollSide; x++) if (rgba[size_t(y * DollSide + x) * 4 + 3]) x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y);
        DollLayer l{.name = std::move(name), .x = x0, .y = y0, .w = x1 - x0 + 1, .h = y1 - y0 + 1};
        for (int y = y0; y <= y1; y++) l.rgba.insert(l.rgba.end(), &rgba[size_t(y * DollSide + x0) * 4], &rgba[size_t(y * DollSide + x1 + 1) * 4]);
        return l;
    }
};

// Nos quadros 2 e 4 o corpo desce um ponto, e tudo o que se prende nele desce junto; no 2 uma perna encolhe, no 4 a outra.
int bob(int frame) { return frame % 2; }

void body(Canvas& c, bool wide, View view, int frame) {
    const int down = bob(frame), grow = wide ? 2 : 0;
    if (view == Side) {
        c.rect(14, 12 + down, 16, 13 + down, Skin.dark);                                     // o pescoço
        c.shaded(13 - grow / 2, 14 + down, 18 + grow / 2, 23, Skin);                         // o tronco
        const int arm = frame == 1 ? 13 : frame == 3 ? 17 : 15;                              // o braço balança por cima do tronco
        c.rect(arm, 15 + down, arm + 1, 21 + down, Skin.dark);
        if (frame % 2) c.rect(12, 24, 14, 29, Skin.base), c.rect(17, 24, 19, 29, Skin.base), c.rect(12, 29, 14, 29, Shoe), c.rect(17, 29, 19, 29, Shoe);
        else c.rect(14, 24, 17, 29, Skin.base), c.rect(14, 29, 17, 29, Shoe);
        return;
    }
    c.rect(14, 12 + down, 17, 13 + down, Skin.dark);
    c.shaded(12 - grow, 14 + down, 19 + grow, 23, Skin);
    c.rect(10 - grow, 15 + down, 11 - grow, 21 + down, Skin.base), c.rect(20 + grow, 15 + down, 21 + grow, 21 + down, Skin.base);
    const int left = frame == 1 ? 27 : 29, right = frame == 3 ? 27 : 29;                     // até onde vai cada perna
    c.rect(12 - grow / 2, 24, 14, left, Skin.base), c.rect(12 - grow / 2, left, 14, left, Shoe);
    c.rect(17, 24, 19 + grow / 2, right, Skin.base), c.rect(17, right, 19 + grow / 2, right, Shoe);
}

void head(Canvas& c, bool round, View view, int frame) {
    const int down = bob(frame), x0 = 11, x1 = view == Side ? 19 : 20;
    c.shaded(x0, 3 + down, x1, 11 + down, Skin);
    if (round) for (const int x : {x0, x1}) for (const int y : {3 + down, 11 + down}) c.clear(x, y);
    if (view == Side) c.point(10, 8 + down, Skin.dark), c.point(12, 7 + down, Dark);         // o nariz e um olho
    if (view == Front) c.rect(13, 7 + down, round ? 13 : 14, 7 + down, Dark), c.rect(round ? 18 : 17, 7 + down, 18, 7 + down, Dark);
}

void hair(Canvas& c, int kind, View view, int frame) {     // 0 curto, 1 longo, 2 moicano
    const int down = bob(frame);
    if (kind == 2) {
        if (view == Side) c.shaded(12, down, 19, 3 + down, Hair);
        else c.shaded(14, down, 17, (view == Back ? 8 : 4) + down, Hair);
        return;
    }
    if (view == Side) c.shaded(12, 2 + down, 20, 4 + down, Hair), c.shaded(kind ? 17 : 18, 5 + down, kind ? 21 : 20, (kind ? 13 : 8) + down, Hair);
    else if (view == Back) c.shaded(kind ? 10 : 11, 2 + down, kind ? 21 : 20, (kind ? 13 : 8) + down, Hair);
    else {
        c.shaded(11, 2 + down, 20, 4 + down, Hair);
        if (kind) c.rect(10, 3 + down, 11, 12 + down, Hair.base), c.rect(20, 3 + down, 21, 12 + down, Hair.base);
    }
}

void clothes(Canvas& c, bool tunic, View view, int frame) {
    const int down = bob(frame), x0 = view == Side ? 13 : 12, x1 = view == Side ? 18 : 19;
    if (tunic) { c.shaded(x0, 14 + down, x1, 25, Cloth), c.rect(x0, 21, x1, 21, Cloth.dark); return; }
    c.shaded(x0, 14 + down, x1, 20 + down, Cloth);
    if (view == Front) for (int y = 14 + down; y <= 20 + down; y++) c.clear(15, y), c.clear(16, y);  // o colete é aberto na frente
}

// O encaixe, para a conferência: uma caixa que pega a beira da parte e o pedaço de quem a segura, e desce junto com o corpo.
void mark(Canvas& c, int y0, int y1, int frame) { c.rect(9, y0 + bob(frame), 22, y1 + bob(frame), Mark); }

uint32_t crc(const std::vector<uint8_t>& data) {
    static const auto table = [] {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; t[i] = c; }
        return t;
    }();
    uint32_t c = ~0u;
    for (const uint8_t byte : data) c = table[(c ^ byte) & 255] ^ (c >> 8);
    return ~c;
}
void put(std::vector<uint8_t>& out, uint32_t value, int bytes) { for (int i = 0; i < bytes; i++) out.push_back(uint8_t(value >> (8 * i))); }
}  // namespace

std::vector<DollLayer> doll_layers() {
    std::vector<DollLayer> all;
    // Uma opção: as três direções pintadas, com os quatro quadros de cada uma.
    const auto option = [&](const std::string& name, auto&& paint) {
        for (const View view : {Front, Side, Back})
            for (int frame = 0; frame < DollFrames; frame++) {
                Canvas c;
                paint(c, view, frame);
                all.push_back(c.layer(name + "/" + Views[view] + "/" + std::to_string(frame + 1)));
            }
    };
    const auto joint = [&](const std::string& name, int y0, int y1) { option(name, [&](Canvas& c, View, int frame) { mark(c, y0, y1, frame); }); };
    option("corpo/magro", [](Canvas& c, View v, int f) { body(c, false, v, f); });
    option("corpo/largo", [](Canvas& c, View v, int f) { body(c, true, v, f); });
    joint("roupa/@corpo", 13, 16);
    option("roupa/tunica", [](Canvas& c, View v, int f) { clothes(c, true, v, f); });
    option("roupa/colete", [](Canvas& c, View v, int f) { clothes(c, false, v, f); });
    joint("cabeca/@corpo", 9, 13);
    option("cabeca/redonda", [](Canvas& c, View v, int f) { head(c, true, v, f); });
    option("cabeca/quadrada", [](Canvas& c, View v, int f) { head(c, false, v, f); });
    joint("cabelo/@cabeca", 1, 5);
    option("cabelo/curto", [](Canvas& c, View v, int f) { hair(c, 0, v, f); });
    option("cabelo/longo", [](Canvas& c, View v, int f) { hair(c, 1, v, f); });
    option("cabelo/moicano", [](Canvas& c, View v, int f) { hair(c, 2, v, f); });
    for (DollLayer& l : all) for (const char* seen : {"corpo/magro/baixo/1", "roupa/tunica/baixo/1", "cabeca/redonda/baixo/1", "cabelo/curto/baixo/1"}) l.visible = l.visible || l.name == seen;
    return all;
}

std::vector<uint8_t> pack_ora(int width, int height, const std::vector<DollLayer>& layers) {
    std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
    const auto text = [](const std::string& s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    // A lista de camadas: a de cima vem primeiro, e cada nome antes da última barra vira um grupo, como no Krita.
    std::string list = "<?xml version='1.0' encoding='UTF-8'?>\n<image version=\"0.0.3\" w=\"" + std::to_string(width) + "\" h=\"" + std::to_string(height) + "\" xres=\"72\" yres=\"72\">\n<stack name=\"root\">\n";
    std::vector<std::string> open;
    std::vector<uint8_t> merged(size_t(width) * size_t(height) * 4);
    for (size_t i = layers.size(); i--;) {
        const DollLayer& l = layers[i];
        std::vector<std::string> names;
        for (size_t from = 0, cut = 0; cut != l.name.npos; from = cut + 1) cut = l.name.find('/', from), names.push_back(l.name.substr(from, cut - from));
        size_t common = 0;
        while (common < open.size() && common + 1 < names.size() && open[common] == names[common]) common++;
        for (; open.size() > common; open.pop_back()) list += "</stack>\n";
        for (; open.size() + 1 < names.size(); open.push_back(names[open.size()])) list += "<stack name=\"" + names[open.size()] + "\" opacity=\"1.0\" visibility=\"visible\">\n";
        const std::string file = "data/" + std::to_string(i) + ".png";
        list += "<layer name=\"" + names.back() + "\" src=\"" + file + "\" x=\"" + std::to_string(l.x) + "\" y=\"" + std::to_string(l.y) + "\" opacity=\"" + std::to_string(l.opacity / 255.) + "\" visibility=\"" + (l.visible ? "visible" : "hidden") + "\" composite-op=\"" + l.blend + "\"/>\n";
        files.emplace_back(file, atelie::encode_png(l.rgba.data(), l.w, l.h, 4));
    }
    for (; !open.empty(); open.pop_back()) list += "</stack>\n";
    list += "</stack>\n</image>\n";
    for (const DollLayer& l : layers) {                     // a imagem juntada: as que aparecem, da de baixo para a de cima; no boneco não há ponto meio transparente
        if (!l.visible) continue;
        for (int y = 0; y < l.h; y++) for (int x = 0; x < l.w; x++) {
            const uint8_t* from = &l.rgba[size_t(y * l.w + x) * 4];
            if (from[3] && l.x + x >= 0 && l.y + y >= 0 && l.x + x < width && l.y + y < height) std::copy(from, from + 4, &merged[(size_t(l.y + y) * size_t(width) + size_t(l.x + x)) * 4]);
        }
    }
    const std::vector<uint8_t> seen = atelie::encode_png(merged.data(), width, height, 4);
    files.insert(files.begin(), {{"mimetype", text("image/openraster")}, {"stack.xml", text(list)}});
    files.emplace_back("mergedimage.png", seen), files.emplace_back("Thumbnails/thumbnail.png", seen);

    // O zip, sem compressão e com data fixa: cada arquivo com o cabeçalho dele, e a lista de todos no fim.
    std::vector<uint8_t> zip, index;
    for (const auto& [name, data] : files) {
        const uint32_t at = uint32_t(zip.size()), sum = crc(data), size = uint32_t(data.size());
        const auto head = [&](std::vector<uint8_t>& out) { put(out, 20, 2), put(out, 0, 2), put(out, 0, 2), put(out, 0, 2), put(out, 0x21, 2), put(out, sum, 4), put(out, size, 4), put(out, size, 4), put(out, uint32_t(name.size()), 2), put(out, 0, 2); };
        put(zip, 0x04034b50, 4), head(zip), zip.insert(zip.end(), name.begin(), name.end()), zip.insert(zip.end(), data.begin(), data.end());
        put(index, 0x02014b50, 4), put(index, 20, 2), head(index), put(index, 0, 2), put(index, 0, 2), put(index, 0, 2), put(index, 0, 4), put(index, at, 4), index.insert(index.end(), name.begin(), name.end());
    }
    const uint32_t at = uint32_t(zip.size()), size = uint32_t(index.size());
    zip.insert(zip.end(), index.begin(), index.end());
    put(zip, 0x06054b50, 4), put(zip, 0, 2), put(zip, 0, 2), put(zip, uint32_t(files.size()), 2), put(zip, uint32_t(files.size()), 2), put(zip, size, 4), put(zip, at, 4), put(zip, 0, 2);
    return zip;
}

const char* doll_recipe(int which) {
    return which == 0 ? R"(# SPDX-License-Identifier: MIT
# A ruiva: magra, de túnica verde e cabelo longo.
[personagem]
formato = 1
arquivo = "boneco.ora"

[partes]
corpo = "magro"
roupa = "tunica"
cabeca = "redonda"
cabelo = "longo"

[cores]
roupa = "#2e8b57"
cabelo = "#c0392b"
)" : R"(# SPDX-License-Identifier: MIT
# O guarda: largo, de colete roxo e moicano loiro, com o passo mais lento.
[personagem]
formato = 1
arquivo = "boneco.ora"
anda.tempo = 0.2
anda.passo = [2, 4]

[partes]
corpo = "largo"
roupa = "colete"
cabeca = "quadrada"
cabelo = "moicano"

[cores]
roupa = "#6c3483"   # o mesmo azul do arquivo, levado para o roxo
cabelo = "#f1c40f"
)";
}
