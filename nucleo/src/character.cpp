// SPDX-License-Identifier: MIT
#include "atelie/character.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <set>

#include "atelie/frames_file.h"
#include "reader.h"

namespace atelie {
using namespace toml;
constexpr int Format = 1;
constexpr size_t MostFlaws = 20;
constexpr int Reach = 3;                                    // até quantos pontos de deslocamento a mensagem sabe dizer para que lado foi
constexpr int Left = int(Facing::Left), Right = int(Facing::Right);
constexpr const char* Named = "tem só minúsculas sem acento, algarismos, - e _, e começa por letra";

// A mesma regra do nome de uma animação.
static bool is_id(std::string_view s) { return !s.empty() && s.size() <= 80 && lower(s[0]) && std::all_of(s.begin(), s.end(), [](char c) { return lower(c) || digit(c) || c == '-' || c == '_'; }); }
// O que veio do arquivo e vai para uma mensagem: sem letra de controle, nem as de U+0080 a U+009F, e curto, sem cortar uma letra ao meio.
static std::string shown(std::string_view s) {
    size_t end = std::min<size_t>(s.size(), 120);
    while (end && end < s.size() && (s[end] & 0xC0) == 0x80) end--;
    std::string t;
    for (size_t i = 0; i < end; i++) {
        const bool high = uint8_t(s[i]) == 0xC2 && i + 1 < end && uint8_t(s[i + 1]) < 0xA0;
        t += high || s[i] == '\t' || control(s[i]) ? '?' : s[i], i += high;
    }
    return end < s.size() ? t + "..." : t;
}
static void trim(Flaws& out) {
    if (out.size() <= MostFlaws) return;
    const size_t more = out.size() - MostFlaws;
    out.resize(MostFlaws), out.push_back({"", "", "e mais " + std::to_string(more)});
}
static std::string joined(const auto& all, auto&& name) { std::string t; for (const auto& each : all) t += (t.empty() ? "" : ", ") + name(each); return t; }

// ---- a conta com os pontos ----
int luma(Rgb c) { return (54 * c.r + 183 * c.g + 19 * c.b + 128) >> 8; }

Rgb retone(Rgb point, int base, Rgb to) {
    const int light = luma(point);
    const auto channel = [&](int c) {
        if (light <= base) return uint8_t(base ? (c * light + base / 2) / base : c);          // da cor pedida para o preto
        return uint8_t(c + ((255 - c) * (light - base) + (255 - base) / 2) / (255 - base));   // da cor pedida para o branco
    };
    return {channel(to.r), channel(to.g), channel(to.b)};
}

void blend_over(uint8_t* under, const uint8_t* over, int opacity) {
    const int a = (over[3] * opacity + 127) / 255;          // quanto o de cima cobre, de 0 a 255
    const int rest = under[3] * (255 - a);                  // o que sobra do de baixo, e o alfa do resultado: os dois vezes 255
    const int whole = a * 255 + rest;
    for (int c = 0; c < 3; c++) under[c] = whole ? uint8_t((over[c] * a * 255 + under[c] * rest + whole / 2) / whole) : 0;
    under[3] = uint8_t((whole + 127) / 255);
}

namespace {
struct Tone { int base; Rgb to; };
using Mask = std::vector<uint8_t>;                          // um por ponto do quadro: 1 onde a parte é opaca
}

static int solid_alpha(const PaintLayer& l, const uint8_t* point) { return (point[3] * l.opacity + 127) / 255 >= character_solid; }

// Põe uma camada por cima de um quadro de `w` × `h` pontos que começa em `to`, numa imagem com `stride` bytes por linha. O que sai do quadro é cortado.
static void lay(uint8_t* to, size_t stride, int w, int h, const PaintLayer& l, bool mirrored, const Tone* tone = nullptr) {
    const Pixels& p = l.image;
    for (int y = std::max(0, -l.y); y < p.height && l.y + y < h; y++)
        for (int x = 0; x < p.width; x++) {
            const int cx = mirrored ? w - 1 - (l.x + x) : l.x + x;
            const uint8_t* s = &p.data[(size_t(y) * size_t(p.width) + size_t(x)) * 4];
            if (cx < 0 || cx >= w || !s[3]) continue;
            uint8_t point[4] = {s[0], s[1], s[2], s[3]};
            if (tone) { const Rgb c = retone({s[0], s[1], s[2]}, tone->base, tone->to); point[0] = c.r, point[1] = c.g, point[2] = c.b; }
            blend_over(to + size_t(l.y + y) * stride + size_t(cx) * 4, point, l.opacity);
        }
}
static bool flipped(const PartSet& s, const PartOption& o, int cel) { return o.mirrored && cel / s.frames == Right; }

// Onde a opção é opaca num quadro, com as camadas dele já juntadas.
static Mask solid(const PartSet& s, const PartOption& o, int cel) {
    const size_t points = size_t(s.width) * size_t(s.height);
    std::vector<uint8_t> cell(points * 4);
    for (const int i : o.cels[size_t(cel)]) lay(cell.data(), size_t(s.width) * 4, s.width, s.height, s.layers[size_t(i)], flipped(s, o, cel));
    Mask m(points);
    for (size_t i = 0; i < points; i++) m[i] = cell[i * 4 + 3] >= character_solid;
    return m;
}
// Quantos pontos opacos das camadas de um quadro ficam fora dele.
static int outside(const PartSet& s, const PartOption& o, int cel) {
    int count = 0;
    for (const int i : o.cels[size_t(cel)]) {
        const PaintLayer& l = s.layers[size_t(i)];
        for (int y = 0; y < l.image.height; y++)
            for (int x = 0; x < l.image.width; x++)
                count += (l.x + x < 0 || l.x + x >= s.width || l.y + y < 0 || l.y + y >= s.height) && solid_alpha(l, &l.image.data[(size_t(y) * size_t(l.image.width) + size_t(x)) * 4]);
    }
    return count;
}
// A cor que mais aparece nos pontos opacos da opção: é a cor de base, a que a receita leva para outra. No empate, a de menor número.
static int base_of(const PartSet& s, const PartOption& o) {
    std::vector<uint32_t> colors;
    for (int cel = 0; cel < 4 * s.frames; cel++) {
        if (flipped(s, o, cel)) continue;                   // a espelhada repete as mesmas camadas
        for (const int i : o.cels[size_t(cel)]) {
            const PaintLayer& l = s.layers[size_t(i)];
            for (size_t k = 0; k + 3 < l.image.data.size(); k += 4) if (solid_alpha(l, &l.image.data[k])) colors.push_back(uint32_t(l.image.data[k]) << 16 | uint32_t(l.image.data[k + 1]) << 8 | l.image.data[k + 2]);
        }
    }
    std::sort(colors.begin(), colors.end());
    uint32_t most = 0;
    for (size_t from = 0, best = 0, to = 0; from < colors.size(); from = to) {
        for (to = from; to < colors.size() && colors[to] == colors[from];) to++;
        if (to - from > best) best = to - from, most = colors[from];
    }
    return luma({uint8_t(most >> 16), uint8_t(most >> 8), uint8_t(most)});
}

// ---- o arquivo de pintura, pela convenção ----
const PartOption* CharacterPart::find(std::string_view option) const {
    const auto i = std::find_if(options.begin(), options.end(), [&](const PartOption& o) { return o.name == option; });
    return i == options.end() ? nullptr : &*i;
}
const CharacterPart* PartSet::find(std::string_view part) const {
    const auto i = std::find_if(parts.begin(), parts.end(), [&](const CharacterPart& p) { return p.name == part; });
    return i == parts.end() ? nullptr : &*i;
}
static std::string field_of(const PartSet& s, const PartOption& o, int cel) { return o.name + "/" + facing_names[size_t(cel / s.frames)] + "/" + std::to_string(cel % s.frames + 1); }

std::optional<PartSet> read_parts(Layered file, Flaws& out) {
    out.clear();
    PartSet s;
    s.width = file.width, s.height = file.height, s.layers = std::move(file.layers);
    const auto wrong = [&](std::string piece, std::string field, std::string what) { out.push_back({std::move(piece), std::move(field), std::move(what)}); };
    const auto refused = [&] { trim(out); return std::nullopt; };
    if (s.width < 1 || s.height < 1 || s.width > character_side || s.height > character_side)
        wrong("", "", "a imagem tem " + std::to_string(s.width) + " x " + std::to_string(s.height) + " pontos, e um quadro tem de 1 a " + std::to_string(character_side) + " de lado: a imagem do arquivo é um quadro só, e não a folha inteira");

    // Primeiro os nomes, camada por camada. Enquanto não se sabe quantos quadros há, cada direção guarda lugar para o maior número deles.
    bool crowded = false;
    for (size_t i = 0; i < s.layers.size(); i++) {
        const PaintLayer& l = s.layers[i];
        std::vector<std::string_view> names;                // parte, opção, direção e quadro; o que vier depois é de dentro do quadro, e é juntado
        for (std::string_view left = l.name; names.size() < 4;) {
            const size_t cut = left.find('/');
            names.push_back(left.substr(0, cut));
            if (cut == left.npos) break;
            left.remove_prefix(cut + 1);
        }
        if (names.size() < 4) { s.ignored++; continue; }
        const bool mark = names[1].starts_with('@');
        const std::string_view option = names[1].substr(mark);
        const auto facing = std::find(facing_names.begin(), facing_names.end(), names[2]) - facing_names.begin();
        int frame = 0;
        const bool numbered = std::all_of(names[3].begin(), names[3].end(), digit) && std::from_chars(names[3].data(), names[3].data() + names[3].size(), frame).ec == std::errc() && frame >= 1 && frame <= character_frames;
        if (!is_id(names[0]) || !is_id(option)) { wrong(shown(l.name), "", std::string("o nome da parte e o da opção ") + Named + "; a âncora é @ e o nome da parte que segura, como @corpo"); continue; }
        if (facing == 4) { wrong(shown(l.name), "", "a direção é baixo, esquerda, direita ou cima, e veio \"" + shown(names[2]) + "\""); continue; }
        if (!numbered) { wrong(shown(l.name), "", "o quadro é um número de 1 a " + std::to_string(character_frames) + ", e veio \"" + shown(names[3]) + "\""); continue; }
        if (!l.blend.empty()) { wrong(shown(l.name), "", "usa a mistura " + shown(l.blend) + ", e só a normal é montada: troque a mistura da camada"); continue; }
        auto part = std::find_if(s.parts.begin(), s.parts.end(), [&](const CharacterPart& p) { return p.name == names[0]; });
        if (part == s.parts.end()) {
            if (s.parts.size() == character_parts) { if (!crowded) wrong(shown(l.name), "", "o arquivo tem mais de " + std::to_string(character_parts) + " partes"); crowded = true; continue; }
            part = s.parts.insert(s.parts.end(), CharacterPart{.name = std::string(names[0])});
        }
        PartOption* o = &part->anchor;
        if (mark) {
            if (!part->holder.empty() && part->holder != option) { wrong(shown(l.name), "", "a parte já se prende a " + part->holder + ": é uma âncora só por parte"); continue; }
            part->holder = option, o->name = names[1];
        } else {
            auto known = std::find_if(part->options.begin(), part->options.end(), [&](const PartOption& each) { return each.name == option; });
            if (known == part->options.end()) {
                if (part->options.size() == character_options) { if (!crowded) wrong(shown(l.name), "", "a parte tem mais de " + std::to_string(character_options) + " opções"); crowded = true; continue; }
                known = part->options.insert(part->options.end(), PartOption{.name = std::string(option)});
            }
            o = &*known;
        }
        o->cels.resize(size_t(4 * character_frames));
        o->cels[size_t(facing) * character_frames + size_t(frame - 1)].push_back(int(i));
        s.frames = std::max(s.frames, frame);
    }
    if (out.empty() && s.parts.empty()) wrong("", "", "nenhuma camada segue a convenção: o nome, com os grupos, é parte/opcao/direcao/quadro, como cabelo/curto/baixo/1");
    if (!out.empty()) return refused();

    // Depois o que falta. Toda opção, e a âncora, traz todos os quadros de baixo, esquerda e cima; a direita que não vem é a esquerda espelhada.
    const auto every = [](CharacterPart& p, auto&& visit) { for (PartOption& o : p.options) visit(o); if (!p.holder.empty()) visit(p.anchor); };
    for (CharacterPart& p : s.parts) {
        if (p.options.empty()) wrong(p.name, "", "só tem a âncora: falta ao menos uma opção, como " + p.name + "/comum/baixo/1");
        every(p, [&](PartOption& o) {
            for (int facing = 0; facing < 4; facing++) {
                const auto cel = [&](int frame) -> const std::vector<int>& { return o.cels[size_t(facing) * character_frames + size_t(frame)]; };
                int have = 0, missing = -1;
                for (int frame = s.frames; frame--;) { if (cel(frame).empty()) missing = frame; else have++; }
                if (!have && facing == Right) o.mirrored = true;
                else if (!have) wrong(p.name, o.name, std::string("falta a direção ") + facing_names[facing] + ": só a direita pode faltar, e então é a esquerda espelhada");
                else if (missing >= 0) wrong(p.name, o.name + "/" + facing_names[facing], "falta o quadro " + std::to_string(missing + 1) + ": o arquivo tem " + std::to_string(s.frames) + " por direção, e toda opção traz todos");
            }
        });
        if (p.holder == p.name) wrong(p.name, p.anchor.name, "a parte não se prende a ela mesma");
        else if (!p.holder.empty() && !s.find(p.holder)) wrong(p.name, p.anchor.name, "se prende a " + p.holder + ", que não é parte do arquivo");
    }
    if (out.empty()) for (const CharacterPart& p : s.parts) {        // de quem segura em quem segura, chega-se a uma parte que ninguém segura
        const CharacterPart* up = &p;
        for (size_t steps = 0; up && !up->holder.empty() && steps <= s.parts.size(); steps++) up = s.find(up->holder);
        if (up && !up->holder.empty()) { wrong(p.name, p.anchor.name, "as partes se prendem em roda: uma delas, como o corpo, não se prende a ninguém"); break; }
    }
    if (!out.empty()) return refused();

    // Agora cada direção fica só com os quadros que há, e a âncora vira a caixa do encaixe de cada quadro.
    for (CharacterPart& p : s.parts) every(p, [&](PartOption& o) {
        std::vector<std::vector<int>> cels(size_t(4 * s.frames));
        for (int facing = 0; facing < 4; facing++)
            for (int frame = 0; frame < s.frames; frame++) cels[size_t(facing * s.frames + frame)] = o.cels[size_t((o.mirrored && facing == Right ? Left : facing) * character_frames + frame)];
        o.cels = std::move(cels);
    });
    for (CharacterPart& p : s.parts) {
        if (p.holder.empty()) continue;
        for (int cel = 0; cel < 4 * s.frames; cel++) {
            const Mask marked = solid(s, p.anchor, cel);
            int x0 = s.width, y0 = s.height, x1 = -1, y1 = -1;
            for (int y = 0; y < s.height; y++) for (int x = 0; x < s.width; x++) if (marked[size_t(y * s.width + x)]) x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y);
            const Joint box = x1 < 0 ? Joint{} : Joint{x0, y0, x1 - x0 + 1, y1 - y0 + 1}, first = cel % s.frames ? p.joints[size_t(cel - cel % s.frames)] : box;
            p.joints.push_back(box);
            const std::string field = field_of(s, p.anchor, cel);
            if (outside(s, p.anchor, cel)) wrong(p.name, field, "a âncora sai do quadro: marque o encaixe dentro dele");
            else if (!box.w) wrong(p.name, field, "a âncora está vazia: pinte nela os pontos do encaixe");
            else if (first.w && (box.w != first.w || box.h != first.h))
                wrong(p.name, field, "a âncora muda de tamanho: tem " + std::to_string(first.w) + " x " + std::to_string(first.h) + " pontos no quadro 1 e " + std::to_string(box.w) + " x " + std::to_string(box.h) + " aqui; copie a do quadro 1 e só mude o lugar");
        }
    }
    if (!out.empty()) return refused();
    return s;
}

