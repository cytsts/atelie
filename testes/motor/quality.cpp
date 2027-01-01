// SPDX-License-Identifier: MIT
// Os níveis de qualidade num programa de verdade. Sem janela, confere as telas, a ampliação e que os botões não mudam; com janela, conta quadros
// e o que se refaz, para `quality.py` conferir.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <type_traits>

#include "atelie/brush_renderer.h"
#include "atelie/panel.h"
#include "seen.h"

using namespace atelie;
// "Efeito sem nível é recusado": quem o esquece nem compila.
static_assert(!std::is_constructible_v<Effect, const char*> && std::is_constructible_v<Effect, const char*, Level>);
static_assert(!std::is_constructible_v<PerLevel<int>, int, int> && std::is_constructible_v<PerLevel<int>, int, int, int>);
static_assert(!std::is_default_constructible_v<Limits> && !std::is_constructible_v<Limits, int>);
template <class E> concept Measurable = requires(GpuClock c, E e) { c.measure(nullptr, e, [] {}); };
static_assert(Measurable<Effect> && !Measurable<const char*>);

static constexpr Effect Scene{"cena", Level::Phone}, Halo{"brilho", Level::Medium}, Rays{"raios", Level::High};
static constexpr int W = 640, H = 480;

class QualityTest : public Program {
public:
    float smallest = .5f;
    int most = 30;

    bool open() override {
        if (!brush.open({"Fonts/NotoSans-Regular.ttf"}) || !panel.open(renderer, "Fonts/NotoSans-Regular.ttf")) return fail("a letra não abriu");
        quality.limits.phone = {most, smallest}, on_gpu.open(renderer, brush), clock.open(renderer, queue, quality);
        return true;
    }
    void close() override { clock.close(), panel.close(), on_gpu.close(); }
    void add_shaders() override { on_gpu.add_shaders(), panel.add_shaders(); }
    void remove_shaders() override { panel.remove_shaders(), on_gpu.remove_shaders(); }
    void add_targets(int w, int h) override { image = make_target(renderer, TinyImageFormat_R8G8B8A8_UNORM, w, h, "cena"), wide = w, high = h, made++; }
    void remove_targets() override { release(renderer, image), removed++; }
    void add_pipelines() override { on_gpu.add_pipelines(), panel.add_pipelines(), joined++; }
    void remove_pipelines() override { panel.remove_pipelines(), on_gpu.remove_pipelines(); }

    void update(float dt) override {
        if ((elapsed += dt) > 200) quit();                  // se o teste morrer, o programa não fica aberto
        if (!ready && elapsed > .3f) ready = true, puts("PRONTO");
        panel.show(*this, dt, [&] {
            const ImVec2 corner = ImGui::GetCursorScreenPos();
            panel.quality(*this);
            if (!told) told = true, printf("primeiro %.0f %.0f\n", double(corner.x + ImGui::GetFontSize() / 2), double(corner.y + ImGui::GetFontSize() / 2));
        });
        for (const auto& [key, level] : {std::pair{K_1, Level::Phone}, {K_2, Level::Medium}, {K_3, Level::High}}) if (keyboard.pressed(key)) set_level(level);
        if (keyboard.pressed(K_ESCAPE)) quit();
        char now[120];
        snprintf(now, sizeof now, "nível %s, tela %dx%d, cena %dx%d", name_of(quality.level), width(), height(), wide, high);
        if (now != state) state = now, puts(now);
        if (made != joined && !old) old = true, puts("montagem velha");  // quem prende uma tela na montagem ficaria com a que já se foi
        const auto t = std::chrono::steady_clock::now();
        if (frames++ == 0) since = t;
        if (const double s = std::chrono::duration<double>(t - since).count(); s >= 1) printf("ritmo %s %.1f\n", name_of(quality.level), (frames - 1) / s), frames = 0;
        seen.end_of_frame();
    }
    RenderTarget* draw(Cmd* cmd, int frame) override {
        ran = "", clock.begin(cmd, frame);
        clock.measure(cmd, Scene, [&] {
            transition(cmd, {{image, RESOURCE_STATE_SHADER_RESOURCE, RESOURCE_STATE_RENDER_TARGET}}), bind_targets(cmd, {image}, LOAD_ACTION_CLEAR);
            brush.begin(wide, high), brush.rect(hex(0x3060C0), 0, 0, brush.width, brush.height);
            for (int i = 0; i < 12; i++) brush.symbol(Symbol::Disc, hex(0xF0A020), 60.f + float(i) * 150, 500, 110, 110);
            on_gpu.draw(cmd, frame, brush, wide, high), ran += "cena ";
            unbind_targets(cmd), transition(cmd, {{image, RESOURCE_STATE_RENDER_TARGET, RESOURCE_STATE_SHADER_RESOURCE}});
        });
        clock.measure(cmd, Halo, [&] { ran += "brilho "; }), clock.measure(cmd, Rays, [&] { ran += "raios "; });
        clock.end(cmd);
        return image;
    }
    void draw_on_top(Cmd* cmd, int frame) override { panel.draw(cmd, frame), marks++; }

