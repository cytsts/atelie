// SPDX-License-Identifier: MIT
// O que se confere sem placa de vídeo nem janela.
#include <cmath>
#include <cstdio>
#include <filesystem>

#include "atelie/actions.h"
#include "atelie/base.h"
#include "atelie/compress.h"
#include "atelie/hidden.h"
#include "atelie/image.h"
#include "atelie/text_input.h"
#include "atelie/brush.h"
#include "atelie/program.h"
#include "atelie/keyboard.h"
#include "atelie/quality.h"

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
static void recordings() {
    Moment a, b;
    a.seconds = 1 / 60.f, a.width = 1080, a.height = 2400, a.mm = 16.1f, a.held = {K_W, GPAD_A}, a.sticks = {{GPAD_LX, -.337f}}, a.fingers = {{0, 512.25f, 900}, {2000000007, 1, 2}};
    b = a, b.seconds = .1f, b.held.clear(), b.sticks.clear(), b.fingers.clear(), b.look = {-3.5f, 2}, b.lost = true, a.cursor = Vec2{700.5f, 31};
    const std::string text = MomentsHeader + write_moment(a, {}) + write_moment(b, a);
    std::vector<Moment> list;
    std::string why;
    const bool ok = read_moments(text, list, why) && list.size() == 2;
    check(ok && list[0].seconds == a.seconds && list[0].held == a.held && list[0].sticks[0].value == a.sticks[0].value && list[0].fingers[0].x == 512.25f && list[0].fingers[1].id == 2000000007 && list[0].mm == a.mm && list[0].cursor && list[0].cursor->x == 700.5f && list[0].cursor->y == 31 && !list[1].cursor, "o momento gravado volta igual, até a última casa");
    check(ok && list[1].width == 1080 && list[1].look.x == -3.5f && list[1].lost && list[1].held.empty() && MomentsHeader + write_moment(list[0], {}) + write_moment(list[1], list[0]) == text, "a tela só se repete quando muda");
    const std::string head = std::string(MomentsHeader) + "0.1 tela 800 600 4";
    check(read_moments(head + "\n", list, why), "uma linha curta serve");
    for (const char* bad : {" tecla K_NADA", " dedo 1 2", " dedo 1 2 nan", " dedo 1 2 3 dedo 1 4 5", " pulo", " eixo GPAD_LX", " eixo K_A 1", " eixo GPAD_LX 7", " dedo 9999999999 2 3", " tela 0 0 4", " dedo 1 2 3x", " cursor 1", " cursor 1 nan"}) check(!read_moments(head + bad + "\n", list, why) && why.find("linha 2") != std::string::npos && list.empty(), bad);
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
    const char* n[] = {"jogo", "--nivel", "medio", "--nivel", "ultra"};
    check(!p.level && read_options(3, const_cast<char**>(n), p).empty() && p.level == Level::Medium && read_options(5, const_cast<char**>(n), p).empty() && p.level == Level::Medium, "o nível pedido vale, e o que não existe não muda nada");
    const char* c[] = {"jogo", "--tela", "99999x10"};
    check(read_options(3, const_cast<char**>(c), p).empty() && p.width == 1920, "tela maior que a placa aguenta não muda nada");
    const char* d[] = {"jogo", "--recorte", "0,60,0,30", "--recorte", "1,2,3", "--recorte", "-5,0,0,0"};
    check(read_options(7, const_cast<char**>(d), p).empty() && p.cut_left == 0 && p.cut_top == 60 && p.cut_right == 0 && p.cut_bottom == 30, "o recorte tem quatro medidas, e o que não serve não muda nada");
}