std::optional<PartSet> load_parts(const std::string& path, Flaws& out) {
    std::string why;
    Layered file = load_layers(path, why);
    if (file.width) return read_parts(std::move(file), out);
    out = {{"", "", "não abriu " + path + ": " + why}};
    return std::nullopt;
}

// ---- as partes não se soltam ----
namespace {
struct Checker {
    const PartSet& s;
    Flaws out;
    std::set<std::tuple<std::string, std::string, std::string>> said;  // o mesmo defeito aparece uma vez só, mesmo conferido contra várias opções
    std::map<std::pair<const PartOption*, int>, Mask> kept;

    void wrong(const CharacterPart& p, const PartOption& o, int cel, std::string what) {
        std::string field = field_of(s, o, cel);
        if (said.emplace(p.name, field, what).second) out.push_back({p.name, std::move(field), std::move(what)});
    }
    const Mask& mask(const PartOption& o, int cel) {
        const auto [at, fresh] = kept.try_emplace({&o, cel});
        if (fresh) at->second = solid(s, o, cel);
        return at->second;
    }
    bool at(const Mask& m, int x, int y) const { return x >= 0 && y >= 0 && x < s.width && y < s.height && m[size_t(y * s.width + x)]; }
    bool touching(const Mask& a, const Mask& b) const {     // um ponto de `a` em cima ou ao lado, também na diagonal, de um de `b`
        for (int y = 0; y < s.height; y++) for (int x = 0; x < s.width; x++) {
            if (!a[size_t(y * s.width + x)]) continue;
            for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) if (at(b, x + dx, y + dy)) return true;
        }
        return false;
    }
    bool any(const Mask& m, Joint b) const { for (int y = 0; y < b.h; y++) for (int x = 0; x < b.w; x++) if (at(m, b.x + x, b.y + y)) return true; return false; }
    // O que há de `a` na caixa `in` é o que havia de `b` na caixa `was`? As duas caixas têm o mesmo tamanho; `dx` e `dy` deslocam a primeira.
    bool same(const Mask& a, Joint in, const Mask& b, Joint was, int dx = 0, int dy = 0) const {
        for (int y = 0; y < in.h; y++) for (int x = 0; x < in.w; x++) if (at(a, in.x + x + dx, in.y + y + dy) != at(b, was.x + x, was.y + y)) return false;
        return true;
    }

