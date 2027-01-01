// SPDX-License-Identifier: MIT
// Personagem 2D por partes, só com números e pontos de imagem, sem placa de vídeo: a mistura e a troca de cor conferidas ponto a ponto contra a
// conta feita à mão; a folha igual bit a bit em duas voltas; todas as combinações do boneco sem parte solta, conferidas também por uma conta que
// não é a do módulo; e cada estrago feito por regra no arquivo de pintura recusado com o motivo certo, a parte, a opção, a direção e o quadro.
// O arquivo de pintura é o boneco de exemplos/personagens, feito por código.
// Uso: characters <pasta onde gravar>            roda os testes
//      characters --medir                        só mede o tempo de montar folhas de vários tamanhos, para o guia
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>

#include "atelie/character.h"
#include "atelie/frames_file.h"
#include "doll.h"

using namespace atelie;
using Layers = std::vector<DollLayer>;
using Point = std::array<int, 4>;
static int errors = 0, done = 0, spoiled_files = 0, spoiled_recipes = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static double now_ms() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

static std::string said(const Flaws& flaws) { std::string t; for (const Flaw& f : flaws) t += (t.empty() ? "" : " | ") + f.say(); return t; }
static std::optional<PartSet> parts_of(const Layers& layers, Flaws& flaws, int side = DollSide, int tall = 0) {
    const std::vector<uint8_t> ora = pack_ora(side, tall ? tall : side, layers);
    std::string why;
    Layered file = decode_layers(ora.data(), ora.size(), why);
    if (file.width) return read_parts(std::move(file), flaws);
    flaws = {{"", "", "não abriu: " + why}};
    return std::nullopt;
}
static CharacterRecipe recipe_of(int which) {
    Flaws flaws;
    const auto recipe = read_recipe(doll_recipe(which), flaws);
    check(recipe.has_value(), std::string("a receita de ") + DollNames[which] + " é lida: " + said(flaws));
    return recipe.value_or(CharacterRecipe{});
}
static Point point(const Pixels& image, int x, int y) { const uint8_t* p = &image.data[size_t(y * image.width + x) * 4]; return {p[0], p[1], p[2], p[3]}; }
static std::string text(const Point& p) { return std::to_string(p[0]) + " " + std::to_string(p[1]) + " " + std::to_string(p[2]) + " " + std::to_string(p[3]); }
static DollLayer& named(Layers& layers, const std::string& name) {
    for (DollLayer& l : layers) if (l.name == name) return l;
    check(false, "o boneco tem a camada " + name);
    return layers[0];
}
static bool begins(const std::string& s, const std::string& with) { return s.starts_with(with); }

// ---- a conta, ponto a ponto ----
static void numbers() {
    check(luma({0, 0, 0}) == 0 && luma({255, 255, 255}) == 255 && luma({255, 0, 0}) == 54 && luma({0, 255, 0}) == 182 && luma({0, 0, 255}) == 19 && luma({100, 100, 100}) == 100, "o claro e escuro de uma cor: (54 r + 183 g + 19 b + 128) / 256");
    // A cor de base tem claro 100 e vai para 200 100 50. O cinza 100 vira ela; o 50, a metade dela; o 131 anda 31 dos 155 que faltam para o branco:
    // 200 + 55 × 31 / 155 = 211, 100 + 155 × 31 / 155 = 131 e 50 + 205 × 31 / 155 = 91.
    const Rgb to{200, 100, 50};
    check(retone({100, 100, 100}, 100, to) == to, "o ponto com o claro da cor de base vira exatamente a cor pedida");
    check(retone({50, 50, 50}, 100, to) == Rgb{100, 50, 25} && retone({0, 0, 0}, 100, to) == Rgb{0, 0, 0}, "o mais escuro vai da cor pedida para o preto, na proporção");
    check(retone({131, 131, 131}, 100, to) == Rgb{211, 131, 91} && retone({255, 255, 255}, 100, to) == Rgb{255, 255, 255}, "o mais claro vai da cor pedida para o branco, na proporção");
    check(retone({0, 0, 0}, 0, to) == to && retone({255, 255, 255}, 255, to) == to && retone({9, 9, 9}, 0, to) == Rgb{202, 105, 57}, "parte pintada toda de preto ou toda de branco também troca de cor, sem dividir por zero");

    // A mistura normal. Meio vermelho sobre meio azul: sobra do azul 128 × 127, o todo é 128 × 255 + 128 × 127 = 48896; o vermelho fica
    // 255 × 128 × 255 / 48896 = 170,2, o azul 255 × 128 × 127 / 48896 = 84,8 e o alfa 48896 / 255 = 191,7.
    const auto over = [](Point under, Point top, int opacity = 255) {
        uint8_t u[4] = {uint8_t(under[0]), uint8_t(under[1]), uint8_t(under[2]), uint8_t(under[3])}, o[4] = {uint8_t(top[0]), uint8_t(top[1]), uint8_t(top[2]), uint8_t(top[3])};
        blend_over(u, o, opacity);
        return Point{u[0], u[1], u[2], u[3]};
    };
    check(over({10, 20, 30, 255}, {200, 100, 50, 255}) == Point{200, 100, 50, 255}, "ponto opaco por cima tapa o de baixo");
    check(over({10, 20, 30, 77}, {200, 100, 50, 0}) == Point{10, 20, 30, 77} && over({0, 0, 0, 0}, {200, 100, 50, 0}) == Point{0, 0, 0, 0}, "ponto vazio por cima não muda nada, e vazio sobre vazio é vazio");
    check(over({0, 0, 0, 255}, {200, 100, 50, 128}) == Point{100, 50, 25, 255}, "meio transparente sobre opaco: 200 × 128 / 255 = 100,4");
    check(over({0, 0, 255, 128}, {255, 0, 0, 128}) == Point{170, 0, 85, 192}, "meio vermelho sobre meio azul: deu " + text(over({0, 0, 255, 128}, {255, 0, 0, 128})));
    check(over({0, 0, 0, 0}, {200, 100, 50, 255}, 128) == Point{200, 100, 50, 128}, "a opacidade da camada entra no alfa do ponto");
}

