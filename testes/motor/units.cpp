// SPDX-License-Identifier: MIT
// O que se confere sem placa de vídeo nem janela.
#include <cstdio>
#include <filesystem>

#include "atelie/base.h"
#include "atelie/compress.h"
#include "atelie/image.h"
#include "atelie/text_input.h"
#include "atelie/brush.h"
#include "atelie/program.h"
#include "atelie/keyboard.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const char* what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what); }

static void images() {
    std::vector<uint8_t> p(16 * 8 * 3);
    for (size_t i = 0; i < p.size(); i++) p[i] = uint8_t(i * 7);
    const auto png = encode_png(p.data(), 16, 8, 3);
    const auto back = decode_image(png.data(), png.size(), 3);
    check(back.width == 16 && back.height == 8 && back.data == p, "o PNG volta igual ao que entrou");
    check(!decode_image(p.data(), p.size(), 3).width, "o que não é imagem volta vazio");
    const auto file = (std::filesystem::temp_directory_path() / "atelie-units.png").string();
    check(save_file(file, png.data(), png.size()) && load_file(file) == png, "o arquivo gravado volta igual");
    check(load_file(file + ".nada").empty(), "arquivo que não existe volta vazio");
    std::filesystem::remove(file);
    const Pixels color{16, 8, 3, p};
    const Packed bc7 = pack_color(color);
    size_t bytes = 0;                                       // cada bloco de 4 × 4 ocupa 16 bytes
    for (int n = 0; n < bc7.mips; n++) bytes += size_t((std::max(16 >> n, 1) + 3) / 4) * size_t((std::max(8 >> n, 1) + 3) / 4) * 16;
    check(bc7.width == 16 && bc7.height == 8 && bc7.mips >= 1 && bc7.data.size() == bytes, "a textura comprimida tem o tamanho dos seus níveis");
}
static void image_files() {
    ImageHeader h;
    h.width = 16, h.height = 8, h.mips = 2, h.layers = 2, h.bytes = (8 + 2) * 16 * 2;
    check(h.expected() == h.bytes && h.fits(h.bytes) && !h.fits(h.bytes - 1), "o arquivo cortado é recusado");
    const auto refused = [&](auto change) { ImageHeader bad = h; change(bad); return !bad.fits(1 << 30); };
    check(refused([](ImageHeader& x) { x.bytes -= 16; }) && refused([](ImageHeader& x) { x.width = 32; }) && refused([](ImageHeader& x) { x.layers = 3; }), "medida que não bate com os bytes é recusada");
    check(refused([](ImageHeader& x) { x.mips = 40; }) && refused([](ImageHeader& x) { x.height = 0, x.bytes = 0; }) && refused([](ImageHeader& x) { x.format = 9; }) && refused([](ImageHeader& x) { x.magic = 0; }), "medida sem sentido é recusada");
}
static void letters() {
    check(TextInput::combine(U'´', U'I') == U'Í' && TextInput::combine(U'~', U'a') == U'ã' && TextInput::combine(U'^', U'x') == U'x', "o acento só junta onde existe");
    check(TextInput::decode("fundação") == std::vector<char32_t>{U'f', U'u', U'n', U'd', U'a', U'ç', U'ã', U'o'}, "lê UTF-8");
    check(TextInput::decode("\xE3") == std::vector<char32_t>{U'ã'}, "o que não é UTF-8 vale como Latin-1");
    check(TextInput::decode("🏠a") == std::vector<char32_t>{U'🏠', U'a'}, "a letra de quatro bytes chega inteira");
    TextInput l;
    l.accent = U'~';
    check(l.compose({U'~'}).empty() && l.compose({U'a', U'o'}) == std::vector<char32_t>{U'ã', U'o'}, "o acento espera a letra seguinte e vale para uma só");
    check(std::string(Keyboard::name(K_W)) == "K_W" && std::string(Keyboard::name(MOUSE_1)) == "MOUSE_1", "as teclas têm nome");
}
static void brushes(const std::string& font) {
    Brush p;
    check(!p.open({"/nao/existe.ttf"}) && !p.open({}), "sem letra, o pincel não abre");
    check(p.open({font}), "uma letra só serve a todos os papéis");
    p.begin(1920, 1080);
    check(p.scale == 1 && p.width == 1920, "em 1920 × 1080 a escala é 1");
    const auto m = p.measure("Olá, mundo", 20);
    check(m.x > 60 && m.x < 160 && m.y > 20 && p.measure("Olá, mundo", 20, Face::Title).x == m.x, "mede o texto, com a letra única em todo papel");
    const std::string long_text = "uma frase que não cabe no espaço que tem";
    const auto cut = p.shorten(long_text, 20, 120);
    check(cut.ends_with("…") && p.measure(cut, 20).x <= 120 && p.shorten("cabe", 20, 120) == "cabe", "encurta só o que não cabe");
    check(p.measure_phrase("[W] andar", 20) > p.measure("andar", 20).x, "a tecla entre colchetes ocupa lugar");
    const size_t before = p.quads.size();
    p.rect({1, 0, 0, 1}, 10, 10, 50, 20), p.rect({1, 0, 0, 0}, 10, 10, 50, 20), p.text("ab", {}, 0, 0, 20);
    check(p.quads.size() == before + 3, "o que é transparente não entra na lista");
    check(p.dirty_to > p.dirty_from, "as letras novas marcam as linhas da folha que têm de subir");
    p.begin(3840, 1080);
    check(p.scale == 1 && p.width == 3840, "tela mais larga sobra dos lados, sem esticar");
    p.begin(960, 540), p.rect({}, 100, 100, 100, 100);
    check(p.quads[0].size[0] == 50 && p.quads[0].center[0] == 75, "a lista sai em pontos da tela");
}
static void options() {
    const char* a[] = {"jogo", "--sem-janela", "medir", "--tela", "1280x720", "--saida", "x"};
    Options o;
    const auto rest = read_options(7, const_cast<char**>(a), o);
    check(o.headless && o.width == 1280 && o.height == 720 && rest == std::vector<std::string>{"medir", "--saida", "x"}, "as opções comuns saem da lista e o resto fica na ordem");
    const char* b[] = {"jogo", "--tela", "grande"};
    Options p;
    check(read_options(3, const_cast<char**>(b), p).empty() && p.width == 1920 && !p.headless, "tela sem medida não muda nada");
    const char* c[] = {"jogo", "--tela", "99999x10"};
    check(read_options(3, const_cast<char**>(c), p).empty() && p.width == 1920, "tela maior que a placa aguenta não muda nada");
}

int main(int argc, char** argv) {
    images(), image_files(), letters(), options();
    if (argc > 1) brushes(argv[1]);
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