    void border(const CharacterPart& p, const PartOption& o) {
        for (int cel = 0; cel < 4 * s.frames; cel++)
            if (const int cut = outside(s, o, cel)) wrong(p, o, cel, "sai do quadro: a borda corta " + std::to_string(cut) + (cut == 1 ? " ponto" : " pontos") + " dela");
    }
    // A parte `p`, com a opção `o`, em quem a segura: `h`, com a opção `ho`. Um motivo por quadro, o primeiro que aparecer.
    void held(const CharacterPart& p, const PartOption& o, const CharacterPart& h, const PartOption& ho) {
        for (int cel = 0; cel < 4 * s.frames; cel++) {
            if (outside(s, o, cel)) continue;               // já foi dito, em `border`
            const int first = cel - cel % s.frames;
            const Mask &mine = mask(o, cel), &theirs = mask(ho, cel);
            const Joint now = p.joints[size_t(cel)], was = p.joints[size_t(first)];
            const std::string whose = h.name + " (opção " + ho.name + ")";
            if (!touching(mine, theirs)) wrong(p, o, cel, "solta: nenhum ponto dela encosta em " + whose);
            else if (!any(mine, now)) wrong(p, o, cel, "a âncora " + p.anchor.name + " não pega nenhum ponto dela: o encaixe é onde as duas partes se encontram");
            else if (!same(mine, now, mask(o, first), was)) {
                // Se quem a segura mudou igual, as duas andaram juntas e foi a âncora que ficou para trás.
                const Shift moved = shift(mine, now, mask(o, first), was);
                if (moved.far && !same(theirs, now, mask(ho, first), was) && same(theirs, now, mask(ho, first), was, moved.x, moved.y))
                    wrong(p, o, cel, "a âncora " + p.anchor.name + " ficou para trás: as duas partes estão " + moved.say() + " em relação a ela; mova a âncora junto");
                else wrong(p, o, cel, "deslocada em relação a " + h.name + ": " + (moved.far ? moved.say() : "no encaixe, não está como no quadro 1"));
            }
            else if (!any(theirs, now)) wrong(p, o, cel, "a âncora " + p.anchor.name + " não pega nenhum ponto de " + whose + ": o encaixe é onde as duas partes se encontram");
            else if (!same(theirs, now, mask(ho, first), was)) wrong(p, o, cel, "o encaixe mudou: nele, " + whose + " não está como no quadro 1; a âncora não o acompanhou, ou ele muda de forma ali");
        }
    }
    // Para que lado a parte foi, se um deslocamento pequeno explica a diferença; o menor que explicar. Sem explicação, `far` é zero.
    struct Shift {
        int far = 0, x = 0, y = 0;
        std::string say() const {
            const auto side = [](int d, const char* more, const char* less) { return d ? std::to_string(std::abs(d)) + (std::abs(d) == 1 ? " ponto para " : " pontos para ") + (d > 0 ? more : less) : std::string(); };
            return side(x, "a direita", "a esquerda") + (x && y ? " e " : "") + side(y, "baixo", "cima");
        }
    };
    Shift shift(const Mask& mine, Joint now, const Mask& first, Joint was) const {
        Shift best;
        for (int dy = -Reach; dy <= Reach; dy++) for (int dx = -Reach; dx <= Reach; dx++) {
            const int far = std::abs(dx) + std::abs(dy);
            if (far && (!best.far || far < best.far) && same(mine, now, first, was, dx, dy)) best = {far, dx, dy};
        }
        return best;
    }
};
}  // namespace

