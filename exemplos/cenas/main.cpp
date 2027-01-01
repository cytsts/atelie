// SPDX-License-Identifier: MIT
// As cenas de prova: um vale com uma casa, e a sala dela. Tudo feito por código, igual em toda máquina.
//   cenas [fora|dentro] [hora]                                 abre a janela
//   cenas --sem-janela <foto.png> [fora|dentro] [hora]         guarda a imagem, sem janela nem teclado, e diz quanto custou
//   cenas --sem-janela --provas <pasta>                       a foto e o tempo de quatro lugares e horas, para ferramentas/comparar.py
//   cenas --sem-janela --painel <foto.png> [fora|dentro] [hora]  a foto com o painel de ajustes aberto
//   cenas --ensaio <foto.png> [fora|dentro] [hora]             abre a janela, guarda como ela aparece e fecha
#include <cstdio>
#include <string>

#include "atelie/brush_renderer.h"
#include "atelie/panel.h"
#include "atelie/program.h"
#include "atelie/proof.h"
#include "stage.h"

using namespace atelie;
using namespace scenes;

class Scenes : public Program {
public:
    std::string rehearsal;
    bool inside = false, proofs = false, with_panel = false;
    float hour = -1;

    bool open() override {
        if (!brush.open({"Fonts/NotoSans-Regular.ttf"}) || !panel.open(renderer, "Fonts/NotoSans-Regular.ttf")) return fail("Falta a letra NotoSans-Regular.ttf ao lado do programa.");
        world = build_world(), go(inside);
        if (hour >= 0) view.hour = hour;
        quality.limits.phone = {30, .75f};                  // em 3D, o celular faz menos quadros e uma cena menor
        stage.open(renderer, queue, quality, world), on_gpu.open(renderer, brush);
        return true;
    }
    void close() override { panel.close(), on_gpu.close(), stage.close(); }
    void add_shaders() override { stage.add_shaders(), on_gpu.add_shaders(), panel.add_shaders(); }
    void remove_shaders() override { panel.remove_shaders(), on_gpu.remove_shaders(), stage.remove_shaders(); }
    void add_targets(int w, int h) override { stage.add_targets(w, h); }
    void remove_targets() override { stage.remove_targets(); }
    void add_pipelines() override { stage.add_pipelines(), on_gpu.add_pipelines(), panel.add_pipelines(); }
    void remove_pipelines() override { panel.remove_pipelines(), on_gpu.remove_pipelines(), stage.remove_pipelines(); }