// Um arquivo pequeno, de 4 × 3 pontos e um quadro por direção, com tudo o que a montagem precisa acertar: a ordem das camadas, o ponto meio
// transparente, a opacidade da camada, o lugar dela, o pedaço que sai do quadro, duas camadas dentro do mesmo quadro e a direita espelhada.
static Layers small_file() {
    const auto layer = [](std::string name, int x, int y, int w, int h, std::vector<uint8_t> rgba, int opacity = 255) { DollLayer l{std::move(name), x, y, w, h, std::move(rgba)}; l.opacity = opacity; return l; };
    std::vector<uint8_t> blue;
    for (int i = 0; i < 12; i++) blue.insert(blue.end(), {0, 0, 255, 128});
    return {
        layer("rascunho", 0, 0, 1, 1, {1, 1, 1, 255}),                                                   // fora da convenção: não entra
        layer("a/x/baixo/1", 0, 0, 4, 3, blue),
        layer("a/x/esquerda/1", 0, 0, 1, 1, {9, 9, 9, 255}),
        layer("a/x/cima/1", -1, 2, 2, 1, {50, 60, 70, 100, 1, 2, 3, 255}),                               // o primeiro ponto, fraco, cai fora do quadro e é cortado
        layer("b/@a/baixo/1", 1, 1, 2, 1, {255, 0, 255, 255, 255, 0, 255, 255}),
        layer("b/@a/esquerda/1", 0, 0, 2, 1, {255, 0, 255, 255, 255, 0, 255, 255}),
        layer("b/@a/cima/1", 0, 2, 2, 1, {255, 0, 255, 255, 255, 0, 255, 255}),
        layer("b/y/baixo/1/sombra", 1, 1, 2, 1, {255, 0, 0, 128, 255, 0, 0, 128}),
        layer("b/y/baixo/1/linha", 2, 1, 1, 1, {200, 100, 50, 255}, 128),
        layer("b/y/esquerda/1", 1, 0, 1, 1, {7, 7, 7, 255}),
        layer("b/y/cima/1", 1, 2, 1, 1, {7, 7, 7, 255}),
    };
}
static void composed() {
    CharacterRecipe recipe;
    recipe.options = {{"a", "x"}, {"b", "y"}};
    Flaws flaws;
    const auto parts = parts_of(small_file(), flaws, 4, 3);
    const auto sheet = parts ? build_character(*parts, recipe, flaws) : std::nullopt;
    check(sheet.has_value(), "o arquivo pequeno monta: " + said(flaws));
    if (!sheet) return;
    check(parts->ignored == 1 && parts->frames == 1 && sheet->image.width == 4 && sheet->image.height == 12 && sheet->image.channels == 4, "um quadro de 4 × 3 por direção dá uma folha de 4 × 12, e o rascunho fica de fora");
    // A conta à mão, linha por linha da folha: baixo, esquerda, direita e cima. Em (2, 1) a linha, de opacidade 128, cai sobre o 170 0 85 192:
    // sobra 192 × 127 = 24384, o todo é 32640 + 24384 = 57024, e o vermelho fica (200 × 32640 + 170 × 24384) / 57024 = 187,2.
    const Point none{0, 0, 0, 0}, blue{0, 0, 255, 128}, a{9, 9, 9, 255}, b{7, 7, 7, 255};
    const Point want[12][4] = {{blue, blue, blue, blue}, {blue, {170, 0, 85, 192}, {187, 57, 65, 224}, blue}, {blue, blue, blue, blue},
                               {a, b, none, none}, {none, none, none, none}, {none, none, none, none},
                               {none, none, b, a}, {none, none, none, none}, {none, none, none, none},
                               {none, none, none, none}, {none, none, none, none}, {{1, 2, 3, 255}, b, none, none}};
    for (int y = 0; y < 12; y++) for (int x = 0; x < 4; x++)
        check(point(sheet->image, x, y) == want[y][x], "o ponto " + std::to_string(x) + ", " + std::to_string(y) + " da folha pequena é " + text(want[y][x]) + ": deu " + text(point(sheet->image, x, y)));

    // A ordem é a das camadas no arquivo: com a parte `a` por cima, é o azul que cobre o vermelho.
    Layers swapped = small_file();
    std::rotate(swapped.begin() + 1, swapped.begin() + 2, swapped.end());  // a/x/baixo/1 vai para cima de todas
    const auto other_parts = parts_of(swapped, flaws, 4, 3);
    const auto other = other_parts ? build_character(*other_parts, recipe, flaws) : std::nullopt;
    check(other && point(other->image, 1, 1) == Point{85, 0, 170, 192} && point(other->image, 2, 1) == Point{93, 29, 160, 224}, "trocada a ordem das camadas, troca quem fica por cima" + (other ? ": deu " + text(point(other->image, 1, 1)) + " e " + text(point(other->image, 2, 1)) : ": " + said(flaws)));
}

// ---- o boneco ----
// Quantos grupos de pontos opacos, ligados por lado ou por canto, há num quadro da folha. É a prova que não depende da conta do módulo: com todas
// as partes presas, o personagem é um grupo só.
static int islands(const Pixels& sheet, int cell_x, int cell_y, int side) {
    std::vector<int> seen(size_t(side * side), 0), stack;
    const auto solid = [&](int x, int y) { return x >= 0 && y >= 0 && x < side && y < side && point(sheet, cell_x + x, cell_y + y)[3] >= character_solid; };
    int count = 0;
    for (int start = 0; start < side * side; start++) {
        if (seen[size_t(start)] || !solid(start % side, start / side)) continue;
        count++, stack = {start}, seen[size_t(start)] = 1;
        while (!stack.empty()) {
            const int at = stack.back();
            stack.pop_back();
            for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
                const int x = at % side + dx, y = at / side + dy;
                if (solid(x, y) && !seen[size_t(y * side + x)]) seen[size_t(y * side + x)] = 1, stack.push_back(y * side + x);
            }
        }
    }
    return count;
}
static int most_islands(const Pixels& sheet) {
    int most = 0;
    for (int y = 0; y < sheet.height; y += DollSide) for (int x = 0; x < sheet.width; x += DollSide) most = std::max(most, islands(sheet, x, y, DollSide));
    return most;
}