Flaws loose_parts(const PartSet& s, const std::map<std::string, std::string>& chosen) {
    Checker c{s};
    const auto picked = [&](const CharacterPart& p) { const auto i = chosen.find(p.name); return i == chosen.end() ? nullptr : p.find(i->second); };
    for (const CharacterPart& p : s.parts) if (const PartOption* o = picked(p)) c.border(p, *o);
    for (const CharacterPart& p : s.parts) {
        const CharacterPart* h = p.holder.empty() ? nullptr : s.find(p.holder);
        const PartOption *o = picked(p), *ho = h ? picked(*h) : nullptr;
        if (o && ho) c.held(p, *o, *h, *ho);
    }
    trim(c.out);
    return c.out;
}

Flaws loose_parts(const PartSet& s) {
    Checker c{s};
    for (const CharacterPart& p : s.parts) for (const PartOption& o : p.options) c.border(p, o);
    for (const CharacterPart& p : s.parts) if (const CharacterPart* h = p.holder.empty() ? nullptr : s.find(p.holder)) for (const PartOption& o : p.options) for (const PartOption& ho : h->options) c.held(p, o, *h, ho);
    trim(c.out);
    return c.out;
}

// ---- montar ----
std::optional<CharacterSheet> build_character(const PartSet& s, const CharacterRecipe& r, Flaws& out) {
    out.clear();
    const auto wrong = [&](std::string piece, std::string field, std::string what) { out.push_back({std::move(piece), std::move(field), std::move(what)}); };
    if (r.options.empty()) wrong("partes", "", "a receita não escolhe nenhuma parte: o arquivo tem " + joined(s.parts, [](const CharacterPart& p) { return p.name; }));
    for (const auto& [part, option] : r.options) {
        const CharacterPart* p = s.find(part);
        if (!p) wrong("partes", part, "o arquivo não tem esta parte: ele tem " + joined(s.parts, [](const CharacterPart& each) { return each.name; }));
        else if (!p->find(option)) wrong("partes", part, "a parte não tem a opção \"" + shown(option) + "\": ela tem " + joined(p->options, [](const PartOption& o) { return o.name; }));
        else if (!p->holder.empty() && !r.options.contains(p->holder)) wrong("partes", part, "se prende a " + p->holder + ", que a receita não traz: escolha uma opção de " + p->holder + ", ou tire esta parte");
    }
    for (const auto& [part, color] : r.colors) if (!r.options.contains(part)) wrong("cores", part, "a receita não escolhe esta parte: tire a cor, ou ponha a parte em [partes]");
    for (const int step : r.steps.value_or(std::vector<int>{})) if (step < 1 || step > s.frames) wrong("personagem", "anda.passo", "o arquivo tem " + std::to_string(s.frames) + (s.frames == 1 ? " quadro" : " quadros") + " por direção, contados do 1: não há o " + std::to_string(step));
    if (!(r.walk_seconds > 0) || !std::isfinite(r.walk_seconds)) wrong("personagem", "anda.tempo", "é o tempo de cada quadro, em segundos, e maior que zero");
    if (out.empty()) out = loose_parts(s, r.options);
    if (!out.empty()) return std::nullopt;

    // Para cada direção e cada quadro, as camadas das opções escolhidas, na ordem em que estão no arquivo.
    struct Drawn { int layer; bool mirrored; const Tone* tone; };
    std::map<std::string, Tone> tones;
    for (const auto& [part, color] : r.colors) tones[part] = {base_of(s, *s.find(part)->find(r.options.at(part))), color};
    CharacterSheet sheet;
    const int n = s.frames;
    sheet.image = {s.width * n, s.height * 4, 4, std::vector<uint8_t>(size_t(s.width) * size_t(n) * size_t(s.height) * 16)};
    const size_t stride = size_t(sheet.image.width) * 4;
    std::vector<Drawn> stack;
    for (int cel = 0; cel < 4 * n; cel++) {
        stack.clear();
        for (const auto& [part, option] : r.options) {
            const PartOption& o = *s.find(part)->find(option);
            const auto tone = tones.find(part);
            for (const int i : o.cels[size_t(cel)]) stack.push_back({i, flipped(s, o, cel), tone == tones.end() ? nullptr : &tone->second});
        }
        std::sort(stack.begin(), stack.end(), [](const Drawn& a, const Drawn& b) { return a.layer < b.layer; });
        uint8_t* corner = sheet.image.data.data() + size_t(cel / n) * size_t(s.height) * stride + size_t(cel % n) * size_t(s.width) * 4;
        for (const Drawn& d : stack) lay(corner, stride, s.width, s.height, s.layers[size_t(d.layer)], d.mirrored, d.tone);
    }

    // Parado é o primeiro quadro; andando, todos, na ordem.
    FrameSheet& f = sheet.frames;
    f.heading = "# Folha montada pelo programa `personagem`: para mudar, mude a receita.\n";
    f.grid = {.columns = n, .w = s.width, .h = s.height};
    std::vector<int> cells(size_t(n), 0);
    for (int facing = 0; facing < 4; facing++) {
        for (int frame = 0; frame < n; frame++) cells[size_t(frame)] = facing * n + frame;
        f.add(std::string("para-") + facing_names[size_t(facing)], {facing * n}, 1);
        FrameClip& walk = f.add(std::string("anda-") + facing_names[size_t(facing)], cells, r.walk_seconds);
        for (int frame = 0; frame < n; frame++)
            if (r.steps ? std::find(r.steps->begin(), r.steps->end(), frame + 1) != r.steps->end() : frame % 2 == 1) walk.frames[size_t(frame)].cue = "passo";
    }
    return sheet;
}

