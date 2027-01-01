// SPDX-License-Identifier: MIT
// As contas das imagens 2D, sem placa de vídeo: o pedaço da folha, a câmera, o encaixe em ponto inteiro, a ordem das camadas e os lotes.
#include <cmath>
#include <cstdio>
#include <cstring>

#include "atelie/sprites.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const char* what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what); }
static bool near(float a, float b, float slack = 1e-3f) { return std::fabs(a - b) <= slack; }
static bool same(Region a, Region b) { return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h; }
static const std::vector<Sheet> Sheets = {{64, 64, Filter::Point}, {128, 32, Filter::Linear}};
static constexpr int W = 640, H = 360;

static void pieces() {
    check(same(cell(0, 4, 16, 16), {0, 0, 16, 16}) && same(cell(5, 4, 16, 16), {16, 16, 16, 16}) && same(cell(7, 4, 16, 24), {48, 24, 16, 24}), "o pedaço de uma folha em grade é contado da esquerda para a direita e de cima para baixo");
    check(same(cell(5, 4, 16, 16, 1, 2), {19, 19, 16, 16}), "a beira e o espaço entre os vizinhos entram na conta");
    Sprites s;
    s.list = {{.image = 0, .region = {16, 32, 16, 16}}, {.image = 0, .region = {16, 32, 16, 16}, .flip_x = true, .flip_y = true}, {.image = 1}};
    s.arrange({}, Sheets, W, H);
    const auto on = [&](size_t i, float a, float b, float c, float d) { const float* u = s.quads[i].on_sheet; return near(u[0], a) && near(u[1], b) && near(u[2], c) && near(u[3], d); };
    check(s.quads.size() == 3 && on(0, .25f, .5f, .5f, .75f), "o pedaço chega à placa como parte da folha, de 0 a 1");
    check(on(1, .5f, .75f, .25f, .5f), "espelhada, a leitura troca de lado");
    check(on(2, 0, 0, 1, 1) && near(s.quads[2].corners[2] - s.quads[2].corners[0], 128) && near(s.quads[2].corners[5] - s.quads[2].corners[1], 32), "sem pedaço nem tamanho, é a imagem inteira, do tamanho dela");
    check(near(s.quads[0].texel[0], 1 / 64.f) && near(s.quads[2].texel[0], 1 / 128.f) && near(s.quads[2].texel[1], 1 / 32.f), "cada uma leva o tamanho de um ponto da sua folha");
}

static void camera() {
    Camera2D c{.at = {37.5f, -12}, .zoom = 2.5f, .turn = 30};
    const Layer world, far{.parallax = {.5f, .25f}, .offset = {7, 3}};
    for (const Layer& l : {world, far}) {
        const Vec2 p{123.25f, -40.5f}, back = c.to_scene(c.to_screen(p, l, W, H), l, W, H);
        check(near(back.x, p.x, .01f) && near(back.y, p.y, .01f), "da cena para a tela e de volta dá o mesmo ponto");
    }
    const Vec2 middle = c.to_screen(c.at, world, W, H);
    check(near(middle.x, W / 2.f) && near(middle.y, H / 2.f), "o ponto para onde a câmera olha fica no meio da tela");
    c = {.zoom = 3};
    const Vec2 a = c.to_screen({0, 0}, world, W, H), b = c.to_screen({10, 0}, world, W, H);
    check(near(b.x - a.x, 30) && near(b.y, a.y), "o zoom diz quantos pontos da tela vale um ponto da cena");
    c = {.turn = 90};
    const Vec2 up = c.to_screen({20, 0}, world, W, H);
    check(near(up.x, W / 2.f, .01f) && near(up.y, H / 2.f - 20, .01f), "a câmera gira de x para y, e o que ela vê gira ao contrário");
    check(Camera2D{.zoom = 2}.whole() && Camera2D{.zoom = 3, .turn = 360}.whole() && !Camera2D{.zoom = 2.5f}.whole() && !Camera2D{.zoom = 2, .turn = 10}.whole(), "só o zoom inteiro e sem giro encaixa");
    c = {.points_per_metre = 32};
    check(near(c.points({2, 1.5f}).x, 64) && near(c.points({2, 1.5f}).y, 48) && near(c.metres({64, 48}).x, 2) && near(c.metres({64, 48}).y, 1.5f), "o projeto diz quantos pontos valem um metro");
    check(Camera2D::fit(1080, 180) == 6 && Camera2D::fit(1000, 180) == 5 && Camera2D::fit(100, 180) == 1, "o maior zoom inteiro em que a cena cabe na tela");
}