static void doll(const std::string& folder) {
    Flaws flaws;
    const auto parts = parts_of(doll_layers(), flaws);
    check(parts.has_value(), "o boneco segue a convenção: " + said(flaws));
    if (!parts) return;
    std::string shape;
    for (const CharacterPart& p : parts->parts) {
        shape += p.name + (p.holder.empty() ? "" : "@" + p.holder) + ":";
        for (const PartOption& o : p.options) shape += " " + o.name + (o.mirrored ? "" : "!");
        shape += "; ";
    }
    check(shape == "corpo: magro largo; roupa@corpo: tunica colete; cabeca@corpo: redonda quadrada; cabelo@cabeca: curto longo moicano; ", "as partes, quem segura cada uma e as opções, na ordem das camadas, todas com a direita espelhada: " + shape);
    check(parts->width == 32 && parts->height == 32 && parts->frames == 4 && parts->ignored == 0 && parts->layers.size() == 144, "32 × 32, quatro quadros por direção e 144 camadas");
    check(parts->find("roupa")->joints.size() == 16 && parts->find("roupa")->joints[0] == Joint{9, 13, 14, 4} && parts->find("roupa")->joints[1] == Joint{9, 14, 14, 4} && parts->find("roupa")->joints[2 * 4] == Joint{9, 13, 14, 4},
          "a âncora vira a caixa do encaixe de cada quadro, e desce com o corpo no segundo; espelhada, fica no mesmo lugar");
    check(loose_parts(*parts).empty(), "nenhuma opção se solta de nenhuma outra: " + said(loose_parts(*parts)));

    // Dois personagens do mesmo arquivo, e a mesma receita duas vezes.
    const CharacterRecipe red = recipe_of(0), guard = recipe_of(1);
    const auto first = build_character(*parts, red, flaws), again = build_character(*parts, red, flaws), second = build_character(*parts, guard, flaws);
    check(first && again && second, "as duas receitas montam: " + said(flaws));
    if (!first || !again || !second) return;
    check(first->image.width == 128 && first->image.height == 128 && first->image.data.size() == 128 * 128 * 4, "quatro quadros de 32 pontos em quatro direções: uma folha de 128 × 128");
    check(first->image.data == again->image.data && write_frames(first->frames) == write_frames(again->frames), "a mesma receita dá a mesma folha e as mesmas animações, bit a bit");
    check(encode_png(first->image.data.data(), 128, 128, 4) == encode_png(again->image.data.data(), 128, 128, 4), "e o mesmo PNG, byte a byte");
    check(first->image.data != second->image.data, "as duas receitas dão personagens diferentes");
    size_t differ = 0;
    for (size_t i = 0; i < first->image.data.size(); i += 4) differ += memcmp(&first->image.data[i], &second->image.data[i], 4) != 0;
    check(differ > 1500, "diferentes em muitos pontos, e não num só: " + std::to_string(differ));
    check(most_islands(first->image) == 1 && most_islands(second->image) == 1, "em todo quadro de toda direção, cada personagem é um grupo só de pontos: nada solto");

    // A troca de cor, em pontos que se sabe de que cor foram pintados. O cabelo longo é castanho, 150 90 40, de claro 99, e a receita o leva para
    // 192 57 43. O brilho, 190 130 70, tem claro 138: anda 39 dos 156 que faltam para o branco, e dá 208 107 96. A sombra, 105 60 25, tem claro 67:
    // fica com 67 / 99 da cor, 130 39 29. A pele não está na receita, e fica como foi pintada.
    check(red.colors.at("cabelo") == Rgb{192, 57, 43} && red.colors.at("roupa") == Rgb{46, 139, 87} && !red.colors.contains("corpo"), "as cores da receita");
    check(point(first->image, 10, 6) == Point{192, 57, 43, 255}, "a cor de base do cabelo vira exatamente a da receita: deu " + text(point(first->image, 10, 6)));
    check(point(first->image, 14, 2) == Point{208, 107, 96, 255}, "o brilho do cabelo continua mais claro, na proporção: deu " + text(point(first->image, 14, 2)));
    check(point(first->image, 15, 4) == Point{130, 39, 29, 255}, "a sombra do cabelo continua mais escura, na proporção: deu " + text(point(first->image, 15, 4)));
    check(point(first->image, 15, 8) == Point{236, 188, 140, 255} && point(first->image, 13, 7) == Point{40, 30, 30, 255}, "a parte sem cor na receita fica como foi pintada: a pele e o olho");
    check(point(first->image, 15, 17) == Point{46, 139, 87, 255} && point(second->image, 13, 17) == Point{108, 52, 131, 255}, "a roupa de cada um foi para a cor da receita dele: " + text(point(first->image, 15, 17)) + " e " + text(point(second->image, 13, 17)));
    check(point(first->image, 0, 0) == Point{0, 0, 0, 0}, "onde não há parte, a folha é vazia");
    CharacterRecipe plain = red;
    plain.colors.clear();
    const auto unpainted = build_character(*parts, plain, flaws);
    check(unpainted && point(unpainted->image, 10, 6) == Point{150, 90, 40, 255}, "sem cor na receita, o cabelo sai como está no arquivo");
    bool same_alpha = unpainted.has_value();
    for (size_t i = 3; same_alpha && i < first->image.data.size(); i += 4) same_alpha = first->image.data[i] == unpainted->image.data[i];
    check(same_alpha, "trocar a cor não mexe na transparência de ponto nenhum");

    // A direita, que o arquivo não traz, é a esquerda espelhada, quadro a quadro.
    bool mirrored = true;
    for (int frame = 0; frame < 4; frame++) for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) mirrored = mirrored && point(first->image, frame * 32 + x, 64 + y) == point(first->image, frame * 32 + 31 - x, 32 + y);
    check(mirrored && point(first->image, 10, 32 + 8)[3] == 255 && point(first->image, 21, 64 + 8)[3] == 255, "a linha da direita é a da esquerda espelhada: o nariz troca de lado");

    // As animações: parado e andando nas quatro direções, com os tempos da receita e o aviso de passo, prontas para quem toca.
    const FrameSheet& f = first->frames;
    std::string names;
    for (const FrameClip& c : f.clips) names += c.name + " ";
    check(names == "para-baixo anda-baixo para-esquerda anda-esquerda para-direita anda-direita para-cima anda-cima " && f.grid == FrameGrid{.columns = 4, .w = 32, .h = 32}, "oito animações, na ordem das linhas da folha: " + names);
    const FrameClip &walk = f.clips[size_t(f.find("anda-esquerda"))], &still = f.clips[size_t(f.find("para-cima"))], &slow = second->frames.clips[size_t(second->frames.find("anda-cima"))];
    check(walk.frames.size() == 4 && walk.frames[0].cell == 4 && walk.frames[3].cell == 7 && walk.loop && walk.frames[2].seconds == .15f, "andando para a esquerda: os quatro quadros da segunda linha, 0,15 s cada");
    check(walk.frames[0].cue.empty() && walk.frames[1].cue == "passo" && walk.frames[2].cue.empty() && walk.frames[3].cue == "passo", "sem a receita dizer, o passo é nos quadros pares");
    check(still.frames.size() == 1 && still.frames[0].cell == 12 && slow.frames[1].seconds == .2f && slow.frames[1].cue == "passo" && slow.frames[0].cell == 12, "parado é o primeiro quadro da linha, e o guarda anda no tempo da receita dele");
    FramePlayer player;
    player.sheet = &f, player.play("anda-direita");
    int steps = 0;
    for (int i = 0; i < 125; i++) { player.advance(1 / 100.f); steps += int(player.cues.size()); }
    check(steps == 4 && player.frame() == 0 && player.region() == Region{0, 64, 32, 32}, "em 1,25 s de caminhada, duas voltas e quatro passos, e de novo o primeiro quadro da terceira linha: " + std::to_string(steps) + " passos, quadro " + std::to_string(player.frame()));
    CharacterRecipe quiet = red, marked = red;
    quiet.steps = std::vector<int>{}, marked.steps = std::vector<int>{1, 3};
    const auto silent = build_character(*parts, quiet, flaws), odd = build_character(*parts, marked, flaws);
    check(silent && silent->frames.clips[1].frames[1].cue.empty() && odd && odd->frames.clips[1].frames[0].cue == "passo" && odd->frames.clips[1].frames[1].cue.empty(), "a receita escolhe os quadros do passo, ou nenhum");

    // Gravada duas vezes, em duas pastas: os mesmos bytes, e o arquivo das animações é lido de volta igual.
    std::filesystem::create_directories(folder + "/uma"), std::filesystem::create_directories(folder + "/outra");
    check(save_character(*first, folder + "/uma/ruiva.png", flaws) && save_character(*again, folder + "/outra/ruiva.png", flaws), "a folha é gravada: " + said(flaws));
    for (const char* name : {"/ruiva.png", "/ruiva.quadros.toml"}) check(!load_file(folder + "/uma" + name).empty() && load_file(folder + "/uma" + name) == load_file(folder + "/outra" + name), std::string("duas voltas gravam os mesmos bytes em ") + name);
    const auto back = load_frames(folder + "/uma/ruiva.quadros.toml", flaws);
    FrameSheet wanted = first->frames;
    wanted.image = "ruiva.png";
    check(back && *back == wanted, "o .quadros.toml gravado é lido de volta, com o nome da folha: " + said(flaws));
    const Pixels read = decode_image(load_file(folder + "/uma/ruiva.png").data(), load_file(folder + "/uma/ruiva.png").size(), 4);
    check(read.width == 128 && read.data == first->image.data, "o PNG gravado tem os mesmos pontos da folha montada na memória");
    check(!save_character(*first, folder + "/uma/ruiva.jpg", flaws) && said(flaws).find("acaba em .png") != std::string::npos, "a folha só é gravada em PNG");
    const std::string unnamed = folder + "/uma/com\x1b-controle.png";  // um nome que o .quadros.toml não aceita
    std::filesystem::remove(unnamed);
    check(!save_character(*first, unnamed, flaws) && said(flaws).find("sem letra de controle") != std::string::npos && !std::filesystem::exists(unnamed), "a folha recusada não deixa o PNG para trás");

    // Todas as combinações: duas de corpo, duas de cabeça, e a roupa e o cabelo com as opções deles e também sem nada. Nenhuma se solta, pela conta
    // do módulo e pela dos grupos de pontos.
    int combinations = 0, cells = 0;
    for (const char* body : {"magro", "largo"}) for (const char* head : {"redonda", "quadrada"}) for (const char* clothes : {"tunica", "colete", ""}) for (const char* hair : {"curto", "longo", "moicano", ""}) {
        CharacterRecipe each;
        each.options = {{"corpo", body}, {"cabeca", head}};
        if (*clothes) each.options["roupa"] = clothes;
        if (*hair) each.options["cabelo"] = hair;
        const auto built = build_character(*parts, each, flaws);
        const std::string which = std::string(body) + ", " + head + ", " + clothes + ", " + hair;
        check(built.has_value(), "a combinação " + which + " monta sem parte solta: " + said(flaws));
        check(built && most_islands(built->image) == 1, "na combinação " + which + ", todo quadro é um grupo só de pontos");
        combinations++, cells += 16;
    }
    check(combinations == 48, "48 combinações");
    printf("o boneco: %d combinações, %d quadros conferidos sem parte solta\n", combinations, cells);
}