bool save_character(CharacterSheet sheet, const std::string& png, Flaws& out) {
    out.clear();
    std::filesystem::path beside(png);
    if (beside.extension() != ".png") { out.push_back({"", "", "a folha é gravada em PNG: o nome dela acaba em .png, e veio " + png}); return false; }
    sheet.frames.image = beside.filename().string();
    if (!(out = frame_flaws(sheet.frames)).empty()) return false;  // antes do PNG: a folha recusada não deixa nada gravado
    const std::vector<uint8_t> bytes = encode_png(sheet.image.data.data(), sheet.image.width, sheet.image.height, sheet.image.channels);
    if (bytes.empty() || !save_file(png, bytes.data(), bytes.size())) { out.push_back({"", "", "não consegui gravar " + png}); return false; }
    return save_frames(sheet.frames, beside.replace_extension(".quadros.toml").string(), out);
}

// ---- a receita ----
std::optional<CharacterRecipe> read_recipe(std::string_view text, Flaws& out) {
    out.clear();
    struct Field { Value value; int line; };
    struct Table { int line = 0; std::map<std::string, Field, std::less<>> fields; };
    std::map<std::string, Table, std::less<>> tables;
    Table* table = nullptr;
    bool headed = false;                                    // já veio uma linha [...], mesmo que recusada
    std::string id;                                         // o trecho em que estamos
    int n = 0;
    const auto wrong = [&](std::string_view field, std::string what) { out.push_back({id, shown(field), std::move(what), n}); };
    if (text.starts_with("\xEF\xBB\xBF")) { out.push_back({"", "", "o arquivo começa com uma marca invisível, a BOM: grave em UTF-8 sem ela", 1}); return std::nullopt; }
    Reader r{text};
    while (r.next()) {
        const std::string_view line = r.s;
        n = r.line, r.why.clear();
        r.space();
        if (!utf8(line)) { wrong("", "a linha não é UTF-8"); continue; }
        if (r.s.empty() || r.s[0] == '#') continue;         // a receita é escrita à mão e o programa não a regrava: o comentário não se perde
        if (r.s.starts_with("<<<<<<<") || r.s.starts_with("=======") || r.s.starts_with(">>>>>>>")) { wrong("", "sobrou aqui uma briga do git: escolha um dos lados"); continue; }
        if (r.take('[')) {
            const std::string name(r.s.substr(0, r.s.find(']')));
            r.s.remove_prefix(name.size());
            const bool closed = r.take(']');
            r.space(), table = nullptr, headed = true, id = name;
            if (!closed || !(r.s.empty() || r.s[0] == '#') || (name != "personagem" && name != "partes" && name != "cores")) { id.clear(), wrong("", "a linha é [personagem], [partes] ou [cores]"); continue; }
            if (const auto was = tables.find(name); was != tables.end()) { wrong("", "já está na linha " + std::to_string(was->second.line) + ": junte as duas"); continue; }
            table = &tables[name], table->line = n;
            continue;
        }
        const size_t stop = std::min(r.s.find_first_of(" \t="), r.s.size());
        const std::string field(r.s.substr(0, stop));
        r.s.remove_prefix(stop), r.space();
        if (!r.take('=')) { wrong("", "não entendi a linha: ela é [personagem], [partes], [cores] ou campo = valor"); continue; }
        if (!headed) { wrong(field, "antes dos campos vem a linha [personagem]"); continue; }
        r.space();
        const auto value = r.value();
        r.space();
        if (!value) { wrong(field, r.why == Lost ? "dentro da lista não vai comentário: ponha numa linha só dele" : r.why); continue; }
        if (!r.s.empty() && r.s[0] != '#') { wrong(field, "sobrou algo depois do valor"); continue; }
        if (!table) continue;                               // o trecho já foi recusado
        if (const auto [was, fresh] = table->fields.emplace(field, Field{*value, n}); !fresh) wrong(field, "o campo já está na linha " + std::to_string(was->second.line));
    }

    // Primeiro os defeitos de escrita, todos juntos; sem eles, os de conteúdo.
    CharacterRecipe recipe;
    const bool written = out.empty();
    const auto top = tables.find("personagem");
    const Field* format = top == tables.end() ? nullptr : top->second.fields.contains("formato") ? &top->second.fields.at("formato") : nullptr;
    const double* version = format ? format->value.as<double>() : nullptr;
    id = top == tables.end() ? "" : "personagem", n = format ? format->line : top == tables.end() ? 0 : top->second.line;
    if (top == tables.end()) wrong("", "falta a linha [personagem], com formato = " + std::to_string(Format));
    else if (!version || *version != Format) {
        const bool newer = version && *version > Format && *version == std::floor(*version);
        if (newer) out.clear();                             // o resto pode ser novidade, e não defeito
        wrong("formato", newer ? "foi escrita para um Ateliê mais novo do que este, que lê até o formato " + std::to_string(Format) : "falta formato = " + std::to_string(Format));
    } else if (written) {
        bool filed = false;
        for (const auto& [field, entry] : top->second.fields) {
            n = entry.line;
            const Value& v = entry.value;
            if (field == "formato") continue;
            if (field == "arquivo") {
                const auto* t = v.as<std::string>();
                if (t && inside(*t)) recipe.file = *t, filed = true;
                else wrong(field, "é o arquivo de pintura, a partir da pasta da receita e sem sair dela, como \"boneco.ora\"");
            } else if (field == "anda.tempo") {
                if (const double* seconds = v.as<double>(); seconds && *seconds > 0 && *seconds <= 10) recipe.walk_seconds = float(*seconds);
                else wrong(field, "é o tempo de cada quadro de quem anda, em segundos: maior que zero, até 10");
            } else if (field == "anda.passo") {
                const auto* list = v.as<Value::Numbers>();
                std::vector<int> steps;
                for (const double step : list ? *list : Value::Numbers{-1}) if (step == std::floor(step) && step >= 1 && step <= character_frames && std::find(steps.begin(), steps.end(), int(step)) == steps.end()) steps.push_back(int(step));
                if (list && steps.size() == list->size()) recipe.steps = std::move(steps);
                else wrong(field, "é a lista dos quadros em que o pé bate no chão, contados do 1 e sem repetir, como [2, 4]; vazia, ninguém avisa");
            } else wrong(field, "o trecho [personagem] tem formato, arquivo, anda.tempo e anda.passo");
        }
        n = top->second.line;
        if (!filed && !top->second.fields.contains("arquivo")) wrong("arquivo", "falta arquivo: o arquivo de pintura com as partes, como arquivo = \"boneco.ora\"");
        const auto chosen = tables.find("partes");
        id = "partes", n = chosen == tables.end() ? 0 : chosen->second.line;
        if (chosen == tables.end() || chosen->second.fields.empty()) wrong("", "falta o trecho [partes], com a opção de cada parte, como cabelo = \"curto\"");
        else for (const auto& [field, entry] : chosen->second.fields) {
            n = entry.line;
            const auto* t = entry.value.as<std::string>();
            if (!is_id(field)) wrong(field, std::string("o nome da parte ") + Named);
            else if (t && is_id(*t)) recipe.options[field] = *t;
            else wrong(field, std::string("é o nome da opção, entre aspas, como \"curto\"; ele ") + Named);
        }
        id = "cores";
        if (const auto tinted = tables.find("cores"); tinted != tables.end()) for (const auto& [field, entry] : tinted->second.fields) {
            n = entry.line;
            const auto* t = entry.value.as<std::string>();
            uint32_t color = 0;
            if (!is_id(field)) wrong(field, std::string("o nome da parte ") + Named);
            else if (t && t->size() == 7 && (*t)[0] == '#' && std::from_chars(t->data() + 1, t->data() + 7, color, 16).ptr == t->data() + 7) recipe.colors[field] = {uint8_t(color >> 16), uint8_t(color >> 8), uint8_t(color)};
            else wrong(field, "é a cor para onde a parte vai, como \"#6b3f1d\": # e seis algarismos de 0 a f");
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const Flaw& a, const Flaw& b) { return a.line < b.line; });
    if (out.empty()) return recipe;
    trim(out);
    return std::nullopt;
}

std::optional<CharacterRecipe> load_recipe(const std::string& path, Flaws& out) {
    const std::vector<uint8_t> bytes = load_file(path);
    if (!bytes.empty()) return read_recipe({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, out);
    out = {{"", "", "não consegui ler " + path + ", ou está vazio"}};
    return std::nullopt;
}
}  // namespace atelie