// Duas imagens a uma distância quebrada, e a câmera andando de pouquinho: com zoom inteiro, tudo cai em ponto inteiro e nada muda de tamanho nem de distância.
static void fitting() {
    Sprites s;
    const int far = s.add_layer({.name = "longe", .order = -1, .parallax = {.5f, .5f}});
    s.list = {{.at = {-30, 0}, .size = {16, 16}}, {.at = {10.5f, 3.25f}, .size = {16, 16}}, {.image = 1, .layer = far, .at = {3.3f, 0}, .size = {16, 16}}};
    bool whole = true, steady = true, sized = true, moved = false;
    float apart = 0, first = 0;
    for (int step = 0; step <= 100; step++) {
        const Camera2D c{.at = {float(step) * .07f, float(step) * .03f}, .zoom = 3};
        s.arrange(c, Sheets, W, H);
        if (s.quads.size() != 3) { whole = false; break; }
        for (const auto& q : s.quads) {
            for (float v : q.corners) whole = whole && v == std::floor(v);
            sized = sized && q.corners[2] - q.corners[0] == 48 && q.corners[5] - q.corners[1] == 48;
        }
        const float now = s.quads[2].corners[0] - s.quads[1].corners[0];    // a camada de longe vai antes: [1] e [2] são as duas do mundo
        if (step == 0) apart = now, first = s.quads[1].corners[0];
        steady = steady && now == apart, moved = moved || s.quads[1].corners[0] != first;
    }
    check(whole, "com zoom inteiro, todo canto cai em ponto inteiro da tela");
    check(sized, "e a imagem tem sempre o mesmo tamanho");
    check(steady && moved, "a câmera anda, e duas imagens da mesma camada não mudam de distância uma da outra");
    Camera2D c{.at = {.37f, .11f}, .zoom = 3, .snap = false};
    s.arrange(c, Sheets, W, H);
    check(s.quads[1].corners[0] != std::floor(s.quads[1].corners[0]), "sem o encaixe, a imagem desliza entre os pontos");
    c = {.at = {.37f, .11f}, .zoom = 2.5f};
    s.arrange(c, Sheets, W, H);
    check(s.quads[1].corners[0] != std::floor(s.quads[1].corners[0]), "com zoom quebrado não há o que encaixar");
    c = {.zoom = 2};
    s.list = {{.at = {0, 0}, .size = {16, 16}, .turn = 30}};
    s.arrange(c, Sheets, W, H);
    check(s.quads[0].corners[0] != std::floor(s.quads[0].corners[0]), "a imagem girada não é encaixada: sairia torta");
}

static void layers() {
    Sprites s;
    const int far = s.add_layer({.name = "longe", .parallax = {.5f, 0}}), fixed = s.add_layer({.name = "tela", .parallax = {0, 0}}), pushed = s.add_layer({.name = "empurrada", .offset = {10, -5}});
    check(s.find_layer("longe") == far && s.find_layer("tela") == fixed && s.find_layer("nada") == -1 && s.layers.size() == 4, "a camada se acha pelo nome");
    s.list = {{.layer = 0, .size = {8, 8}}, {.layer = far, .size = {8, 8}}, {.layer = fixed, .size = {8, 8}}, {.layer = pushed, .size = {8, 8}}};
    s.arrange({.zoom = 2}, Sheets, W, H);
    const auto before = s.quads;
    s.arrange({.at = {100, 50}, .zoom = 2}, Sheets, W, H);
    const auto walked = [&](size_t i, int k) { return s.quads[i].corners[k] - before[i].corners[k]; };
    check(walked(0, 0) == -200 && walked(0, 1) == -100, "a camada do mundo anda o que a câmera anda, vezes o zoom");
    check(walked(1, 0) == -100 && walked(1, 1) == 0, "a de longe anda a metade, e só para o lado em que acompanha");
    check(walked(2, 0) == 0 && walked(2, 1) == 0, "a que não acompanha fica presa na tela");
    check(before[3].corners[0] - before[0].corners[0] == 20 && before[3].corners[1] - before[0].corners[1] == -10, "o deslocamento próprio empurra a camada inteira");
}