    int check(const std::vector<std::string>&) override {
        int errors = 0;
        printf("abriu no nível %s\n", name_of(quality.level));
        const auto expect = [&](bool ok, const char* what) { printf("%s %s\n", ok ? "certo:" : "ERRO:", what), errors += !ok; };
        const auto shoot = [&](Level l, bool with_panel) {
            set_level(l), panel.visible = with_panel;
            for (int i = 0; i < 4; i++) panel.show(*this, 1 / 60.f, [&] { ImGui::TextUnformatted("Botão, em letra miúda"); }), render();
            return photo();
        };
        const auto names = [&] { std::string all; for (auto& t : clock.times) all += std::string(t.name) + " "; return all; };
        const auto point = [&](const std::vector<unsigned char>& p, int x, int y) { const size_t at = size_t(y * W + x) * 3; return at + 2 < p.size() ? p[at] << 16 | p[at + 1] << 8 | p[at + 2] : -1; };

        const auto full = shoot(Level::High, false);
        expect(wide == W && high == H && full.size() == size_t(W * H * 3), "no alto, a cena é do tamanho da tela");
        expect(ran == "cena brilho raios " && names() == ran, "o alto faz os três efeitos, e mede cada um");
        const int before = made;
        set_level(Level::High);
        expect(made == before, "pedir o nível em que já está não refaz nada");
        const auto small = shoot(Level::Phone, false);
        expect(wide == W / 2 && high == H / 2 && scene_width() == wide && scene_height() == high && width() == W && height() == H, "no celular, a cena tem metade de cada lado, e a tela é a mesma");
        expect(made == before + 1 && removed == made - 1 && joined == made, "a troca refaz as telas e as montagens, uma vez só");
        expect(small.size() == full.size() && small != full, "e a foto continua do tamanho da tela");
        expect(ran == "cena " && names() == ran, "só o efeito que cabe no celular é feito e medido");
        shoot(Level::Medium, false);
        expect(ran == "cena brilho " && names() == ran, "no médio, os dele e os de baixo");

        // a ampliação: cor lisa sai exata, e a borda do disco erra pouco
        expect(point(small, 10, 10) == 0x3060C0 && point(small, W - 1, H - 1) == 0x3060C0 && point(small, 0, 0) == 0x3060C0, "a cor lisa passa pela ampliação sem mudar, até no canto");
        double error = 0;
        for (size_t i = 0; i < full.size() && i < small.size(); i++) error += std::abs(int(full[i]) - int(small[i]));
        printf("a cena de metade do tamanho, ampliada, difere %.3f de 255 em média\n", error / double(full.size()));
        expect(error / double(full.size()) < 1.2, "a cena ampliada fica perto da inteira");

        // os botões: o que o painel muda na imagem é igual nos dois, ponto por ponto, onde ele é opaco
        const auto with_full = shoot(Level::High, true), with_small = shoot(Level::Phone, true);
        int touched = 0, wrong = 0;
        const int left = W - int(18 * 26) - 1;              // o painel fica no canto da direita, em cima
        for (int y = 20; y < 60; y++) for (int x = left + 20; x < W - 30; x++) {
            if (point(with_full, x, y) != point(full, x, y)) touched++;
            const int a = point(with_full, x, y), b = point(with_small, x, y);
            for (int shift : {0, 8, 16}) if (std::abs((a >> shift & 255) - (b >> shift & 255)) > 1) { wrong++; break; }
        }
        printf("botões: %d pontos pintados, %d diferentes entre os níveis\n", touched, wrong);
        expect(touched > 10000 && wrong == 0, "os botões saem iguais com a cena menor: não passam pela ampliação");
        return errors;
    }

private:
    Brush brush;
    BrushRenderer on_gpu;
    Panel panel;
    GpuClock clock;
    RenderTarget* image = nullptr;
    std::string ran, state;
    std::chrono::steady_clock::time_point since;
    Seen seen;
    float elapsed = 0;
    int wide = 0, high = 0, made = 0, removed = 0, joined = 0, marks = 0, frames = 0;
    bool ready = false, told = false, old = false;
};
int main(int argc, char** argv) {
    Options o;
    o.name = "atelie-quality", o.width = W, o.height = H, o.vsync = false;
    static QualityTest e;
    for (const std::string& a : read_options(argc, argv, o)) if (a == "--cena-errada") e.smallest = 0; else if (a == "--sem-teto") e.most = 0;
    return run(argc, argv, e, o);
}
