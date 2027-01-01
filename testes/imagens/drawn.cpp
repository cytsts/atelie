// SPDX-License-Identifier: MIT
// As imagens 2D na placa de vídeo, conferidas ponto por ponto na foto: recorte, espelho, giro, cor, camadas, paralaxe e câmera; a imagem que
// não treme nem borra quando a câmera anda; e a folha de azulejos sem costura. Sem janela.
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "atelie/program.h"
#include "atelie/sprite_renderer.h"

using namespace atelie;
struct Rgb { int r, g, b; };
static bool like(Rgb a, Rgb b, int slack = 0) { return std::abs(a.r - b.r) <= slack && std::abs(a.g - b.g) <= slack && std::abs(a.b - b.b) <= slack; }
// Dezesseis cores bem diferentes, uma para cada pedaço da folha de 4 × 4; nenhuma é preta, que é o fundo.
static Rgb palette(int k) { return {40 + k % 4 * 70, 250 - k / 4 * 60, 60 + (k * 7 % 4) * 60}; }
static constexpr Rgb Black{0, 0, 0}, White{255, 255, 255};

class Drawn : public Program {
public:
    bool open() override {
        on_gpu.open(renderer, queue);
        Pixels sheet{64, 64, 4, std::vector<uint8_t>(64 * 64 * 4, 255)}, checker{32, 32, 3, std::vector<uint8_t>(32 * 32 * 3)}, wide{128, 128, 3, std::vector<uint8_t>(128 * 128 * 3)};
        for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) { const Rgb c = palette(y / 16 * 4 + x / 16); uint8_t* p = &sheet.data[size_t(y * 64 + x) * 4]; p[0] = uint8_t(c.r), p[1] = uint8_t(c.g), p[2] = uint8_t(c.b); }
        for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) for (int k = 0; k < 3; k++) checker.data[size_t(y * 32 + x) * 3 + size_t(k)] = (x + y) % 2 ? 255 : 0;
        for (int y = 0; y < 128; y++) for (int x = 0; x < 128; x++) for (int k = 0; k < 3; k++) wide.data[size_t(y * 128 + x) * 3 + size_t(k)] = (x + y) % 2 ? 255 : 0;
        const Pixels white{1, 1, 4, {255, 255, 255, 255}}, half{1, 1, 4, {255, 0, 0, 128}};
        tiles[0] = on_gpu.add(sheet, Filter::Point), tiles[1] = on_gpu.add(sheet, Filter::Linear);
        checkers[0] = on_gpu.add(checker, Filter::Point), checkers[1] = on_gpu.add(checker, Filter::Linear), plain = on_gpu.add(white, Filter::Point);
        veil = on_gpu.add(half, Filter::Linear), fine = on_gpu.add(wide, Filter::Linear);
        return fine == 6 || fail("as folhas não subiram");
    }
    void close() override { on_gpu.close(); }
    void add_shaders() override { on_gpu.add_shaders(); }
    void remove_shaders() override { on_gpu.remove_shaders(); }
    void add_targets(int w, int h) override { image = make_target(renderer, TinyImageFormat_R8G8B8A8_UNORM, w, h, "imagem pronta"); }
    void remove_targets() override { release(renderer, image); }
    void add_pipelines() override { on_gpu.add_pipelines(); }
    void remove_pipelines() override { on_gpu.remove_pipelines(); }
    RenderTarget* draw(Cmd* cmd, int frame) override {
        sprites.arrange(camera, on_gpu.sheets, width(), height());
        transition(cmd, {{image, RESOURCE_STATE_SHADER_RESOURCE, RESOURCE_STATE_RENDER_TARGET}}), bind_targets(cmd, {image}, LOAD_ACTION_CLEAR);
        on_gpu.draw(cmd, frame, sprites, width(), height());
        unbind_targets(cmd), transition(cmd, {{image, RESOURCE_STATE_RENDER_TARGET, RESOURCE_STATE_SHADER_RESOURCE}});
        return image;
    }
    int check(const std::vector<std::string>&) override {
        cut_flip_turn_color(), layers(), steady(), sharp(), seamless(), many(), late();
        printf("%d erro(s)\n", errors);
        return errors;
    }

