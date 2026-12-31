// SPDX-License-Identifier: MIT
#include "atelie/mouse.h"

#include <cmath>

#include "atelie/keys.h"

#include "Common_3/OS/Interfaces/IOperatingSystem.h"

float inputGetValue(int32_t port, InputEnum);               // do motor

#ifdef __ANDROID__
static bool push(WindowDesc*, int, int) { return false; }    // o dedo não tem cursor para levar de volta
#else
// Empurra o cursor e diz se ele foi. Perguntar antes e depois é o que permite separar a mão do empurrão, por mais que o quadro demore:
// o próximo quadro já traz os dois somados. Num quadro lento, adivinhar pela posição perdia a conta, e o olhar parava na borda da tela.
static bool push(WindowDesc* window, int dx, int dy) {
    const auto where = [&](int& x, int& y) { Window w; int a; unsigned u; XQueryPointer(window->handle.display, window->handle.window, &w, &w, &a, &a, &x, &y, &u); };
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    where(x0, y0), setMousePositionRelative(window, dx, dy), where(x1, y1);
    return std::hypot(x1 - x0 - dx, y1 - y0 - dy) < std::hypot(x1 - x0, y1 - y0);
}
#endif

namespace atelie {
float Mouse::x() { return inputGetValue(0, MOUSE_X); }
float Mouse::y() { return inputGetValue(0, MOUSE_Y); }
void Mouse::capture(WindowDesc* window, bool on) { captured = on, captureCursor(window, on), was_x = x(), was_y = y(), moved_x = moved_y = 0; }
void Mouse::read(WindowDesc* window, int width, int height, bool focused) {
    moved_x = moved_y = 0;
    if (!focused) { was_x = was_y = 0; return; }        // com outra janela na frente, o mouse não é nosso
    if (!captured) return;
    const float mx = x(), my = y();
    const bool known = mx > 0 || my > 0;                    // antes do primeiro movimento o motor diz 0, 0
    if (was_x <= 0 && was_y <= 0) was_x = mx, was_y = my;
    moved_x = mx - was_x, moved_y = my - was_y, was_x = mx, was_y = my;
    const int back_x = width / 2 - int(mx), back_y = height / 2 - int(my);
    if (known && std::hypot(back_x, back_y) > height * .2f && push(window, back_x, back_y)) was_x += float(back_x), was_y += float(back_y);
}
}  // namespace atelie