    void update(float dt) override {
        if (!rehearsal.empty()) {                           // o ensaio fica parado, para a foto sair igual à que não tem janela
            if ((waited += dt) > 1 && !asked) photograph_window(rehearsal), asked = true;
            if (waited > 1.5f) quit();
            return;
        }
        adjust(dt);
        const bool free = !panel.uses_keyboard();           // o que se escreve no painel não anda nem muda de cena
        const auto pressed = [&](InputEnum k) { return free && keyboard.pressed(k); };
        if (pressed(K_ESCAPE)) { if (mouse.captured) capture_mouse(false); else quit(); }
        if (pressed(K_F11)) toggle_fullscreen();
        if (pressed(K_H)) words = !words;
        if (pressed(K_T)) runs = !runs;
        if (pressed(K_1)) go(false);
        if (pressed(K_2)) go(true);
        if (keyboard.pressed(MOUSE_1) && !mouse.captured && !panel.uses_mouse()) capture_mouse(true);
        dt = std::min(dt, .1f), view.now += dt;
        const auto held = [&](InputEnum a, InputEnum b) { return float(free && (keyboard.down(a) || keyboard.down(b))); };
        const float turn = held(K_E, K_E) - held(K_Q, K_Q);
        view.hour = std::fmod(view.hour + dt * (turn != 0 ? turn * 1.5f : runs ? .05f : 0) + 24, 24.f);
        if (mouse.captured) view.yaw -= mouse.moved_x * .09f, view.pitch = std::clamp(view.pitch - mouse.moved_y * .09f, -85.f, 85.f);

        const float yaw = view.yaw * 3.14159265f / 180, fast = held(K_LSHIFT, K_LSHIFT) > 0 ? 5.2f : 1.7f;
        const Vec3 front{std::cos(yaw), std::sin(yaw), 0}, right{front.y, -front.x, 0};
        Vec3 want = front * (held(K_W, K_UPARROW) - held(K_S, K_DOWNARROW)) + right * (held(K_D, K_RIGHTARROW) - held(K_A, K_LEFTARROW));
        if (length(want) > 0) want = normalize(want) * fast;
        pace = lerp(pace, want, std::min(1.f, dt * 9));
        if (length(pace) < .01f) return;                    // parado, fica onde a cena o pôs
        const Vec3 next = walk(world, view.eye, pace * dt);
        view.eye.x = next.x, view.eye.y = next.y, view.eye.z += (std::max(floor_at(next.x, next.y), -.5f) + 1.62f - view.eye.z) * std::min(1.f, dt * 8);
    }
    RenderTarget* draw(Cmd* cmd, int frame) override {
        return stage.draw(cmd, frame, view);
    }
    void draw_on_top(Cmd* cmd, int frame) override {
        brush.begin(width(), height());
        if (has_window() && words && rehearsal.empty()) paint_words();
        on_gpu.draw(cmd, frame, brush, width(), height()), panel.draw(cmd, frame);
    }
    int check(const std::vector<std::string>& requests) override {
        if (proofs) {
            const auto at = [this](bool in, float h) { return [this, in, h] { go(in), view.hour = h; }; };
            if (requests.empty()) return 1;
            const std::vector<Proof> list = {{"vale-manha", at(false, 6.7f)}, {"vale-noite", at(false, 19.3f)}, {"sala-tarde", at(true, 15.8f)}, {"sala-noite", at(true, 19)}};
            return prove(*this, stage.clock, list, requests[0]);
        }
        panel.visible = with_panel;
        for (int i = 0; i < (with_panel ? 8 : 4); i++) adjust(1 / 60.f), render();  // o painel precisa dos tempos para saber a sua altura
        for (auto& t : stage.clock.times) printf("%-16s %6.2f ms\n", t.name, t.ms);
        printf("%-16s %6.2f ms, %.1f milhões de triângulos\n", "tudo", stage.clock.total(), double(stage.triangles) / 1e6);
        return !requests.empty() && save_photo(requests[0]) ? 0 : 1;
    }

private:
    void go(bool in) { view = in ? world.inside : world.outside, pace = {}; }
    void adjust(float seconds) {
        Tuning& t = stage.tuning;
        panel.show(*this, seconds, [&] {
            panel.quality(*this), panel.times(stage.clock);
            panel.setting("hora", view.hour, 0, 23.99f, "%.1f"), panel.setting("lente", view.lens, 20, 110, "%.0f°"), panel.setting("exposição", t.exposure, .2f, 4);
            panel.setting("sol e lua", t.sun, 0, 4), panel.setting("luz do céu", t.sky, 0, 4), panel.setting("lâmpadas", t.lamps, 0, 4);
            panel.setting("névoa", t.fog, 0, 12), panel.setting("céu limpo", t.clouds, .2f, .9f), panel.setting("vento", t.wind, 0, 4);
        });
    }
    void paint_words() {
        const Color ink = hex(0xFFF8E7);
        const int minutes = int(view.hour * 60);
        char text[96];
        snprintf(text, sizeof text, "%02d:%02d   %.1f ms na placa", minutes / 60 % 24, minutes % 60, stage.clock.total());
        brush.text(text, with(ink, .9f), 36, 28, 26, Face::Body, Align::Left, true);
        brush.floating_phrase("[1] fora  [2] dentro  [W] [A] [S] [D] andar  [Shift] correr  [Botão esquerdo] olhar com o mouse  [Q] [E] hora  [T] o tempo passa  [F1] ajustes  [H] esconder  [Esc] sair", ink, brush.width / 2, brush.height - 52, 20);
    }

    World world;
    Stage stage;
    View view;
    Brush brush;
    BrushRenderer on_gpu;
    Panel panel;
    Vec3 pace;
    float waited = 0;
    bool asked = false, words = true, runs = false;
};

int main(int argc, char** argv) {
    Options options;
    options.name = "Cenas de prova", options.width = 1600, options.height = 900;
    auto requests = read_options(argc, argv, options);
    static Scenes scenes_;
    const bool rehearsal = !requests.empty() && requests[0] == "--ensaio";
    if (rehearsal) requests.erase(requests.begin());
    std::vector<std::string> photo;
    for (auto& r : requests) {
        if (r == "--provas") scenes_.proofs = true;
        else if (r == "--painel") scenes_.with_panel = true;
        else if (r == "fora" || r == "dentro") scenes_.inside = r == "dentro";
        else if (r.find_first_not_of("0123456789.") == std::string::npos) scenes_.hour = std::fmin(float(atof(r.c_str())), 23.99f);
        else photo.push_back(std::filesystem::absolute(r).string());
    }
    if (rehearsal && !photo.empty()) scenes_.rehearsal = photo[0];
    return run(argc, argv, scenes_, options, photo);
}
