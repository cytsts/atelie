// SPDX-License-Identifier: MIT
// Os efeitos 2D na placa de vídeo, conferidos na foto: a tela escura e o tom no ponto certo da conta, a câmera que treme o que se pediu, a chuva e a
// poeira que aparecem e somem, e o quadro certo do golpe por cima. Desligado, a foto é a mesma de antes, ponto por ponto. Sem janela.
#include <cstdio>
#include <cstdlib>

#include "atelie/effects.h"
#include "atelie/program.h"
#include "atelie/sprite_renderer.h"

using namespace atelie;
struct Rgb { int r, g, b; };
static bool like(Rgb a, Rgb b, int slack = 1) { return std::abs(a.r - b.r) <= slack && std::abs(a.g - b.g) <= slack && std::abs(a.b - b.b) <= slack; }
static constexpr float Step = 1 / 60.f;

class Drawn : public Program {
public:
    bool open() override {
        on_gpu.open(renderer, queue);
        Pixels strip{32, 16, 4, std::vector<uint8_t>(32 * 16 * 4, 255)};
        for (int y = 0; y < 16; y++) for (int x = 0; x < 32; x++) { uint8_t* p = &strip.data[size_t(y * 32 + x) * 4]; p[0] = x < 16 ? 250 : 20, p[1] = x < 16 ? 10 : 240, p[2] = 30; }
        art = on_gpu.add(Effects::picture(), Filter::Linear), blows = on_gpu.add(strip, Filter::Point), plain = on_gpu.add({1, 1, 4, {255, 255, 255, 255}}, Filter::Point);
        blow.grid = {.columns = 2, .w = 16, .h = 16}, blow.add("corte", {0, 1}, .1f, false);
        effects.strips = [this](const std::string&) { return Effects::Strip{&blow, blows}; };
        return true;
    }
    void close() override { on_gpu.close(); }
    void add_shaders() override { on_gpu.add_shaders(); }
    void remove_shaders() override { on_gpu.remove_shaders(); }
    void add_targets(int w, int h) override { image = make_target(renderer, TinyImageFormat_R8G8B8A8_UNORM, w, h, "imagem pronta"); }
    void remove_targets() override { release(renderer, image); }
    void add_pipelines() override { on_gpu.add_pipelines(); }
    void remove_pipelines() override { on_gpu.remove_pipelines(); }
    RenderTarget* draw(Cmd* cmd, int frame) override {
        camera = {.zoom = 2}, effects.aim(camera), sprites.list.clear();
        sprites.list.push_back({.image = plain, .size = {400, 400}, .color = {.4f, .6f, .8f, 1}});
        sprites.list.push_back({.image = plain, .at = {40, 0}, .size = {20, 20}, .color = {1, 1, 0, 1}, .order = 1});
        effects.draw(sprites, camera, width(), height(), art), sprites.arrange(camera, on_gpu.sheets, width(), height());
        transition(cmd, {{image, RESOURCE_STATE_SHADER_RESOURCE, RESOURCE_STATE_RENDER_TARGET}}), bind_targets(cmd, {image}, LOAD_ACTION_CLEAR);
        on_gpu.draw(cmd, frame, sprites, width(), height());
        unbind_targets(cmd), transition(cmd, {{image, RESOURCE_STATE_RENDER_TARGET, RESOURCE_STATE_SHADER_RESOURCE}});
        return image;
    }
    int check(const std::vector<std::string>&) override {
        const Rgb ground{102, 153, 204}, box{255, 255, 0};
        play("", 1);
        const auto before = shot;
        expect(like(around(0, 0), ground) && like(around(80, 0), box) && like(around(59, 0), ground), "sem efeito, a cena como ela é");
        play("escurecer(.5, 0)", 1);
        expect(like(around(0, 0), {51, 77, 102}) && like(around(80, 0), {128, 128, 0}) && like(at(0, 0), {51, 77, 102}) && like(at(width() - 1, height() - 1), {51, 77, 102}), "meio escura, até os cantos");
        play("escurecer(1, 0)", 1);
        expect(like(around(80, 0), {0, 0, 0}, 0) && like(at(0, height() - 1), {0, 0, 0}, 0), "escura de todo, não se vê nada");
        play("tom({.5, 1, .25}, 0)", 1);
        expect(like(around(0, 0), {51, 153, 51}) && like(around(80, 0), {128, 255, 0}), "o tom multiplica cada cor da cena");
        play("golpe('corte', {-40, 0})\ntom({.5, .5, .5}, 0)", 1);
        expect(like(around(-80, 0), {250, 10, 30}) && like(around(-95, 15), {250, 10, 30}) && like(around(-98, 0), {51, 77, 102}), "o golpe aparece inteiro por cima, e brilha no escuro do tom");
        step(7);
        expect(like(around(-80, 0), {20, 240, 30}), "e passa ao quadro seguinte com o tempo");
        step(10);
        expect(like(around(-80, 0), {51, 77, 102}), "no fim, some");

        bool moved = false, right = true;
        play("tremer(8, 1)", 1);
        for (int i = 0; i < 20; i++) {
            step(1);
            Camera2D c;
            effects.aim(c);
            const int by = -int(std::floor(2 * c.at.x + .5f));  // a câmera vai para um lado, e a cena para o outro, em ponto inteiro da tela
            moved |= std::abs(by) > 4, right &= like(around(float(61 + by), 0), box) && like(around(float(98 + by), 0), box) && like(around(float(58 + by), 0), ground) && like(around(float(101 + by), 0), ground);
        }
        expect(moved && right, "a tela treme: a cena anda o que a conta diz");
        step(60);
        expect(shot == before, "e volta ao lugar, ponto por ponto");

        play("chuva(1, 0)", 10);
        const double wet = changed(before);
        const auto rainy = shot;
        play("chuva(1, 0)", 10);
        expect(wet > .5 && wet < 20 && shot == rainy, "chove, sem tapar a cena, e a mesma semente dá a mesma foto");
        step(1);
        expect(changed(rainy) > .3, "a chuva cai");
        play("poeira({0, 0}, 40)", 6);
        const double dusty = changed(before);
        expect(dusty > .1 && dusty < 20 && like(at(4, 4), ground, 0), "a poeira sobe onde se pediu");
        step(60);
        expect(shot == before, "e assenta");

        for (const char* name : {"chuva", "poeira", "tremer", "golpe"}) effects.turn(name, false);
        play("chuva(1, 0)\npoeira({0, 0}, 40)\ntremer(8, 1)\ngolpe('corte', {-40, 0})", 5);
        expect(shot == before, "desligados, a foto é a de antes, ponto por ponto");
        printf("%d erro(s)\n", errors);
        return errors;
    }

private:
    void expect(bool ok, const char* what) { printf("%s %s\n", ok ? "certo:" : "ERRO:", what), errors += !ok; }
    void play(const char* text, int steps) {
        for (int i = 0; i < 40; i++) effects.before(Step), effects.after(Step);  // cada foto abre uma cena, e a tela só muda de uma vez a cada meio segundo
        Scene flat;
        flat.flat = true;
        editor = Editor(flat), effects.start(editor);
        std::vector<ScriptFunction> list;
        effects.offer(list);
        const auto script = lua_script(list);
        if (!script->load(text, "foto.lua")) expect(false, script->error()->say().c_str());
        step(steps);
    }
    void step(int times) { for (int i = 0; i < times; i++) effects.before(Step), effects.after(Step); render(), shot = photo(); }
    Rgb at(int x, int y) const { const uint8_t* p = &shot[(size_t(y) * size_t(width()) + size_t(x)) * 3]; return {p[0], p[1], p[2]}; }
    Rgb around(float dx, float dy) const { return at(width() / 2 + int(std::floor(dx)), height() / 2 + int(std::floor(dy))); }  // a partir do meio da tela
    double changed(const std::vector<unsigned char>& from) const {  // quantos por cento dos pontos mudaram
        size_t n = 0;
        for (size_t i = 0; i < shot.size(); i += 3) n += shot[i] != from[i] || shot[i + 1] != from[i + 1] || shot[i + 2] != from[i + 2];
        return 100. * double(n) / double(shot.size() / 3);
    }

    Editor editor;
    Effects effects;
    FrameSheet blow;
    SpriteRenderer on_gpu;
    Sprites sprites;
    Camera2D camera;
    RenderTarget* image = nullptr;
    std::vector<unsigned char> shot;
    int art = 0, blows = 0, plain = 0, errors = 0;
};

int main(int argc, char** argv) {
    Options o;
    o.name = "atelie-effects", o.width = 480, o.height = 320, o.headless = true;
    read_options(argc, argv, o);
    static Drawn d;
    return run(argc, argv, d, o);
}