// A cor guarda de qual imagem veio cada uma: vermelho é a camada, verde e azul o número dela na lista.
static void order() {
    Sprites s;
    const int back = 0, front = s.add_layer({.name = "frente", .order = 5}), middle = s.add_layer({.name = "meio", .order = 2}), last = s.add_layer({.name = "também na frente", .order = 5});
    const auto put = [&](int layer, int image, float order = 0) {
        const size_t n = s.list.size();
        s.list.push_back({.image = image, .layer = layer, .size = {4, 4}, .color = {float(layer) / 255, float(n / 256) / 255, float(n % 256) / 255, 1}, .order = order});
    };
    for (int i = 0; i < 10000; i++) put(i % 4, i / 4 % 2);
    s.arrange({}, Sheets, W, H);
    const auto layer_of = [&](size_t i) { return int(s.quads[i].color[0]); };
    const auto number_of = [&](size_t i) { return int(s.quads[i].color[1]) * 256 + int(s.quads[i].color[2]); };
    const int rank[4] = {0, 2, 1, 3};                       // fundo, meio, frente e a outra da frente, que foi posta depois
    bool ordered = s.quads.size() == 10000, kept = true;
    for (size_t i = 1; i < s.quads.size() && ordered; i++) {
        ordered = rank[layer_of(i - 1)] <= rank[layer_of(i)];
        if (layer_of(i - 1) == layer_of(i) && s.quads[i - 1].texel[0] == s.quads[i].texel[0]) kept = kept && number_of(i - 1) < number_of(i);
    }
    check(ordered && layer_of(0) == back && layer_of(9999) == last, "dez mil imagens: as camadas vão de trás para a frente, e as de mesma ordem como foram postas");
    check(kept, "na mesma camada e na mesma folha, vale a ordem da lista");
    check(s.batches.size() == 8 && s.count.draws == 8 && s.count.seen == 10000, "dez mil imagens em quatro camadas e duas folhas são oito desenhos");
    size_t covered = 0;
    bool whole = true;
    for (const auto& b : s.batches) {
        whole = whole && b.first == covered;
        for (uint32_t i = b.first; i < b.first + b.count; i++) whole = whole && (s.quads[i].texel[0] == 1 / 64.f) == (b.image == 0);
        covered += b.count;
    }
    check(whole && covered == 10000, "cada desenho é um trecho seguido, de uma folha só, e juntos cobrem tudo");

    s.list.clear();
    put(middle, 0, 3), put(middle, 0, -1), put(middle, 1, 0), put(middle, 0, 0), put(front, 0, -9);
    s.arrange({}, Sheets, W, H);
    check(s.quads.size() == 5 && number_of(0) == 1 && number_of(1) == 3 && number_of(2) == 2 && number_of(3) == 0 && number_of(4) == 4, "dentro da camada, `order` decide quem fica na frente, e nunca passa de uma camada para outra");
    check(s.batches.size() == 3, "quem pede ordem entre folhas diferentes paga em desenhos, e só ele");
}

static void seen() {
    Sprites s;
    const int hidden = s.add_layer({.name = "escondida", .visible = false}), faint = s.add_layer({.name = "apagada", .opacity = .5f});
    s.list = {{.at = {0, 0}, .size = {16, 16}},                             // no meio
              {.at = {-W / 2.f - 7, 0}, .size = {16, 16}},                  // metade para fora
              {.at = {-W / 2.f - 8, 0}, .size = {16, 16}},                  // encostada por fora
              {.at = {0, 5000}, .size = {16, 16}},                          // longe
              {.layer = hidden, .size = {16, 16}}, {.size = {16, 16}, .color = {1, 1, 1, 0}}, {.image = 7, .size = {16, 16}}, {.image = -1, .size = {16, 16}}, {.layer = 9, .size = {16, 16}},
              {.layer = faint, .size = {16, 16}, .color = {1, .5f, 0, 1}}};
    s.arrange({}, Sheets, W, H);
    check(s.quads.size() == 3 && s.count.seen == 3, "só vai para a placa o que aparece: fora da tela, camada escondida, transparente de todo e número que não existe ficam");
    check(s.quads.size() == 3 && s.quads[2].color[0] == 255 && s.quads[2].color[1] == 128 && s.quads[2].color[2] == 0 && s.quads[2].color[3] == 128, "a cor chega inteira, e a camada meio apagada entra no alfa");
    s.list = {{.at = {0, 0}, .size = {20, 10}, .turn = 90}};
    s.arrange({.zoom = 2}, Sheets, W, H);
    const float* c = s.quads[0].corners;
    check(near(c[0], W / 2.f + 10, .01f) && near(c[1], H / 2.f - 20, .01f) && near(c[6], W / 2.f - 10, .01f) && near(c[7], H / 2.f + 20, .01f), "a imagem gira de x para y em volta do ponto de apoio");
    s.list = {{.at = {0, 0}, .size = {20, 10}, .anchor = {0, 0}}, {.at = {0, 0}, .size = {20, 10}, .anchor = {1, 1}}};
    s.arrange({}, Sheets, W, H);
    check(s.quads[0].corners[0] == W / 2.f && s.quads[0].corners[1] == H / 2.f && s.quads[1].corners[6] == W / 2.f && s.quads[1].corners[7] == H / 2.f, "o ponto de apoio diz que parte da imagem fica no lugar dela");
}

