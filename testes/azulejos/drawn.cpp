// SPDX-License-Identifier: MIT
// O mapa de azulejos na placa de vídeo, conferido ponto por ponto na foto: cada lugar com o azulejo que a borda pede, a folha com beira e espaço,
// as camadas, o que muda ao pintar e ao desfazer, e nenhuma costura entre vizinhos. Sem janela.
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "atelie/program.h"
#include "atelie/sprite_renderer.h"
#include "atelie/tilemap_commands.h"

using namespace atelie;
struct Rgb { int r, g, b; };
static bool like(Rgb a, Rgb b) { return a.r == b.r && a.g == b.g && a.b == b.b; }
// Uma cor para cada azulejo da folha de 8 × 4; nenhuma é preta, que é o fundo, nem a rosa do espaço entre eles.
static Rgb palette(int k) { return {40 + k % 8 * 25, 250 - k / 8 * 60, 40 + (k * 5 % 8) * 20}; }
static constexpr Rgb Black{0, 0, 0}, Pink{255, 0, 255};
static constexpr int Margin = 2, Gap = 3, Plain = 20, Other = 27;

class Drawn : public Program {
public:
    bool open() override {
        on_gpu.open(renderer, queue);
        // A beira e o espaço entre os azulejos são rosa: se aparecer rosa na foto, o pedaço foi lido do lugar errado.
        const int wide = 2 * Margin + 8 * 16 + 7 * Gap, tall = 2 * Margin + 4 * 16 + 3 * Gap;
        Pixels sheet{wide, tall, 4, std::vector<uint8_t>(size_t(wide * tall * 4), 255)};
        for (int y = 0; y < tall; y++) for (int x = 0; x < wide; x++) {
            const int i = (x - Margin) / (16 + Gap), j = (y - Margin) / (16 + Gap);
            const bool on = x >= Margin && y >= Margin && i < 8 && j < 4 && (x - Margin) % (16 + Gap) < 16 && (y - Margin) % (16 + Gap) < 16;
            const Rgb c = on ? palette(j * 8 + i) : Pink;
            uint8_t* p = &sheet.data[size_t(y * wide + x) * 4];
            p[0] = uint8_t(c.r), p[1] = uint8_t(c.g), p[2] = uint8_t(c.b);
        }
        tiles = on_gpu.add(sheet, Filter::Point);
        return tiles == 0 || fail("a folha não subiu");
    }
    void close() override { on_gpu.close(); }
    void add_shaders() override { on_gpu.add_shaders(); }
    void remove_shaders() override { on_gpu.remove_shaders(); }
    void add_targets(int w, int h) override { image = make_target(renderer, TinyImageFormat_R8G8B8A8_UNORM, w, h, "imagem pronta"); }
    void remove_targets() override { release(renderer, image); }
    void add_pipelines() override { on_gpu.add_pipelines(); }
    void remove_pipelines() override { on_gpu.remove_pipelines(); }
    RenderTarget* draw(Cmd* cmd, int frame) override {
        sprites.list.clear();
        shown = show(editor.map(), sprites, camera, width(), height(), tiles, origin);
        sprites.arrange(camera, on_gpu.sheets, width(), height());
        transition(cmd, {{image, RESOURCE_STATE_SHADER_RESOURCE, RESOURCE_STATE_RENDER_TARGET}}), bind_targets(cmd, {image}, LOAD_ACTION_CLEAR);
        on_gpu.draw(cmd, frame, sprites, width(), height());
        unbind_targets(cmd), transition(cmd, {{image, RESOURCE_STATE_RENDER_TARGET, RESOURCE_STATE_SHADER_RESOURCE}});
        return image;
    }
    int check(const std::vector<std::string>&) override {
        borders(), painting(), layers(), seamless(), large();
        printf("%d erro(s)\n", errors);
        return errors;
    }

private:
    void expect(bool ok, const char* what) { printf("%s %s\n", ok ? "certo:" : "ERRO:", what), errors += !ok; }
    void does(const std::string& line) { if (const Answer a = editor.run(line); !a.ok) printf("ERRO: %s → %s\n", line.c_str(), a.said.c_str()), errors++; }
    void shoot(const Camera2D& c) { camera = c, render(), shot = photo(); }
    Rgb at(int x, int y) const { const uint8_t* p = &shot[(size_t(y) * size_t(width()) + size_t(x)) * 3]; return {p[0], p[1], p[2]}; }
    // O mapa novo: folha de 8 colunas com beira e espaço, os 16 primeiros azulejos são o terreno, e o resto é solto.
    void fresh() {
        editor = MapEditor(), sprites = {}, origin = {};
        does("folha colunas=8 beira=2 espaco=3"), does("terreno numero=\"muro\" regra=\"lados\" primeiro=0"), does("camada numero=\"chao\""), does("camada numero=\"cima\" ordem=1");
    }
    // O lugar `x` `y` do mapa está inteiro de uma cor, com zoom inteiro e a câmera parada em `c`.
    bool whole(const Camera2D& c, int x, int y, Rgb color) const {
        const int z = int(c.zoom), left = width() / 2 + int((float(x * 16) + origin.x - c.at.x) * c.zoom), top = height() / 2 + int((float(y * 16) + origin.y - c.at.y) * c.zoom);
        for (int j = 0; j < 16 * z; j++) for (int i = 0; i < 16 * z; i++) if (!like(at(left + i, top + j), color)) return false;
        return true;
    }