// ---- os estragos, feitos por regra ----
// O que o arquivo estragado diz: os defeitos da leitura ou, se ela passa, os de todas as opções conferidas com todas.
static Flaws flaws_of(const Layers& layers, int side = DollSide) {
    Flaws flaws;
    const auto parts = parts_of(layers, flaws, side);
    return parts ? loose_parts(*parts) : flaws;
}
static void spoiled(const char* what, const std::function<void(Layers&)>& spoil, const std::string& want, bool first = true) {
    Layers layers = doll_layers();
    spoil(layers), spoiled_files++;
    const Flaws flaws = flaws_of(layers);
    const bool found = first ? !flaws.empty() && flaws[0].say() == want : std::any_of(flaws.begin(), flaws.end(), [&](const Flaw& f) { return f.say() == want; });
    check(found, std::string(what) + ": era para recusar com \"" + want + "\", e disse \"" + said(flaws) + "\"");
}
static void moved(Layers& layers, const std::string& name, int dx, int dy) { DollLayer& l = named(layers, name); l.x += dx, l.y += dy; }
static void drop(Layers& layers, const std::string& beginning) { std::erase_if(layers, [&](const DollLayer& l) { return begins(l.name, beginning); }); }
static void retitle(Layers& layers, const std::string& from, const std::string& to) { for (DollLayer& l : layers) if (begins(l.name, from)) l.name = to + l.name.substr(from.size()); }