// Quem a câmera segue fica parado na tela enquanto os dois andam: o lugar dele e o da câmera viram ponto inteiro pela mesma regra. Com a camada
// arredondada de um jeito e o canto de outro, ele ia e voltava um ponto, mais ainda em tela de largura ímpar ou com imagem de lado ímpar.
static void following() {
    bool still = true, walked = false, sized = true;
    for (int width : {1600, 1601, 1920}) for (float zoom : {3.f, 4.f, 5.f, 6.f}) for (float side : {15.f, 16.f}) {
        Sprites s;
        const int shifted = s.add_layer({.name = "deslocada", .offset = {3.3f, 1.7f}});
        s.list = {{.size = {side, side}}, {.layer = shifted, .size = {side, 24}, .anchor = {.5f, 1}}, {.at = {40, 10}, .size = {16, 16}, .anchor = {0, 0}}};  // dois que andam e uma pedra
        Vec2 at = {};
        float first[2][8] = {}, stone = 0;
        for (int frame = 0; frame < 600; frame++, at.x += 70.f / 60, at.y -= 31.f / 60) {
            s.list[0].at = s.list[1].at = at;
            s.arrange({.at = at, .zoom = zoom}, Sheets, width, 901);
            if (s.quads.size() < 2) { still = false; break; }
            const float* const hero[2] = {s.quads.front().corners, s.quads.back().corners};                // a pedra, enquanto aparece, fica entre os dois
            if (frame == 0) memcpy(first[0], hero[0], 32), memcpy(first[1], hero[1], 32), stone = s.quads.size() > 2 ? s.quads[1].corners[0] : 0;
            still = still && !memcmp(first[0], hero[0], 32) && !memcmp(first[1], hero[1], 32);
            walked = walked || s.quads.size() < 3 || s.quads[1].corners[0] != stone;
        }
        sized = sized && first[0][2] - first[0][0] == side * zoom && first[1][5] - first[1][1] == 24 * zoom;
    }
    check(still, "quem a câmera segue não sai do lugar na tela, com tela e imagem de tamanho par ou ímpar");
    check(walked && sized, "o resto da cena anda, e quem é seguido tem o tamanho certo");
}

// O canto que dois azulejos vizinhos dividem tem de chegar igual à placa, bit a bit: é o que a faz pintar cada ponto uma vez só, sem fresta e sem dobra.
static void tiles() {
    bool joined = true;
    for (const Camera2D& c : {Camera2D{.at = {.37f, .61f}, .zoom = 1.37f, .turn = 17}, Camera2D{.at = {5.5f, 2.5f}, .zoom = 2}, Camera2D{.at = {.37f, .61f}, .zoom = 3}, Camera2D{.at = {.2f, .9f}, .zoom = 2.37f}, Camera2D{.at = {3.1f, 0}, .zoom = 3, .turn = 180}}) {
        Sprites s;
        for (int y = 0; y < 6; y++) for (int x = 0; x < 10; x++) s.list.push_back({.region = cell(5, 4, 16, 16), .at = {float(x * 16 - 80), float(y * 16 - 48)}, .anchor = {0, 0}});
        s.arrange(c, Sheets, W, H);
        if (s.quads.size() != 60) { joined = false; break; }
        const auto corner = [&](int x, int y, int which) { return s.quads[size_t(y * 10 + x)].corners + 2 * which; };
        for (int y = 0; y < 6; y++) for (int x = 0; x + 1 < 10; x++) joined = joined && !memcmp(corner(x, y, 1), corner(x + 1, y, 0), 8) && !memcmp(corner(x, y, 3), corner(x + 1, y, 2), 8);
        for (int y = 0; y + 1 < 6; y++) for (int x = 0; x < 10; x++) joined = joined && !memcmp(corner(x, y, 2), corner(x, y + 1, 0), 8) && !memcmp(corner(x, y, 3), corner(x, y + 1, 1), 8);
    }
    check(joined, "azulejos vizinhos dividem o mesmo canto, bit a bit, com qualquer zoom e giro");
}

int main() {
    pieces(), camera(), fitting(), following(), layers(), order(), seen(), tiles();
    printf("%d conferências, %d erro(s)\n", done, errors);
    return errors ? 1 : 0;
}