    // Um bloco de muro e um muro sozinho: a cor de cada lugar diz qual azulejo foi escolhido, e tem de ser o que os vizinhos pedem.
    void borders() {
        fresh();
        does("pintar camada=\"chao\" em=[-3, -1] ate=[1, 1] terreno=\"muro\""), does("pintar camada=\"chao\" em=[3, 0] terreno=\"muro\"");
        const Camera2D c{.zoom = 3};
        shoot(c);
        const auto wall = [](int x, int y) { return (x >= -3 && x <= 1 && y >= -1 && y <= 1) || (x == 3 && y == 0); };
        bool right = true, empty = true;
        for (int y = -2; y <= 2; y++) for (int x = -4; x <= 4; x++) {
            if (wall(x, y)) right = right && whole(c, x, y, palette(wall(x, y - 1) + 2 * wall(x + 1, y) + 4 * wall(x, y + 1) + 8 * wall(x - 1, y)));
            else empty = empty && whole(c, x, y, Black);
        }
        expect(right, "cada lugar do muro aparece com o azulejo que os quatro lados dele pedem, tirado da folha com beira e espaço");
        expect(empty && shown == 16, "e o lugar vazio não desenha nada");
        origin = {-40, 24}, shoot({.at = {-40, 24}, .zoom = 3});
        expect(whole({.at = {-40, 24}, .zoom = 3}, 0, 0, palette(15)) && whole({.at = {-40, 24}, .zoom = 3}, 3, 0, palette(0)), "o mapa inteiro anda com o canto dele");
    }

    // Pintar um lugar muda a foto nele e nos vizinhos, e em mais nada; desfazer devolve a foto de antes, ponto por ponto.
    void painting() {
        fresh();
        does("pintar camada=\"chao\" em=[-3, -1] ate=[1, 1] terreno=\"muro\"");
        const Camera2D c{.zoom = 3};
        shoot(c);
        const std::vector<unsigned char> before = shot;
        does("pintar camada=\"chao\" em=[2, 0] terreno=\"muro\"");
        shoot(c);
        long inside = 0, outside = 0;
        for (int y = 0; y < height(); y++) for (int x = 0; x < width(); x++) {
            const size_t i = (size_t(y) * size_t(width()) + size_t(x)) * 3;
            if (shot[i] == before[i] && shot[i + 1] == before[i + 1] && shot[i + 2] == before[i + 2]) continue;
            const int cx = int(std::floor(float(x - width() / 2) / 48)), cy = int(std::floor(float(y - height() / 2) / 48));
            (cx >= 1 && cx <= 2 && cy == 0 ? inside : outside)++;
        }
        expect(inside == 2 * 48 * 48 && outside == 0 && whole(c, 2, 0, palette(8)) && whole(c, 1, 0, palette(1 + 2 + 4 + 8)) && whole(c, 1, 1, palette(1 + 8)), "pintar um lugar muda ele e o vizinho que encosta, e mais nada na foto");
        editor.undo(), shoot(c);
        expect(shot == before, "desfazer devolve a foto de antes, ponto por ponto");
        editor.redo(), does("apagar camada=\"chao\" em=[-1, 0]"), shoot(c);
        expect(whole(c, -1, 0, Black) && whole(c, -2, 0, palette(1 + 4 + 8)) && whole(c, -1, -1, palette(2 + 8)) && whole(c, 0, 0, palette(1 + 2 + 4)), "apagar um lugar abre a borda dos quatro em volta");
        does("preencher camada=\"chao\" em=[-1, 0] azulejo=20"), shoot(c);
        expect(whole(c, -1, 0, palette(Plain)) && whole(c, -2, 0, palette(1 + 4 + 8)) && whole(c, 3, 0, Black) && shown == 16, "o balde enche o buraco fechado, e só ele");
    }

