// SPDX-License-Identifier: MIT
// Escreve na saída o que o teclado e o mouse dizem, para `input.py` conferir. Sem janela, repete uma gravação: atelie_input --sem-janela <arquivo>
#include <chrono>
#include <cstdio>
#include <thread>

#include "atelie/text_input.h"
#include "atelie/gpu.h"
#include "atelie/program.h"
#include "seen.h"

using namespace atelie;
class Input : public Program {
public:
    enum { Jump, Walk, Slide, Button, Count };
    bool open() override {
        actions.bind(Jump, {K_SPACE, GPAD_A, Source::tap()});
        actions.bind(Walk, {K_D, GPAD_RIGHT, Source::stick(GPAD_LX, 1), Source::pull(Way::Right)});
        actions.bind(Slide, {K_X, Source::swipe(Way::Right)});
        actions.bind(Button, {K_B, Source::touch({0, 500, 100, 100})});
        return true;
    }
    int check(const std::vector<std::string>& requests) override { return !requests.empty() && replay(requests[0]) ? 0 : 1; }
    void add_targets(int w, int h) override { finished = make_target(renderer, TinyImageFormat_R8G8B8A8_UNORM, w, h, "pronta"); }
    void remove_targets() override { release(renderer, finished); }
    void update(float dt) override {
        if ((elapsed += dt) > 200) quit();                  // se o teste morrer, o programa não fica aberto
        if (!ready && elapsed > .3f) ready = true, puts("PRONTO");
        if (keyboard.pressed(K_F6)) free = true, actions.quick_tap = actions.quick_swipe = 60;  // o gesto vale mesmo se a máquina demorar
        if (keyboard.pressed(K_F8)) actions.quick_tap = .35f, actions.quick_swipe = .5f;       // e agora com o limite de sempre
        static const char* const Names[Count] = {"pula", "anda", "desliza", "botão"};
        for (int i = 0; i < Count; i++) {
            const auto where = actions.place(i);
            if (actions.pressed(i)) printf("ação %s %.0f %.0f\n", Names[i], double(where ? where->x : -1), double(where ? where->y : -1));
            if (actions.released(i)) printf("ação %s acabou\n", Names[i]);
        }
        if (!has_window()) return fflush(stdout), void();
        for (char32_t c : letters.read()) printf("letra %u\n", unsigned(c));
        if (const auto a = keyboard.held(); a != before) printf("teclas %s\n", a.c_str()), before = a;
        if (keyboard.pressed(K_F7)) puts("travou"), fflush(stdout), std::this_thread::sleep_for(std::chrono::seconds(1));
        if (keyboard.pressed(MOUSE_1) && !free) capture_mouse(true);
        if (keyboard.pressed(K_F5)) { if (mouse.captured) capture_mouse(false); else puts("solto"); }
        x += mouse.moved_x, y += mouse.moved_y;
        if (mouse.moved_x != 0 || mouse.moved_y != 0) printf("andou %.0f %.0f\n", double(x), double(y));
        if (keyboard.pressed(K_ESCAPE)) quit();
        seen.end_of_frame();
    }
    RenderTarget* draw(Cmd*, int) override { return finished; }

private:
    RenderTarget* finished = nullptr;
    TextInput letters;
    std::string before;
    float elapsed = 0, x = 0, y = 0;
    Seen seen;
    bool ready = false, free = false;
};
int main(int argc, char** argv) {
    Options o;
    o.name = "atelie-input", o.width = 800, o.height = 600;
    auto requests = read_options(argc, argv, o);
    for (auto& r : requests) r = std::filesystem::absolute(r).string();
    static Input e;
    return run(argc, argv, e, o, requests);
}
