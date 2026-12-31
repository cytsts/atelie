// SPDX-License-Identifier: MIT
// O que se confere sem placa de vídeo nem janela.
#include <cstdio>
#include <filesystem>

#include "atelie/actions.h"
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
    constexpr char32_t acute = 0xFE51, tilde = 0xFE53;      // as teclas mortas, com o número delas no X11
    check(l.compose({tilde}).empty() && l.compose({U'a', U'o'}) == std::vector<char32_t>{U'ã', U'o'}, "o acento espera a letra seguinte e vale para uma só");
    check(l.compose({acute, U'a', tilde, U'o', acute, U' ', U'~', U'o'}) == std::vector<char32_t>{U'á', U'õ', U'´', U'~', U'o'}, "num quadro só, cada acento vai para a letra dele, e o ~ que não é tecla morta fica sozinho");
    check(l.compose({acute, 0xFE54, U'a', 0xFE56, U' '}) == std::vector<char32_t>{U'a', U' '}, "tecla morta que não conhecemos não vira letra nem acento");
    check(std::string(Keyboard::name(K_W)) == "K_W" && std::string(Keyboard::name(MOUSE_1)) == "MOUSE_1", "as teclas têm nome");
}
// Dedos de mentira numa tela de celular: 16 pontos por milímetro, como numa de 1080 pontos de largura.
struct Hand {
    enum { Jump, Walk, Slide, SlideTwo, Two, Fire, Zoom };
    Actions actions;
    Moment last;
    int jumps = 0, slides = 0, two_slides = 0, two_taps = 0;
    Hand() {
        actions.bind(Jump, {K_SPACE, GPAD_A, Source::tap()});
        actions.bind(Walk, {K_D, GPAD_RIGHT, Source::stick(GPAD_LX, 1), Source::pull(Way::Right)});
        actions.bind(Slide, {Source::swipe(Way::Left)}), actions.bind(SlideTwo, {Source::swipe(Way::Up, 2)}), actions.bind(Two, {Source::tap(2)});
        actions.bind(Fire, {MOUSE_2, Source::touch({900, 1800, 160, 160})});
    }
    Moment empty() const { Moment m; m.seconds = 1 / 60.f, m.width = 1080, m.height = 2400, m.mm = 16; return m; }
    void read(const Moment& m) { actions.read(m), last = m, jumps += actions.pressed(Jump), slides += actions.pressed(Slide), two_slides += actions.pressed(SlideTwo), two_taps += actions.pressed(Two); }
    void fingers(std::vector<Finger> list, int frames = 1) { Moment m = empty(); m.fingers = std::move(list); for (int i = 0; i < frames; i++) read(m); }
    void key(InputEnum k) { Moment m = empty(); m.held = {k}, read(m); }
    void stick(float v) { Moment m = empty(); m.sticks = {{GPAD_LX, v}}, read(m); }
};
static void actions() {
    Hand h;
    h.key(K_SPACE), h.fingers({}), h.key(GPAD_A), h.fingers({}), h.fingers({{4, 500, 900}}, 3), h.fingers({});
    check(h.jumps == 3 && h.actions.place(Hand::Jump) && h.actions.place(Hand::Jump)->y == 900, "o mesmo pulo pela tecla, pelo controle e pelo dedo, que diz onde");
    h.fingers({});
    check(h.jumps == 3 && h.actions.released(Hand::Jump) && !h.actions.down(Hand::Jump) && !h.actions.place(Hand::Jump), "o toque vale um quadro só");
    h.fingers({{4, 500, 900}}, 40), h.fingers({});
    check(h.jumps == 3, "dedo que demora não é toque");
    Moment slow = h.empty();
    slow.seconds = 2, slow.fingers = {{4, 500, 900}}, h.read(slow), h.fingers({});
    check(h.jumps == 4, "o quadro demorado de antes do dedo encostar não conta");
    h.fingers({{4, 500, 900}}), slow.fingers.clear(), h.read(slow);
    check(h.jumps == 4, "segurar por dois segundos não é toque, nem num quadro só");
    check(slow.step() == .05f && h.empty().step() == h.empty().seconds, "o jogo anda pouco num quadro que travou");
    h.jumps = 3, h.fingers({});

    h.stick(.4f);
    const float half = h.actions.value(Hand::Walk);
    h.stick(-.4f);
    check(half == .4f && h.actions.value(Hand::Walk) == 0, "a alavanca anda conforme a força, e só para o lado dela");
    h.fingers({}), h.fingers({{1, 200, 900}}), h.fingers({{1, 230, 900}});
    check(h.actions.value(Hand::Walk) == 0 && !h.actions.drag.fingers, "um tremor do dedo não arrasta");
    h.fingers({{1, 296, 900}});
    check(h.actions.value(Hand::Walk) == .5f && h.actions.drag.fingers == 1 && h.actions.drag.moved.x == 66 && h.actions.drag.from.x == 200, "meio caminho do dedo é meia força");
    h.fingers({{1, 900, 900}});
    check(h.actions.value(Hand::Walk) == 1, "a força não passa de um");
    h.fingers({}), h.fingers({});
    check(h.jumps == 3 && h.actions.value(Hand::Walk) == 0 && !h.slides, "arrastar não pula, soltar para, e para a direita não é para a esquerda");

    for (int i = 0; i < 6; i++) h.fingers({{1, 800.f - 60 * float(i), 900.f + 8 * float(i)}});
    h.fingers({}), h.fingers({});
    check(h.slides == 1, "deslizar para a esquerda, uma vez");
    for (int i = 0; i < 60; i++) h.fingers({{1, 800.f - 6 * float(i), 900}});
    h.fingers({});
    check(h.slides == 1, "arrastar devagar não desliza");

    h.fingers({{1, 300, 900}}, 2), h.fingers({{1, 300, 900}, {2, 700, 900}}, 3), h.fingers({{2, 700, 900}}), h.fingers({}), h.fingers({});
    check(h.two_taps == 1 && h.jumps == 3, "dois dedos tocam juntos, e não contam como um");
    h.fingers({{1, 300, 900}}, 3), h.fingers({{2, 700, 900}});
    const bool first = h.jumps == 4 && h.actions.place(Hand::Jump)->x == 300;
    h.fingers({}), h.fingers({});
    check(first && h.jumps == 5 && h.two_taps == 1, "um polegar logo depois do outro, sem quadro vazio no meio, são dois toques");
    h.jumps = 3;
    for (int i = 0; i < 6; i++) h.fingers({{1, 300, 1500.f - 60 * float(i)}, {2, 700, 1500.f - 60 * float(i)}});
    h.fingers({{2, 700, 1200}}), h.fingers({}), h.fingers({});
    check(h.two_slides == 1 && h.slides == 1 && h.jumps == 3, "dois dedos deslizam para cima, mesmo se um sai antes");
    h.fingers({{1, 400, 900}, {2, 600, 900}}), h.fingers({{1, 300, 900}, {2, 700, 900}});
    check(h.actions.drag.fingers == 2 && h.actions.drag.spread == 2 && h.actions.drag.moved.x == 0 && h.actions.drag.at.x == 500, "afastar os dedos aumenta, sem arrastar");
    h.fingers({{2, 700, 900}});
    check(h.actions.drag.fingers == 2 && h.actions.drag.moved.x == 0 && h.actions.drag.spread == 1, "tirar um dos dedos não dá salto");
    h.fingers({}), h.fingers({});

    h.fingers({{1, 300, 900}}), h.fingers({{1, 400, 900}}), h.fingers({{1, 500, 900}, {2, 900, 900}});
    check(h.actions.drag.fingers == 2 && h.actions.drag.spread == 1 && h.actions.drag.moved.x == 100, "o segundo dedo que chega no meio não dá salto");
    h.fingers({}), h.fingers({});

    h.fingers({{1, 950, 1850}}), h.fingers({{1, 100, 1850}});
    check(h.actions.down(Hand::Fire) && h.actions.place(Hand::Fire)->x == 100 && !h.actions.drag.fingers, "o botão da tela vale até o dedo sair dela, e não arrasta nada");
    h.fingers({{1, 100, 1850}, {2, 300, 900}}, 3), h.fingers({{1, 100, 1850}});
    check(h.jumps == 4 && h.actions.down(Hand::Fire), "com um dedo no botão, o outro ainda toca");
    h.fingers({}), h.fingers({{1, 500, 900}}, 2);
    Moment gone = h.empty();
    gone.lost = true, gone.held = {K_SPACE}, h.read(gone), h.fingers({});
    check(h.jumps == 4 && !h.actions.down(Hand::Fire), "perder a vez solta tudo, sem contar como toque");
    h.fingers({{1, 200, 900}}), h.fingers({{1, 400, 900}});
    gone.fingers = {{1, 400, 900}}, h.read(gone);
    const bool stopped = !h.actions.drag.fingers;
    h.fingers({{1, 400, 900}});
    check(stopped && !h.actions.drag.fingers, "e o arrasto do meio não continua depois");
}
// Os dedos como o sistema os conta, um aviso por vez, com número que se repete.
static void touches() {
    Touches t;
    bool lost = false;
    t.down(0, 10, 20), t.move(0, 12, 20), t.up(0);
    auto now = t.take(lost);
    check(now.size() == 1 && now[0].x == 12 && t.take(lost).empty(), "o dedo que encosta e sai entre dois quadros aparece num deles");
    t.down(0, 1, 1), t.up(0), t.down(0, 490, 1), t.move(0, 500, 1), t.down(1, 7, 7);
    const auto first = t.take(lost);
    now = t.take(lost);
    check(first.size() == 1 && first[0].x == 1 && now.size() == 2 && now[0].id != first[0].id && now[0].x == 500 && now[1].id != now[0].id, "o mesmo número, de novo no mesmo quadro, é outro dedo, e fica para o seguinte");
    t.move(0, 600, 1);
    const auto later = t.take(lost);
    check(later.size() == 2 && later[0].id == now[0].id && later[0].x == 600 && later[1].x == 7 && !lost, "e quem fica continua o mesmo, onde está agora");
    t.cancel();
    check(t.take(lost).empty() && lost && t.take(lost).empty() && !lost, "o gesto que o sistema toma para ele acaba, e avisa uma vez só");

    Hand h;
    const auto pass = [&] { Moment m = h.empty(); m.fingers = t.take(m.lost), h.read(m); };
    for (int i = 0; i < 3; i++) t.down(0, 300, 900), t.up(0), pass();
    pass();
    check(h.jumps == 3, "três toques em três quadros são três pulos");
    for (int i = 0; i < 3; i++) t.down(0, 300, 900), t.up(0);
    for (int i = 0; i < 5; i++) pass();
    check(h.jumps == 6 && !h.two_taps, "e três no mesmo quadro também, um depois do outro");
    t.down(0, 300, 900), t.cancel(), t.down(0, 300, 900), t.up(0), pass(), pass(), pass();
    check(h.jumps == 7, "o toque que vem logo depois do gesto tomado não se perde");
    t.down(0, 300, 900), t.down(1, 700, 900), t.up(0), t.up(1), pass(), pass(), pass();
    check(h.jumps == 7 && h.two_taps == 1, "dois dedos juntos continuam juntos");
}