    void layers() {
        fresh();
        does("pintar camada=\"chao\" em=[-2, -1] ate=[1, 0] azulejo=20"), does("pintar camada=\"cima\" em=[0, 0] ate=[1, 0] azulejo=27");
        const Camera2D c{.zoom = 3};
        shoot(c);
        expect(whole(c, -1, 0, palette(Plain)) && whole(c, 0, 0, palette(Other)) && whole(c, 1, 0, palette(Other)) && whole(c, 0, -1, palette(Plain)) && sprites.count.draws == 1, "a camada de cima cobre a de baixo, e as duas saem num desenho só");
        does("camada numero=\"cima\" visivel=false"), shoot(c);
        expect(whole(c, 0, 0, palette(Plain)) && shown == 8, "a camada escondida não aparece");
        does("camada numero=\"cima\" visivel=true"), does("camada numero=\"chao\" ordem=5"), sprites = {}, shoot(c);
        expect(whole(c, 0, 0, palette(Plain)) && whole(c, 1, 0, palette(Plain)), "quem diz qual fica na frente é a ordem da camada");
    }

    // Um chão de azulejos iguais. Dentro dele, qualquer ponto de outra cor é costura: preto é fresta entre dois vizinhos, e rosa é o espaço da
    // folha, lido por engano.
    void seamless() {
        fresh();
        does("pintar camada=\"chao\" em=[-6, -4] ate=[5, 3] azulejo=20");
        const Layer world;
        long wrong = 0, looked = 0;
        for (float zoom : {1.f, 2.f, 3.f, 1.5f, 2.37f, .5f}) for (float turn : {0.f, 17.f}) for (const Vec2 where : {Vec2{0, 0}, Vec2{.37f, .61f}, Vec2{5.5f, 2.5f}, Vec2{-.25f, .75f}}) {
            const Camera2D c{.at = where, .zoom = zoom, .turn = turn};
            shoot(c);
            const float edge = 1.5f / zoom;                 // o encaixe pode levar a beira meio ponto para um lado
            for (int y = 0; y < height(); y++) for (int x = 0; x < width(); x++) {
                const Vec2 p = c.to_scene({float(x) + .5f, float(y) + .5f}, world, width(), height());
                if (p.x < -96 + edge || p.x > 96 - edge || p.y < -64 + edge || p.y > 64 - edge) continue;
                looked++, wrong += !like(at(x, y), palette(Plain));
            }
        }
        char what[200];
        snprintf(what, sizeof what, "sem costura entre os azulejos em %ld pontos, com seis zooms, dois giros e quatro lugares da câmera (%ld errado(s))", looked, wrong);
        expect(looked > 100000 && wrong == 0, what);
    }

    // Um mapa maior que a tela: ela fica toda coberta, e para a lista vai só o que se vê.
    void large() {
        fresh();
        does("pintar camada=\"chao\" em=[-300, -300] ate=[299, 299] azulejo=20"), does("pintar camada=\"cima\" em=[-300, -300] ate=[299, 299] terreno=\"muro\"");
        does("camada numero=\"cima\" visivel=false");
        long bare = 0;
        size_t most = 0;
        for (const Camera2D& c : {Camera2D{.zoom = 2}, Camera2D{.at = {1234.5f, -987.25f}, .zoom = 1}, Camera2D{.at = {-4000, 4000}, .zoom = 1.3f, .turn = 40}}) {
            shoot(c), most = std::max(most, shown);
            for (int y = 0; y < height(); y++) for (int x = 0; x < width(); x++) bare += !like(at(x, y), palette(Plain));
        }
        char what[200];
        snprintf(what, sizeof what, "de um mapa de 360 mil azulejos, a tela fica coberta com no máximo %zu na lista (%ld ponto(s) sem azulejo)", most, bare);
        expect(bare == 0 && most > 300 && most < 2500, what);
        shoot({.at = {9000, 0}});
        expect(shown == 0 && like(at(width() / 2, height() / 2), Black), "longe do mapa, nada vai para a lista");
    }

    MapEditor editor;
    SpriteRenderer on_gpu;
    Sprites sprites;
    Camera2D camera;
    Vec2 origin;
    RenderTarget* image = nullptr;
    std::vector<unsigned char> shot;
    size_t shown = 0;
    int tiles = 0, errors = 0;
};

int main(int argc, char** argv) {
    Options o;
    o.name = "atelie-tiles", o.width = 480, o.height = 320, o.headless = true;
    read_options(argc, argv, o);
    static Drawn d;
    return run(argc, argv, d, o);
}