private:
    void expect(bool ok, const char* what) { printf("%s %s\n", ok ? "certo:" : "ERRO:", what), errors += !ok; }
    void shoot(const Camera2D& c = {}) { camera = c, render(), shot = photo(); }
    Rgb at(int x, int y) const { const uint8_t* p = &shot[(size_t(y) * size_t(width()) + size_t(x)) * 3]; return {p[0], p[1], p[2]}; }
    Rgb around(float dx, float dy) const { return at(width() / 2 + int(std::floor(dx)), height() / 2 + int(std::floor(dy))); }  // a partir do meio da tela
    bool filled(int x0, int y0, int x1, int y1, Rgb c, int slack = 0) const {                  // o retângulo todo de uma cor, a partir do meio da tela
        for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) if (!like(around(float(x), float(y)), c, slack)) return false;
        return true;
    }
    // Numa linha da tela, onde começa e onde acaba o que tem esta cor; -1 se não há.
    std::pair<int, int> run(int y, Rgb c) const {
        int first = -1, last = -1;
        for (int x = 0; x < width(); x++) if (like(at(x, y), c)) { if (first < 0) first = x; last = x; }
        return {first, last};
    }
    Sprite tile(int which, int number, Vec2 where) const { return {.image = tiles[which], .region = cell(number, 4, 16, 16), .at = where}; }

    void cut_flip_turn_color() {
        sprites = {};
        sprites.list = {tile(0, 6, {0, 0})};
        shoot({.zoom = 4});
        expect(filled(-32, -32, 32, 32, palette(6)) && like(around(-33, 0), Black) && like(around(32, 0), Black) && like(around(0, -33), Black) && like(around(0, 32), Black), "o pedaço da folha aparece inteiro, só ele, do tamanho que o zoom pede");
        const Sprite two{.image = tiles[0], .region = {0, 0, 32, 16}}, tall{.image = tiles[0], .region = {0, 0, 16, 32}};
        sprites.list = {two};
        shoot({.zoom = 4});
        const bool straight = filled(-64, -32, 0, 32, palette(0)) && filled(0, -32, 64, 32, palette(1));
        sprites.list[0].flip_x = true, shoot({.zoom = 4});
        expect(straight && filled(-64, -32, 0, 32, palette(1)) && filled(0, -32, 64, 32, palette(0)), "espelhada, a esquerda vai para a direita");
        sprites.list = {tall}, sprites.list[0].flip_y = true, shoot({.zoom = 4});
        expect(filled(-32, -64, 32, 0, palette(4)) && filled(-32, 0, 32, 64, palette(0)), "e, de cabeça para baixo, o de cima vai para baixo");
        sprites.list = {two}, sprites.list[0].turn = 90, shoot({.zoom = 4});
        expect(filled(-31, -63, 31, -1, palette(0)) && filled(-31, 1, 31, 63, palette(1)) && like(around(40, 0), Black), "girada um quarto de volta, de x para y, a esquerda vai para cima");
        sprites.list = {{.image = plain, .size = {20, 20}, .color = {.2f, .4f, .6f, 1}}, {.image = plain, .at = {40, 0}, .size = {20, 20}, .color = {1, 1, 1, .5f}}, {.image = veil, .at = {-40, 0}, .size = {20, 20}}};
        shoot({.zoom = 2});
        expect(like(around(0, 0), {51, 102, 153}) && like(around(80, 0), {128, 128, 128}, 1), "a cor multiplica a da imagem, e o alfa a deixa ver o fundo");
        expect(like(around(-80, 0), {128, 0, 0}, 1), "a imagem meio transparente também deixa");
        sprites.list = {{.image = tiles[0], .region = cell(3, 4, 16, 16), .at = {20, 0}}};
        shoot({.turn = 90});
        expect(like(around(0, -20), palette(3)) && like(around(20, 0), Black), "a câmera girada um quarto de volta põe em cima o que estava à direita");
        sprites.list = {{.image = tiles[0], .region = cell(3, 4, 16, 16)}};
        bool sized = true;
        for (int zoom : {1, 2, 5}) { shoot({.zoom = float(zoom)}); const auto [first, last] = run(height() / 2, palette(3)); sized = sized && last - first + 1 == 16 * zoom; }
        expect(sized, "com zoom 1, 2 e 5, dezesseis pontos da imagem ocupam 16, 32 e 80 da tela");
    }

    void layers() {
        sprites = {};
        const int back = sprites.add_layer({.name = "fundo", .order = 0}), front = sprites.add_layer({.name = "frente", .order = 1});
        sprites.list = {tile(0, 9, {0, 0}), tile(0, 2, {0, 0})};
        sprites.list[0].layer = front, sprites.list[1].layer = back, shoot({.zoom = 2});
        const bool over = like(around(0, 0), palette(9));
        sprites.layers[size_t(back)].order = 2, shoot({.zoom = 2});
        expect(over && like(around(0, 0), palette(2)), "a camada de ordem maior fica na frente, venha de onde vier na lista");
        sprites.layers[size_t(back)].visible = false, shoot({.zoom = 2});
        const bool hidden = like(around(0, 0), palette(9));
        sprites.layers[size_t(front)].visible = false, shoot({.zoom = 2});
        expect(hidden && like(around(0, 0), Black), "a camada escondida não aparece");
        sprites.layers[size_t(front)].visible = true, sprites.layers[size_t(front)].opacity = .5f, shoot({.zoom = 2});
        const Rgb whole = palette(9);
        expect(like(around(0, 0), {whole.r / 2, whole.g / 2, whole.b / 2}, 1), "meio apagada, deixa ver o fundo");
        sprites = {};
        sprites.list = {tile(0, 9, {0, 0}), tile(0, 2, {0, 0})};
        sprites.list[0].order = 1, shoot({.zoom = 2});
        expect(like(around(0, 0), palette(9)), "na mesma camada, quem tem `order` maior fica na frente");

        // A de longe anda a metade do que a câmera anda; a da tela não sai do lugar.
        sprites = {};
        const int far = sprites.add_layer({.name = "longe", .order = -1, .parallax = {.5f, .5f}}), fixed = sprites.add_layer({.name = "tela", .order = 9, .parallax = {0, 0}});
        sprites.list = {tile(0, 1, {0, -40}), tile(0, 2, {0, 0}), tile(0, 3, {0, 40})};
        sprites.list[0].layer = far, sprites.list[2].layer = fixed;
        const auto starts = [&](int row, int k) { return run(height() / 2 + row, palette(k)).first; };
        shoot({.zoom = 2});
        const int a = starts(-80, 1), b = starts(0, 2), c = starts(80, 3);
        shoot({.at = {30, 0}, .zoom = 2});
        expect(a > 0 && starts(0, 2) == b - 60 && starts(-80, 1) == a - 30 && starts(80, 3) == c, "paralaxe: a câmera anda 30, o mundo anda 60 pontos da tela, a camada de longe 30 e a presa na tela nenhum");
    }

    // A câmera anda de pouquinho: com zoom inteiro, cada imagem tem sempre o mesmo tamanho, e as duas da mesma camada a mesma distância.
    void steady() {
        sprites = {};
        const int far = sprites.add_layer({.name = "longe", .order = -1, .parallax = {.5f, .5f}});
        sprites.list = {tile(0, 1, {-30, -20}), tile(0, 2, {10.5f, -20.25f}), tile(0, 3, {3.3f, 20})};
        sprites.list[2].layer = far;
        bool sized = true, together = true, moved = false;
        int apart = 0, began = 0;
        for (int step = 0; step <= 60; step++) {
            shoot({.at = {float(step) * .05f, float(step) * .02f}, .zoom = 3});
            const auto one = run(height() / 2 - 60, palette(1)), two = run(height() / 2 - 60, palette(2)), three = run(height() / 2 + 60, palette(3));
            sized = sized && one.second - one.first == 47 && two.second - two.first == 47 && three.second - three.first == 47;
            if (step == 0) apart = two.first - one.first, began = one.first;
            together = together && two.first - one.first == apart, moved = moved || one.first != began;
        }
        expect(sized, "a câmera anda de pouquinho e nenhuma imagem muda de tamanho");
        expect(together && moved, "nem de distância da vizinha de camada: nada treme");
    }

    // O xadrez de um ponto é o pior caso: qualquer leitura entre dois pontos dele dá cinza.
    void sharp() {
        sprites = {};
        sprites.list = {{.image = checkers[1], .at = {-40, 0}}, {.image = checkers[0], .at = {40.37f, .2f}}};
        bool crisp = true, blocks = true;
        for (const Vec2 where : {Vec2{0, 0}, Vec2{.3f, .7f}, Vec2{7.45f, -3.55f}, Vec2{-.49f, .51f}}) {
            shoot({.at = where});
            const auto [first, last] = run(height() / 2, White);
            crisp = crisp && first > 0 && last - first > 60;
            for (int x = first; x <= last && crisp; x++) for (int y = -14; y < 14 && crisp; y++) { const Rgb c = at(x, height() / 2 + y); crisp = like(c, Black) || like(c, White); }
            shoot({.at = where, .zoom = 3});                // cada ponto do xadrez tem de virar um bloco de 3 × 3, inteiro
            const int row = height() / 2 - 20;
            int length = 0, lines = 0;
            for (int x = width() / 2 + 40; x < width(); x++) {  // só a de pixel art: a alisada, ampliada, é alisada mesmo
                const Rgb c = at(x, row);
                blocks = blocks && (like(c, Black) || like(c, White));
                if (like(c, White)) length++;
                else if (length) blocks = blocks && length == 3, length = 0, lines++;
            }
            blocks = blocks && lines == 16;
        }
        // De longe, cada ponto da tela junta vários do xadrez: tem de dar o cinza do meio, liso, e não um xadrez novo que muda com a câmera.
        sprites.list = {{.image = fine}};
        bool smooth = true;
        for (const Camera2D& c : {Camera2D{.zoom = .3f}, Camera2D{.at = {.7f, .4f}, .zoom = .3f}, Camera2D{.at = {3.3f, 1.1f}, .zoom = .45f}, Camera2D{.at = {1, 2}, .zoom = .3f, .turn = 30}}) {
            shoot(c);
            const int reach = int(64 * c.zoom * .7f);
            smooth = smooth && filled(-reach, -reach, reach, reach, {128, 128, 128}, 2);
        }
        expect(crisp, "a imagem alisada, com zoom 1, sai ponto por ponto como é, onde quer que a câmera esteja: nada borra");
        expect(blocks, "e a de pixel art, com zoom 3, tem cada ponto num bloco inteiro de 3 × 3");
        expect(smooth, "de longe, a alisada não faísca: o xadrez vira um cinza liso");
    }

    // Uma parede de azulejos iguais, tirados do meio de uma folha em que todos os vizinhos têm outra cor. Qualquer ponto de outra cor lá dentro é
    // costura: ou a leitura alcançou o vizinho na folha, ou ficou fresta entre dois azulejos.
    void seamless() {
        const Layer world;
        for (int which = 0; which < 2; which++) {
            sprites = {};
            for (int y = 0; y < 6; y++) for (int x = 0; x < 10; x++) sprites.list.push_back({.image = tiles[which], .region = cell(5, 4, 16, 16), .at = {float(x * 16 - 80), float(y * 16 - 48)}, .anchor = {0, 0}});
            long wrong = 0, looked = 0;
            for (float zoom : {1.f, 2.f, 3.f, 1.5f, 2.37f, .5f, .3f}) for (float turn : {0.f, 17.f}) for (const Vec2 where : {Vec2{0, 0}, Vec2{.37f, .61f}, Vec2{5.5f, 2.5f}, Vec2{-.25f, .75f}}) {
                const Camera2D c{.at = where, .zoom = zoom, .turn = turn};
                shoot(c);
                const float edge = 1.5f / zoom;             // o encaixe pode levar a beira meio ponto para um lado
                for (int y = 0; y < height(); y++) for (int x = 0; x < width(); x++) {
                    const Vec2 p = c.to_scene({float(x) + .5f, float(y) + .5f}, world, width(), height());
                    if (p.x < -80 + edge || p.x > 80 - edge || p.y < -48 + edge || p.y > 48 - edge) continue;
                    looked++, wrong += !like(at(x, y), palette(5), which);
                }
            }
            char what[200];
            snprintf(what, sizeof what, "folha de azulejos %s: sem costura em %ld pontos, com sete zooms, de perto e de longe, dois giros e quatro lugares da câmera (%ld errado(s))", which ? "alisada" : "de pixel art", looked, wrong);
            expect(looked > 100000 && wrong == 0, what);
        }
    }

    void many() {
        sprites = {};
        for (int k = 1; k < 5; k++) sprites.add_layer({.name = "camada " + std::to_string(k), .order = k, .parallax = {1 / float(k), 1}});
        for (int i = 0; i < 10000; i++) sprites.list.push_back({.image = tiles[i / 5 % 2], .layer = i % 5, .region = cell(i % 16, 4, 16, 16), .at = {float(i * 37 % 300 - 150), float(i * 91 % 180 - 90)}, .turn = float(i % 7) * 13});
        shoot();
        size_t lit = 0;
        for (size_t i = 0; i < shot.size(); i += 3) lit += shot[i] + shot[i + 1] + shot[i + 2] > 0;
        expect(sprites.count.seen == 10000 && sprites.count.draws == 10 && lit > size_t(width() * height() / 4), "dez mil imagens em cinco camadas, de duas folhas, saem em dez desenhos");
    }

    // A folha que chega com o programa já aberto, e a que não é imagem.
    void late() {
        const Pixels green{2, 2, 3, {0, 200, 0, 0, 200, 0, 0, 200, 0, 0, 200, 0}};
        const int more = on_gpu.add(green, Filter::Linear);
        sprites = {};
        sprites.list = {{.image = more, .size = {20, 20}}, tile(0, 6, {40, 0})};
        shoot();
        expect(more == 7 && like(around(0, 0), {0, 200, 0}, 1) && like(around(40, 0), palette(6)), "a folha que sobe depois aparece, e as de antes continuam");
        expect(on_gpu.add({}, Filter::Point) == -1 && on_gpu.add({2, 2, 4, {1, 2, 3}}, Filter::Point) == -1 && on_gpu.add_file("nao-ha.png", Filter::Point) == -1 && on_gpu.sheets.size() == 8, "o que não é imagem é recusado");
    }

    SpriteRenderer on_gpu;
    Sprites sprites;
    Camera2D camera;
    RenderTarget* image = nullptr;
    std::vector<unsigned char> shot;
    int tiles[2] = {}, checkers[2] = {}, plain = 0, veil = 0, fine = 0, errors = 0;
};

int main(int argc, char** argv) {
    Options o;
    o.name = "atelie-sprites", o.width = 480, o.height = 320, o.headless = true;
    read_options(argc, argv, o);
    static Drawn d;
    return run(argc, argv, d, o);
}
