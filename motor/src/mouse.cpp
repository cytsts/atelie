// SPDX-License-Identifier: MIT
#include "atelie/mouse.h"

#include <cmath>

#include "atelie/keys.h"
#include "platform.h"

#include "Common_3/OS/Interfaces/IOperatingSystem.h"

float inputGetValue(int32_t port, InputEnum);               // do motor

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
    if (known && std::hypot(back_x, back_y) > height * .2f && platform::push_cursor(window, back_x, back_y)) was_x += float(back_x), was_y += float(back_y);
}
}  // namespace atelie
