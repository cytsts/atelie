// SPDX-License-Identifier: MIT
// Escreve na saída o que o teclado e o mouse dizem, para `entrada.py` conferir.
#include <cstdio>

#include "atelie/text_input.h"
#include "atelie/gpu.h"
#include "atelie/program.h"

using namespace atelie;
class Input : public Program {
public:
    bool open() override { return true; }
    void add_targets(int w, int h) override { finished = make_target(renderer, TinyImageFormat_R8G8B8A8_UNORM, w, h, "pronta"); }
    void remove_targets() override { release(renderer, finished); }
    void update(float dt) override {
        if ((elapsed += dt) > 40) quit();                   // se o teste morrer, o programa não fica aberto
        if (!ready && elapsed > .3f) ready = true, puts("PRONTO");
        for (char32_t c : letters.read(native_display())) printf("letra %u\n", unsigned(c));
        if (const auto a = keyboard.held(); a != before) printf("teclas %s\n", a.c_str()), before = a;
        if (keyboard.pressed(MOUSE_1)) capture_mouse(true);
        if (keyboard.pressed(K_F5)) { if (mouse.captured) capture_mouse(false); else puts("solto"); }
        x += mouse.moved_x, y += mouse.moved_y;
        if (mouse.moved_x != 0 || mouse.moved_y != 0) printf("andou %.0f %.0f\n", double(x), double(y));
        if (keyboard.pressed(K_ESCAPE)) quit();
        fflush(stdout);
    }
    RenderTarget* draw(Cmd*, int) override { return finished; }

private:
    RenderTarget* finished = nullptr;
    TextInput letters;
    std::string before;
    float elapsed = 0, x = 0, y = 0;
    bool ready = false;
};
int main(int argc, char** argv) {
    Options o;
    o.name = "atelie-input", o.width = 800, o.height = 600;
    read_options(argc, argv, o);
    static Input e;
    return run(argc, argv, e, o);
}