static void refusals() {
    // Uma camada deslocada de propósito num quadro. Um ponto basta, para qualquer lado, e a mensagem diz para onde.
    spoiled("a cabeça um ponto para a direita", [](Layers& l) { moved(l, "cabeca/redonda/baixo/2", 1, 0); }, "cabeca, redonda/baixo/2: deslocada em relação a corpo: 1 ponto para a direita");
    spoiled("a cabeça um ponto para a esquerda", [](Layers& l) { moved(l, "cabeca/quadrada/cima/3", -1, 0); }, "cabeca, quadrada/cima/3: deslocada em relação a corpo: 1 ponto para a esquerda");
    spoiled("a cabeça um ponto para baixo", [](Layers& l) { moved(l, "cabeca/redonda/esquerda/4", 0, 1); }, "cabeca, redonda/esquerda/4: deslocada em relação a corpo: 1 ponto para baixo");
    spoiled("a esquerda estragada estraga a direita, que é ela espelhada", [](Layers& l) { moved(l, "cabeca/redonda/esquerda/4", 1, 0); }, "cabeca, redonda/direita/4: deslocada em relação a corpo: 1 ponto para a esquerda", false);
    spoiled("a roupa dois pontos para o lado e um para baixo", [](Layers& l) { moved(l, "roupa/colete/baixo/3", 2, 1); }, "roupa, colete/baixo/3: deslocada em relação a corpo: 2 pontos para a direita e 1 ponto para baixo");
    spoiled("o cabelo um ponto para cima", [](Layers& l) { moved(l, "cabelo/longo/cima/2", 0, -1); }, "cabelo, longo/cima/2: deslocada em relação a cabeca: 1 ponto para cima");
    // O corpo desce no segundo quadro e a cabeça fica onde estava: abre um vão, e ela não encosta mais.
    spoiled("a cabeça que não desceu com o corpo", [](Layers& l) { moved(l, "cabeca/redonda/baixo/2", 0, -1); }, "cabeca, redonda/baixo/2: solta: nenhum ponto dela encosta em corpo (opção magro)");
    spoiled("a cabeça longe do corpo", [](Layers& l) { moved(l, "cabeca/quadrada/esquerda/1", -9, -2); }, "cabeca, quadrada/esquerda/1: solta: nenhum ponto dela encosta em corpo (opção magro)");
    spoiled("a roupa ao lado do corpo", [](Layers& l) { moved(l, "roupa/tunica/cima/4", 12, 0); }, "roupa, tunica/cima/4: solta: nenhum ponto dela encosta em corpo (opção magro)");
    // Fora do quadro: a borda corta.
    spoiled("o moicano para fora por cima", [](Layers& l) { moved(l, "cabelo/moicano/cima/1", 0, -2); }, "cabelo, moicano/cima/1: sai do quadro: a borda corta 8 pontos dela");
    spoiled("o corpo para fora pelo lado", [](Layers& l) { moved(l, "corpo/largo/baixo/3", -9, 0); }, "corpo, largo/baixo/3: sai do quadro: a borda corta 7 pontos dela");
    // A âncora, que marca o encaixe, esquecida no lugar do primeiro quadro, ou o desenho de quem segura mudando bem no encaixe.
    spoiled("a âncora que não desceu com o corpo", [](Layers& l) { moved(l, "cabeca/@corpo/baixo/2", 0, -1); }, "cabeca, redonda/baixo/2: a âncora @corpo ficou para trás: as duas partes estão 1 ponto para baixo em relação a ela; mova a âncora junto");
    spoiled("o pescoço que muda no encaixe", [](Layers& l) { DollLayer& body = named(l, "corpo/magro/cima/3"); for (int x = 0; x < 2; x++) body.rgba[size_t(4 + x) * 4 + 3] = 0; },
            "cabeca, redonda/cima/3: o encaixe mudou: nele, corpo (opção magro) não está como no quadro 1; a âncora não o acompanhou, ou ele muda de forma ali");
    spoiled("a âncora fora do encontro das partes", [](Layers& l) { for (int frame = 1; frame <= 4; frame++) moved(l, "cabelo/@cabeca/cima/" + std::to_string(frame), 0, 20); },
            "cabelo, curto/cima/1: a âncora @cabeca não pega nenhum ponto dela: o encaixe é onde as duas partes se encontram");
    spoiled("a âncora vazia", [](Layers& l) { for (size_t i = 3; i < named(l, "roupa/@corpo/baixo/1").rgba.size(); i += 4) named(l, "roupa/@corpo/baixo/1").rgba[i] = 0; }, "roupa, @corpo/baixo/1: a âncora está vazia: pinte nela os pontos do encaixe");
    spoiled("a âncora que muda de tamanho", [](Layers& l) { DollLayer& mark = named(l, "roupa/@corpo/esquerda/3"); mark.h = 2, mark.rgba.resize(size_t(mark.w) * 2 * 4); },
            "roupa, @corpo/esquerda/3: a âncora muda de tamanho: tem 14 x 4 pontos no quadro 1 e 14 x 2 aqui; copie a do quadro 1 e só mude o lugar");
    spoiled("a âncora fora do quadro", [](Layers& l) { moved(l, "cabeca/@corpo/cima/2", 15, 0); }, "cabeca, @corpo/cima/2: a âncora sai do quadro: marque o encaixe dentro dele");

    // O que falta: uma parte sem uma direção, e uma opção com quadros a menos.
    spoiled("o cabelo curto sem a direção de cima", [](Layers& l) { drop(l, "cabelo/curto/cima/"); }, "cabelo, curto: falta a direção cima: só a direita pode faltar, e então é a esquerda espelhada");
    spoiled("o corpo sem a esquerda", [](Layers& l) { drop(l, "corpo/magro/esquerda/"); }, "corpo, magro: falta a direção esquerda: só a direita pode faltar, e então é a esquerda espelhada");
    spoiled("o colete com um quadro a menos", [](Layers& l) { drop(l, "roupa/colete/esquerda/4"); }, "roupa, colete/esquerda: falta o quadro 4: o arquivo tem 4 por direção, e toda opção traz todos");
    spoiled("a cabeça sem o quadro do meio", [](Layers& l) { drop(l, "cabeca/redonda/baixo/2"); }, "cabeca, redonda/baixo: falta o quadro 2: o arquivo tem 4 por direção, e toda opção traz todos");
    spoiled("a âncora com um quadro a menos", [](Layers& l) { drop(l, "cabelo/@cabeca/baixo/4"); }, "cabelo, @cabeca/baixo: falta o quadro 4: o arquivo tem 4 por direção, e toda opção traz todos");
    spoiled("a direita pela metade", [](Layers& l) { Layers more; for (const DollLayer& each : l) if (begins(each.name, "cabelo/curto/esquerda/") && !each.name.ends_with("4")) more.push_back(each), more.back().name.replace(13, 8, "direita"); l.insert(l.end(), more.begin(), more.end()); },
            "cabelo, curto/direita: falta o quadro 4: o arquivo tem 4 por direção, e toda opção traz todos");
    spoiled("a parte só com a âncora", [](Layers& l) { drop(l, "roupa/tunica/"), drop(l, "roupa/colete/"); }, "roupa: só tem a âncora: falta ao menos uma opção, como roupa/comum/baixo/1");

    // Os nomes que não seguem a convenção, e quem segura quem.
    spoiled("a direção escrita errado", [](Layers& l) { named(l, "cabelo/curto/baixo/1").name = "cabelo/curto/baxo/1"; }, "cabelo/curto/baxo/1: a direção é baixo, esquerda, direita ou cima, e veio \"baxo\"");
    for (const char* frame : {"0", "17", "1a", "-1", "99999999999999999999"})
        spoiled("o quadro que não é número de 1 a 16", [&](Layers& l) { named(l, "cabelo/curto/baixo/1").name = std::string("cabelo/curto/baixo/") + frame; }, std::string("cabelo/curto/baixo/") + frame + ": o quadro é um número de 1 a 16, e veio \"" + frame + "\"");
    for (const char* name : {"Cabelo/curto/baixo/1", "cabelo/Curto/baixo/1", "cabelo/c urto/baixo/1", "cabelo/@/baixo/1", "caçador/curto/baixo/1"})
        spoiled("o nome com letra que não pode", [&](Layers& l) { named(l, "cabelo/curto/baixo/1").name = name; }, std::string(name) + ": o nome da parte e o da opção tem só minúsculas sem acento, algarismos, - e _, e começa por letra; a âncora é @ e o nome da parte que segura, como @corpo");
    spoiled("a mistura que não é a normal", [](Layers& l) { named(l, "roupa/colete/cima/2").blend = "svg:multiply"; }, "roupa/colete/cima/2: usa a mistura svg:multiply, e só a normal é montada: troque a mistura da camada");
    spoiled("duas âncoras na mesma parte", [](Layers& l) { named(l, "cabeca/@corpo/cima/1").name = "cabeca/@cabelo/cima/1"; }, "cabeca/@cabelo/cima/1: a parte já se prende a corpo: é uma âncora só por parte");
    spoiled("presa a uma parte que não existe", [](Layers& l) { retitle(l, "cabelo/@cabeca/", "cabelo/@chapeu/"); }, "cabelo, @chapeu: se prende a chapeu, que não é parte do arquivo");
    spoiled("presa a ela mesma", [](Layers& l) { retitle(l, "cabelo/@cabeca/", "cabelo/@cabelo/"); }, "cabelo, @cabelo: a parte não se prende a ela mesma");
    spoiled("as partes presas em roda", [](Layers& l) { Layers more; for (const DollLayer& each : l) if (begins(each.name, "roupa/@corpo/")) more.push_back(each), more.back().name.replace(0, 12, "corpo/@cabelo"); l.insert(l.end(), more.begin(), more.end()); },
            "corpo, @cabelo: as partes se prendem em roda: uma delas, como o corpo, não se prende a ninguém");
    spoiled("nenhuma camada na convenção", [](Layers& l) { for (DollLayer& each : l) each.name = "rascunho " + std::to_string(each.x); }, "nenhuma camada segue a convenção: o nome, com os grupos, é parte/opcao/direcao/quadro, como cabelo/curto/baixo/1");
    const auto crowd = [](Layers& l, const std::string& before, const std::string& after, int count) { for (int i = 0; i < count; i++) l.push_back(l[0]), l.back().name = before + std::to_string(i) + after; };
    spoiled("partes demais", [&](Layers& l) { crowd(l, "parte", "/unica/baixo/1", 13); }, "parte12/unica/baixo/1: o arquivo tem mais de 16 partes");
    spoiled("opções demais", [&](Layers& l) { crowd(l, "cabelo/outro", "/baixo/1", 30); }, "cabelo/outro29/baixo/1: a parte tem mais de 32 opções");
    check(flaws_of(doll_layers(), 300).size() == 1 && begins(flaws_of(doll_layers(), 300)[0].say(), "a imagem tem 300 x 300 pontos, e um quadro tem de 1 a 256 de lado"), "o quadro maior que o teto é recusado: " + said(flaws_of(doll_layers(), 300)));
    Layers many = doll_layers();
    for (DollLayer& each : many) if (begins(each.name, "corpo/")) each.y -= 40;
    check(flaws_of(many).size() == 21 && begins(flaws_of(many).back().say(), "e mais ") && flaws_of(many)[0].say() == "corpo, magro/baixo/1: sai do quadro: a borda corta 152 pontos dela", "de muitos defeitos, os vinte primeiros e quantos ficaram sem dizer: " + said(flaws_of(many)));

    // O que não é estrago: o rascunho fora da convenção, a direita pintada de verdade e duas camadas no mesmo quadro.
    Layers fine = doll_layers();
    fine.push_back(fine[0]), fine.back().name = "rascunho", fine.push_back(fine[0]), fine.back().name = "referencia/fundo/foto";
    Layers right;
    for (const DollLayer& each : fine) if (begins(each.name, "cabelo/longo/esquerda/")) right.push_back(each), right.back().name.replace(13, 8, "direita");
    fine.insert(fine.end(), right.begin(), right.end());
    DollLayer extra = named(fine, "corpo/magro/baixo/1");
    extra.name += "/brilho", extra.w = extra.h = 1, extra.x += 3, extra.y += 3, extra.rgba = {255, 255, 255, 255};
    fine.push_back(extra);
    Flaws flaws;
    const auto parts = parts_of(fine, flaws), plain = parts_of(doll_layers(), flaws);
    check(parts && parts->ignored == 2 && !parts->find("cabelo")->find("longo")->mirrored && parts->find("cabelo")->find("curto")->mirrored && loose_parts(*parts).empty(), "o rascunho fica de fora, e a opção que traz a direita não é espelhada: " + said(flaws));
    CharacterRecipe bald_recipe = recipe_of(0);
    bald_recipe.options.erase("cabelo"), bald_recipe.colors.erase("cabelo");
    const auto with = parts ? build_character(*parts, recipe_of(0), flaws) : std::nullopt, without = plain ? build_character(*plain, recipe_of(0), flaws) : std::nullopt, bald = plain ? build_character(*plain, bald_recipe, flaws) : std::nullopt;
    check(with && without && bald, "com a direita pintada, o personagem monta: " + said(flaws));
    if (!with || !without || !bald) return;
    // O cabelo é o que muda entre o careca e o cabeludo. Na direita pintada ele está onde está na esquerda, e não no espelho; fora dele, a linha é a
    // do careca, que é espelhada.
    int hair = 0, moved_hair = 0, wrong = 0;
    for (int y = 0; y < 32; y++) for (int x = 0; x < 128; x++) {
        const bool here = point(with->image, x, 64 + y) != point(bald->image, x, 64 + y), there = point(without->image, x, 32 + y) != point(bald->image, x, 32 + y);
        const bool mirror = point(without->image, x - x % 32 + 31 - x % 32, 32 + y) != point(bald->image, x - x % 32 + 31 - x % 32, 32 + y);
        hair += here, moved_hair += here != mirror;
        wrong += here != there || (here && point(with->image, x, 64 + y) != point(without->image, x, 32 + y));
    }
    check(hair > 60 && moved_hair > 20 && !wrong, "com a direita pintada, o cabelo dela é o do arquivo, e o resto do personagem continua espelhado: " + std::to_string(hair) + " pontos de cabelo, " + std::to_string(moved_hair) + " fora do espelho, " + std::to_string(wrong) + " errados");
    check(with && point(with->image, 13, 15) == Point{255, 255, 255, 255} && point(without->image, 13, 15) != Point{255, 255, 255, 255}, "a camada a mais, dentro do grupo do quadro, é juntada à parte");
}