// O que está tapado, só com números: a caixa, onde ela cai na tela, a pirâmide de fundos e o julgamento.
static void hidden() {
    const auto about = [](float a, float b) { return std::fabs(a - b) < 1e-5f; };
    const auto at = [](Vec3 where) { Affine a; a.at = where; return a; };
    std::vector<Point> points(3);
    points[0].p = {-1, 2, 0}, points[1].p = {3, -2, 5}, points[2].p = {0, 0, 1};
    const Box around = box_of(points);
    check(around.low.x == -1 && around.low.y == -2 && around.low.z == 0 && around.high.x == 3 && around.high.y == 2 && around.high.z == 5 && box_of({}).high.x == 0, "a caixa guarda todos os pontos, e a de nada é vazia");

    const Sight s = sight({0, 0, 0}, {0, 2, 0}, 90, .1f, 800, 400);
    const Box cube{{-1, -1, -1}, {1, 1, 1}};
    const float edge = 1.f / 2048;
    Patch p;
    check(about(s.wide, 1) && about(s.tall, .5f) && about(s.front.y, 1) && about(s.right.x, 1) && about(s.up.z, 1), "quem olha para a frente tem a direita à direita e o alto em cima");
    check(project(cube, at({0, 10, 0}), s, p) && about(p.left, .5f - 1 / 18.f - edge) && about(p.right, .5f + 1 / 18.f + edge) && about(p.top, .5f - 1 / 9.f - edge) && about(p.bottom, .5f + 1 / 9.f + edge),
          "a caixa na frente cai no meio da tela, do tamanho que a face mais perto tem, com a folga");
    check(about(p.depth, .1f / (9 * .999f)) && p.depth > .1f / 9, "o fundo é o do canto mais perto, um pouco para cá");
    check(project(cube, at({0, 10, 4}), s, p) && p.bottom < .5f && project(cube, at({6, 10, 0}), s, p) && p.left > .5f, "o que está no alto cai em cima na tela, e o da direita, à direita");
    Affine big;
    big.x = {3, 0, 0}, big.at = {0, 10, 0};
    check(project(cube, big, s, p) && about(p.left, .5f - 3 / 18.f - edge), "a caixa acompanha a escala da peça");
    check(project(cube, at({500, 10, 0}), s, p) && p.left == 1 && p.right == 1, "fora da tela, o retângulo fica na beira");
    check(!project(cube, at({0, .5f, 0}), s, p) && !project(cube, at({0, -10, 0}), s, p), "a caixa que encosta em quem olha, ou está atrás, não se julga");

    const Pyramid wide = pyramid_for(1600, 900), odd = pyramid_for(960, 540), one = pyramid_for(1, 1);
    check(wide.width == 800 && wide.height == 450 && wide.levels.size() == 11 && odd.width == 480 && odd.height == 270 && odd.levels.size() == 10 && one.width == 1 && one.levels.size() == 1 && pyramid_for(5, 3).width == 3,
          "a pirâmide começa com a metade da tela, para cima, e tem níveis até um ponto só");
    check(wide.wide(10) == 1 && wide.tall(10) == 1 && wide.tall(9) == 1 && wide.wide(9) == 2, "o lado menor chega a um ponto antes e fica nele");

    std::vector<float> depth(6 * 3, .5f);                   // seis por três, com um ponto mais distante no canto
    depth[2 * 6 + 5] = .1f;
    const Pyramid small = build_pyramid(depth.data(), 6, 3);
    check(small.width == 3 && small.height == 2 && small.levels.size() == 3 && small.at(0, 2, 1) == .1f && small.at(0, 1, 1) == .5f && small.at(0, 2, 0) == .5f, "cada ponto do nível 0 guarda o mais distante de quatro da tela, e na beira ímpar, dos que há");
    check(small.at(1, 1, 0) == .1f && small.at(1, 0, 0) == .5f && small.at(2, 0, 0) == .1f, "cada nível guarda o mais distante do de baixo");
    std::vector<float> twice(6 * 3 * 2, .5f);
    twice[(1 * 6 + 0) * 2 + 1] = .2f;
    check(build_pyramid(twice.data(), 6, 3, 2).at(0, 0, 0) == .2f, "com várias amostras por ponto, vale a mais distante");

    const Pyramid eight = pyramid_for(16, 16);              // oito pontos de lado no nível 0
    const auto level = [&](float left, float right) { return cover({left, .1f, right, .2f, 1}, eight); };
    check(level(.2f, .3f).level == 0 && level(.2f, .6f).level == 2 && level(.2f, .6f).x1 == 1 && level(0, 1).level == 2 && level(.45f, .55f).level == 0, "o nível é o primeiro em que o retângulo não passa de dois pontos de lado");

    // Uma parede na metade esquerda da tela, a dez metros.
    constexpr int W = 100, H = 60;
    std::vector<float> scene(W * H, 0);
    for (int y = 0; y < H; y++) for (int x = 0; x < W / 2; x++) scene[size_t(y * W + x)] = .1f / 10;
    const Pyramid pyramid = build_pyramid(scene.data(), W, H);
    const Sight eye = sight({0, 0, 0}, {0, 1, 0}, 90, .1f, W, H);
    const auto hidden = [&](Vec3 where) { Patch patch; return project(cube, at(where), eye, patch) && covered(pyramid, patch); };
    check(hidden({-10, 20, 0}) && !hidden({-4, 6, 0}) && !hidden({10, 20, 0}) && !hidden({0, 20, 0}), "só some a caixa que está inteira atrás da parede: nem a da frente, nem a do lado, nem a que passa da quina");

    // Nunca some o que aparece: em telas de acaso, se a conta diz tapado, todo ponto da tela em que o retângulo encosta tem algo na frente.
    uint32_t seed = 3;
    const auto random = [&] { return float((seed = seed * 1664525u + 1013904223u) >> 8) / 16777216.f; };
    int judged = 0, wrong = 0;
    for (int round = 0; round < 40; round++) {
        const int w = 40 + int(random() * 90), h = 30 + int(random() * 60), samples = 1 + round % 2;
        std::vector<float> far(size_t(w * h * samples), round % 3 ? .3f : 0);
        for (int k = 0; k < 6; k++) {
            const int x0 = int(random() * float(w)), y0 = int(random() * float(h)), x1 = std::min(w, x0 + 1 + int(random() * float(w))), y1 = std::min(h, y0 + 1 + int(random() * float(h)));
            const float d = random();
            for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) for (int n = 0; n < samples; n++) far[size_t((y * w + x) * samples + n)] = n && k % 2 ? far[size_t((y * w + x) * samples + n)] : d;
        }
        const Pyramid made = build_pyramid(far.data(), w, h, samples);
        for (int k = 0; k < 200; k++) {
            Patch q{random(), random(), 0, 0, random()};
            q.right = std::min(1.f, q.left + random() * random()), q.bottom = std::min(1.f, q.top + random() * random());
            if (!covered(made, q)) continue;
            judged++;
            for (int y = int(q.top * float(h)); y <= std::min(h - 1, int(q.bottom * float(h))); y++) for (int x = int(q.left * float(w)); x <= std::min(w - 1, int(q.right * float(w))); x++)
                for (int n = 0; n < samples; n++) wrong += !(far[size_t((y * w + x) * samples + n)] > q.depth);
        }
    }
    check(judged > 300 && wrong == 0, "em telas de acaso, nada que aparece é dado como tapado");
}