static void recordings() {
    Moment a, b;
    a.seconds = 1 / 60.f, a.width = 1080, a.height = 2400, a.mm = 16.1f, a.held = {K_W, GPAD_A}, a.sticks = {{GPAD_LX, -.337f}}, a.fingers = {{0, 512.25f, 900}, {2000000007, 1, 2}};
    b = a, b.seconds = .1f, b.held.clear(), b.sticks.clear(), b.fingers.clear(), b.look = {-3.5f, 2}, b.lost = true;
    const std::string text = MomentsHeader + write_moment(a, {}) + write_moment(b, a);
    std::vector<Moment> list;
    std::string why;
    const bool ok = read_moments(text, list, why) && list.size() == 2;
    check(ok && list[0].seconds == a.seconds && list[0].held == a.held && list[0].sticks[0].value == a.sticks[0].value && list[0].fingers[0].x == 512.25f && list[0].fingers[1].id == 2000000007 && list[0].mm == a.mm, "o momento gravado volta igual, até a última casa");
    check(ok && list[1].width == 1080 && list[1].look.x == -3.5f && list[1].lost && list[1].held.empty() && MomentsHeader + write_moment(list[0], {}) + write_moment(list[1], list[0]) == text, "a tela só se repete quando muda");
    const std::string head = std::string(MomentsHeader) + "0.1 tela 800 600 4";
    check(read_moments(head + "\n", list, why), "uma linha curta serve");
    for (const char* bad : {" tecla K_NADA", " dedo 1 2", " dedo 1 2 nan", " dedo 1 2 3 dedo 1 4 5", " pulo", " eixo GPAD_LX", " eixo K_A 1", " eixo GPAD_LX 7", " dedo 9999999999 2 3", " tela 0 0 4", " dedo 1 2 3x"}) check(!read_moments(head + bad + "\n", list, why) && why.find("linha 2") != std::string::npos && list.empty(), bad);
    check(!read_moments("0.1 tela 800 600 4\n", list, why) && !read_moments(std::string(MomentsHeader) + "0.1\n", list, why) && !read_moments(std::string(MomentsHeader) + "-1 tela 800 600 4\n", list, why), "sem cabeçalho, sem tela ou com tempo negativo, recusa");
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
    const char* r[] = {"jogo", "--gravar", "toques.txt"};
    Options recorded;
    check(read_options(3, const_cast<char**>(r), recorded).empty() && recorded.record == (std::filesystem::current_path() / "toques.txt").string(), "a gravação fica onde se pediu, mesmo mudando de pasta");
    const char* b[] = {"jogo", "--tela", "grande"};
    Options p;
    check(read_options(3, const_cast<char**>(b), p).empty() && p.width == 1920 && !p.headless, "tela sem medida não muda nada");
    const char* c[] = {"jogo", "--tela", "99999x10"};
    check(read_options(3, const_cast<char**>(c), p).empty() && p.width == 1920, "tela maior que a placa aguenta não muda nada");
}

int main(int argc, char** argv) {
    images(), image_files(), letters(), actions(), touches(), recordings(), options();
    if (argc > 1) brushes(argv[1]);
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