// ---- a receita ----
static void recipes() {
    const auto refused = [](const char* what, const std::string& text, const std::string& want) {
        Flaws flaws;
        const auto recipe = read_recipe(text, flaws);
        spoiled_recipes++;
        check(!recipe && !flaws.empty() && flaws[0].say() == want, std::string(what) + ": era para recusar com \"" + want + "\", e disse \"" + said(flaws) + "\"");
    };
    const std::string good = "[personagem]\nformato = 1\narquivo = \"boneco.ora\"\n\n[partes]\ncorpo = \"magro\"\n";
    Flaws flaws;
    const auto least = read_recipe(good, flaws);
    check(least && least->file == "boneco.ora" && least->options == std::map<std::string, std::string>{{"corpo", "magro"}} && least->colors.empty() && least->walk_seconds == .15f && !least->steps, "a menor receita: o arquivo e uma parte: " + said(flaws));
    const CharacterRecipe guard = recipe_of(1);
    check(guard.options.size() == 4 && guard.options.at("cabelo") == "moicano" && guard.colors.at("cabelo") == Rgb{241, 196, 15} && guard.walk_seconds == .2f && guard.steps == std::vector<int>{2, 4} && guard.file == "boneco.ora", "a receita do guarda, com comentário no topo e depois de um valor");
    check(read_recipe("\n# topo\n\n" + good + "\n[cores]\n# nenhuma\n", flaws).has_value() && read_recipe(good + "[cores]\ncorpo = \"#AbCdEf\"\n", flaws)->colors.at("corpo") == Rgb{0xAB, 0xCD, 0xEF}, "comentário em linha própria, trecho de cores vazio e cor com letra grande ou pequena");

    refused("vazia", "", "falta a linha [personagem], com formato = 1");
    refused("sem formato", "[personagem]\narquivo = \"b.ora\"\n[partes]\ncorpo = \"magro\"\n", "linha 1, personagem, formato: falta formato = 1");
    refused("de um Ateliê mais novo", "[personagem]\nformato = 2\nnovidade = [1\n[partes]\n", "linha 2, personagem, formato: foi escrita para um Ateliê mais novo do que este, que lê até o formato 1");
    refused("formato que não é número", "[personagem]\nformato = \"1\"\n", "linha 2, personagem, formato: falta formato = 1");
    refused("sem o arquivo", "[personagem]\nformato = 1\n[partes]\ncorpo = \"magro\"\n", "linha 1, personagem, arquivo: falta arquivo: o arquivo de pintura com as partes, como arquivo = \"boneco.ora\"");
    for (const char* file : {"\"../boneco.ora\"", "\"/tmp/boneco.ora\"", "\"\"", "3", "\"a\\\\b.ora\""})
        refused("o arquivo que sai da pasta da receita", std::string("[personagem]\nformato = 1\narquivo = ") + file + "\n[partes]\ncorpo = \"magro\"\n", "linha 3, personagem, arquivo: é o arquivo de pintura, a partir da pasta da receita e sem sair dela, como \"boneco.ora\"");
    refused("sem partes", "[personagem]\nformato = 1\narquivo = \"b.ora\"\n", "partes: falta o trecho [partes], com a opção de cada parte, como cabelo = \"curto\"");
    refused("partes vazio", "[personagem]\nformato = 1\narquivo = \"b.ora\"\n[partes]\n", "linha 4, partes: falta o trecho [partes], com a opção de cada parte, como cabelo = \"curto\"");
    refused("a opção que não é texto", good + "cabelo = 3\n", "linha 7, partes, cabelo: é o nome da opção, entre aspas, como \"curto\"; ele tem só minúsculas sem acento, algarismos, - e _, e começa por letra");
    refused("a parte com letra que não pode", good + "Cabelo = \"curto\"\n", "linha 7, partes, Cabelo: o nome da parte tem só minúsculas sem acento, algarismos, - e _, e começa por letra");
    for (const char* color : {"\"azul\"", "\"#12345\"", "\"#1234567\"", "\"#12345g\"", "\"123456\"", "[1, 2, 3]", "\"#+12345\""})
        refused("a cor que não é cor", good + "[cores]\ncorpo = " + color + "\n", "linha 8, cores, corpo: é a cor para onde a parte vai, como \"#6b3f1d\": # e seis algarismos de 0 a f");
    refused("campo que não existe", "[personagem]\nformato = 1\narquivo = \"b.ora\"\nzoom = 2\n[partes]\ncorpo = \"magro\"\n", "linha 4, personagem, zoom: o trecho [personagem] tem formato, arquivo, anda.tempo e anda.passo");
    const std::string named = ": o nome da parte tem só minúsculas sem acento, algarismos, - e _, e começa por letra";
    refused("a parte com letra de controle", good + "a\x1b[2J\xC2\x9B\x7F = \"curto\"\n", "linha 7, partes, a?[2J??" + named);
    refused("a parte de nome comprido", good + std::string(119, 'x') + "éé = \"curto\"\n", "linha 7, partes, " + std::string(119, 'x') + "..." + named);
    refused("campo duas vezes", good + "corpo = \"largo\"\n", "linha 7, partes, corpo: o campo já está na linha 6");
    refused("trecho duas vezes", good + "[partes]\ncabelo = \"curto\"\n", "linha 7, partes: já está na linha 5: junte as duas");
    refused("trecho que não existe", good + "[roupas]\n", "linha 7: a linha é [personagem], [partes] ou [cores]");
    refused("linha que não se entende", good + "isto nao e nada\n", "linha 7, partes: não entendi a linha: ela é [personagem], [partes], [cores] ou campo = valor");
    refused("campo antes do trecho", "formato = 1\n" + good, "linha 1, formato: antes dos campos vem a linha [personagem]");
    refused("sobra depois do valor", good + "cabelo = \"curto\" \"longo\"\n", "linha 7, partes, cabelo: sobrou algo depois do valor");
    refused("com a marca invisível no começo", "\xEF\xBB\xBF" + good, "linha 1: o arquivo começa com uma marca invisível, a BOM: grave em UTF-8 sem ela");
    refused("com uma briga do git", good + "<<<<<<< HEAD\n", "linha 7, partes: sobrou aqui uma briga do git: escolha um dos lados");
    for (const char* time : {"0", "-1", "11", "\"rápido\"", "[0.1]"})
        refused("o tempo que não serve", std::string("[personagem]\nformato = 1\narquivo = \"b.ora\"\nanda.tempo = ") + time + "\n[partes]\ncorpo = \"magro\"\n", "linha 4, personagem, anda.tempo: é o tempo de cada quadro de quem anda, em segundos: maior que zero, até 10");
    for (const char* steps : {"[0]", "[2, 2]", "[1.5]", "[17]", "2", "[\"dois\"]"})
        refused("o passo que não serve", std::string("[personagem]\nformato = 1\narquivo = \"b.ora\"\nanda.passo = ") + steps + "\n[partes]\ncorpo = \"magro\"\n",
                "linha 4, personagem, anda.passo: é a lista dos quadros em que o pé bate no chão, contados do 1 e sem repetir, como [2, 4]; vazia, ninguém avisa");
    check(read_recipe("[personagem]\nformato = 1\narquivo = \"b.ora\"\nanda.passo = []\n[partes]\ncorpo = \"magro\"\n", flaws)->steps == std::vector<int>{}, "a lista de passos vazia é aceita: ninguém avisa");
    check(!load_recipe("/nao/existe/receita.personagem.toml", flaws) && said(flaws).find("não consegui ler") != std::string::npos, "a receita que não existe diz que não foi lida");

    // A receita que pede o que o arquivo não tem.
    const auto parts = parts_of(doll_layers(), flaws);
    const auto unbuilt = [&](const char* what, const std::function<void(CharacterRecipe&)>& change, const std::string& want) {
        CharacterRecipe recipe = recipe_of(0);
        change(recipe), spoiled_recipes++;
        Flaws found;
        check(parts && !build_character(*parts, recipe, found) && !found.empty() && found[0].say() == want, std::string(what) + ": era para recusar com \"" + want + "\", e disse \"" + said(found) + "\"");
    };
    unbuilt("parte que o arquivo não tem", [](CharacterRecipe& r) { r.options["asa"] = "grande"; }, "partes, asa: o arquivo não tem esta parte: ele tem corpo, roupa, cabeca, cabelo");
    unbuilt("opção que a parte não tem", [](CharacterRecipe& r) { r.options["cabelo"] = "trancas"; }, "partes, cabelo: a parte não tem a opção \"trancas\": ela tem curto, longo, moicano");
    unbuilt("parte presa a outra que a receita não traz", [](CharacterRecipe& r) { r.options.erase("cabeca"); }, "partes, cabelo: se prende a cabeca, que a receita não traz: escolha uma opção de cabeca, ou tire esta parte");
    unbuilt("cor de parte que a receita não escolhe", [](CharacterRecipe& r) { r.options.erase("roupa"); }, "cores, roupa: a receita não escolhe esta parte: tire a cor, ou ponha a parte em [partes]");
    unbuilt("passo num quadro que não há", [](CharacterRecipe& r) { r.steps = std::vector<int>{2, 5}; }, "personagem, anda.passo: o arquivo tem 4 quadros por direção, contados do 1: não há o 5");
    unbuilt("nenhuma parte", [](CharacterRecipe& r) { r.options.clear(), r.colors.clear(); }, "partes: a receita não escolhe nenhuma parte: o arquivo tem corpo, roupa, cabeca, cabelo");
    unbuilt("tempo que não anda", [](CharacterRecipe& r) { r.walk_seconds = 0; }, "personagem, anda.tempo: é o tempo de cada quadro, em segundos, e maior que zero");

    // O personagem com parte solta não é montado: a receita que escolhe a opção estragada é recusada, e a que não a escolhe, não.
    Layers broken = doll_layers();
    moved(broken, "cabelo/longo/baixo/2", 3, 0);
    const auto loose = parts_of(broken, flaws);
    Flaws found;
    check(loose && !build_character(*loose, recipe_of(0), found) && said(found) == "cabelo, longo/baixo/2: deslocada em relação a cabeca: 3 pontos para a direita", "a ruiva, de cabelo longo, não é montada com o cabelo deslocado: " + said(found));
    check(loose && build_character(*loose, recipe_of(1), found).has_value(), "o guarda, de moicano, é montado do mesmo arquivo: " + said(found));
    Layers apart = doll_layers();
    moved(apart, "cabeca/redonda/cima/4", 0, -4);
    const auto split_parts = parts_of(apart, flaws);
    check(split_parts && !build_character(*split_parts, recipe_of(0), found) && said(found).find("cabeca, redonda/cima/4: solta") == 0, "nem com a cabeça solta: " + said(found));
}