static void levels() {
    Quality q;
    const Effect always{"sol", Level::Phone}, sometimes{"reflexo", Level::Medium}, rarely{"raios", Level::High};
    const PerLevel<int> grass{1, 5, 9};
    const auto at = [&](Level l) { q.level = l; return q.pick(grass) * 1000 + q.has(always) * 100 + q.has(sometimes) * 10 + q.has(rarely); };
    check(at(Level::Phone) == 1100 && at(Level::Medium) == 5110 && at(Level::High) == 9111, "cada nível tem os efeitos dele e os de baixo, e o valor dele");
    Level l = Level::High;
    check(!read_level("ultra", l) && !read_level("", l) && l == Level::High, "nível que não existe não muda nada");
    check(read_level("celular", l) && l == Level::Phone && read_level("medio", l) && l == Level::Medium && read_level("alto", l) && l == Level::High && read_level(name_of(Level::Medium), l) && l == Level::Medium, "lê os três, com e sem acento");
    check(q.wrong().empty() && q.limits.phone.scene == 1 && q.limits.medium.scene == 1 && q.limits.high.scene == 1, "os limites de partida servem, e só tem cena menor quem pede");
    const auto refused = [](Limits bad, const char* part) {
        Quality a, b, c;
        a.limits.phone = bad, b.limits.medium = bad, c.limits.high = bad;
        return a.wrong().find("celular") != std::string::npos && b.wrong().find("médio") != std::string::npos && c.wrong().find("alto") != std::string::npos && a.wrong().find(part) != std::string::npos;
    };
    check(refused({0, 1}, "teto") && refused({-60, 1}, "teto") && refused({5000, 1}, "teto") && refused({60, 0}, "cena") && refused({60, 2}, "cena") && refused({60, NAN}, "cena"), "nível sem teto, ou com cena impossível, é recusado pelo nome");

    // O teto, com um relógio de mentira: `work` é quanto o jogo gasta em cada quadro.
    const auto rate = [](int most, const std::vector<double>& work) {
        Quality r;
        r.limits.high = {most, 1};
        double now = 1000;
        for (int i = 0; i < 600; i++) now += work[size_t(i) % work.size()], now += r.rest(now);
        return 600 / (now - 1000);
    };
    const auto close = [](double a, double b) { return std::abs(a / b - 1) < .005; };
    check(close(rate(30, {.001}), 30.6) && close(rate(60, {.004, .009}), 61.2) && close(rate(240, {0}), 244.8), "o teto segura o jogo leve, com 2% de folga");
    check(close(rate(60, {.05}), 20), "e não atrasa o pesado");
    Quality late;
    late.limits.high = {50, 1}, late.rest(10), late.rest(10);
    check(late.rest(25) == 0 && late.rest(25.001) > .018, "depois de uma parada longa, os quadros não saem em fila para compensar");
}

int main(int argc, char** argv) {
    images(), image_files(), letters(), actions(), recordings(), options(), hidden(), levels();
    if (argc > 1) brushes(argv[1]);
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