// O estrago que o módulo recusa é mesmo uma parte solta: montada à força, sem a conferência, a folha teria dois grupos de pontos naquele quadro.
static void cross_checked() {
    Layers apart = doll_layers();
    moved(apart, "cabeca/redonda/cima/4", 0, -4);
    Flaws flaws;
    const auto parts = parts_of(apart, flaws);
    if (!parts) return check(false, "o boneco com a cabeça longe ainda segue a convenção: " + said(flaws));
    // Com a cabeça sem quem a segure, nada nela é conferido: monta-se só ela, e depois só o corpo e a roupa.
    CharacterRecipe top, bottom;
    top.options = {{"cabeca", "redonda"}}, bottom.options = {{"corpo", "magro"}, {"roupa", "tunica"}};
    CharacterPart* head = nullptr;
    PartSet forced = *parts;
    for (CharacterPart& p : forced.parts) if (p.name == "cabeca") head = &p;
    head->holder.clear();
    const auto upper = build_character(forced, top, flaws), lower = build_character(forced, bottom, flaws);
    check(upper && lower, "as duas metades montam: " + said(flaws));
    if (!upper || !lower) return;
    Pixels both = lower->image;
    for (size_t i = 0; i < both.data.size(); i += 4) if (upper->image.data[i + 3]) memcpy(&both.data[i], &upper->image.data[i], 4);
    check(islands(both, 3 * 32, 3 * 32, 32) == 2 && islands(both, 0, 0, 32) == 1, "no quadro estragado a cabeça fica num grupo de pontos e o corpo em outro; nos outros, num só");
}

// ---- o tempo ----
// Um arquivo de mentira do tamanho pedido: cada parte é um retângulo que pega o de baixo, em todas as opções, direções e quadros.
static Layers big_file(int parts, int options, int side, int frames) {
    Layers all;
    const auto block = [&](std::string name, int x, int y, int w, int h, uint8_t shade) {
        DollLayer l{std::move(name), x, y, w, h, std::vector<uint8_t>(size_t(w) * size_t(h) * 4, 255)};
        for (size_t i = 0; i < l.rgba.size(); i += 4) l.rgba[i] = shade, l.rgba[i + 1] = uint8_t(i / 4 % 200);
        all.push_back(std::move(l));
    };
    for (int part = 0; part < parts; part++)
        for (const char* facing : {"baixo", "esquerda", "cima"})
            for (int frame = 1; frame <= frames; frame++) {
                const std::string at = std::string("/") + facing + "/" + std::to_string(frame);
                if (part) block("p" + std::to_string(part) + "/@p" + std::to_string(part - 1) + at, side / 4, side / 4, side / 2, side / 2, 255);
                for (int option = 0; option < options; option++) block("p" + std::to_string(part) + "/o" + std::to_string(option) + at, part % 3, option % 3, side - 4, side - 4, uint8_t(40 + part * 12));
            }
    return all;
}
static double measured(const char* what, const Layers& layers, int side, int parts) {
    CharacterRecipe recipe;
    for (int part = 0; part < parts; part++) recipe.options["p" + std::to_string(part)] = "o0", recipe.colors["p" + std::to_string(part)] = {uint8_t(part * 15), 120, 200};
    const std::vector<uint8_t> ora = pack_ora(side, side, layers);
    double best[4] = {1e9, 1e9, 1e9, 1e9};
    std::string why;
    Flaws flaws;
    for (int round = 0; round < 3; round++) {
        const double start = now_ms();
        Layered file = decode_layers(ora.data(), ora.size(), why);
        const double opened = now_ms();
        const auto set = read_parts(std::move(file), flaws);
        const double read = now_ms();
        const auto sheet = set ? build_character(*set, recipe, flaws) : std::nullopt;
        const double built = now_ms();
        const auto png = sheet ? encode_png(sheet->image.data.data(), sheet->image.width, sheet->image.height, 4) : std::vector<uint8_t>{};
        const double times[4] = {opened - start, read - opened, built - read, now_ms() - built};
        if (png.empty()) return check(false, std::string(what) + " monta: " + why + said(flaws)), 0;
        for (int i = 0; i < 4; i++) best[i] = std::min(best[i], times[i]);
    }
    printf("%s, %zu camadas, %.1f MB de .ora: abrir %.1f ms, entender %.1f ms, conferir e montar %.1f ms, gravar o PNG %.1f ms\n", what, layers.size(), double(ora.size()) / 1048576, best[0], best[1], best[2], best[3]);
    return best[0] + best[1] + best[2] + best[3];
}

int main(int argc, char** argv) {
    if (argc == 2 && !strcmp(argv[1], "--medir")) {
        measured("um arquivo comum: 6 partes de 4 opções, quadro de 64, 8 quadros", big_file(6, 4, 64, 8), 64, 6);
        measured("um arquivo grande: 8 partes de 8 opções, quadro de 96, 8 quadros", big_file(8, 8, 96, 8), 96, 8);
        measured("o teto do quadro: 16 partes de uma opção, quadro de 256, 16 quadros", big_file(16, 1, 256, 16), 256, 16);
        return errors;
    }
    if (argc != 2) return fprintf(stderr, "uso: characters <pasta onde gravar> | --medir\n"), 2;
    numbers(), composed(), doll(argv[1]), refusals(), recipes(), cross_checked();
    // O tempo de uma folha, do arquivo aberto ao PNG. O teto é folgado: serve para pegar a conta que passa a demorar dez vezes mais.
    const double took = measured("um arquivo pequeno: 4 partes de 3 opções, quadro de 32, 4 quadros", big_file(4, 3, 32, 4), 32, 4);
    check(took < 500, "montar a folha de um arquivo pequeno passa de meio segundo: " + std::to_string(took) + " ms");
    printf("%d arquivos de pintura estragados e %d receitas com defeito, recusados com o motivo\n", spoiled_files, spoiled_recipes);
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
