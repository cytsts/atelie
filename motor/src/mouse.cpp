// SPDX-License-Identifier: MIT
#include "atelie/mouse.h"

#include <cmath>

#include "atelie/keys.h"

#include "Common_3/OS/Interfaces/IOperatingSystem.h"

float inputGetValue(int32_t port, InputEnum);               // do motor

namespace atelie {
float Mouse::x() { return inputGetValue(0, MOUSE_X); }
float Mouse::y() { return inputGetValue(0, MOUSE_Y); }
void Mouse::capture(WindowDesc* window, bool on) { captured = on, captureCursor(window, on), was_x = x(), was_y = y(), returning = false, moved_x = moved_y = 0; }
void Mouse::read(WindowDesc* window, int width, int height, bool focused) {
    moved_x = moved_y = 0;
    if (!focused) { was_x = was_y = 0, returning = false; return; }  // com outra janela na frente, o mouse não é nosso
    if (!captured) return;
    const float mx = x(), my = y(), center_x = float(width / 2), center_y = float(height / 2);
    auto distance = [&](float px, float py) { return std::hypot(mx - px, my - py); };
    const bool known = mx > 0 || my > 0;                    // antes do primeiro movimento o motor diz 0, 0
    if (was_x <= 0 && was_y <= 0) was_x = mx, was_y = my;
    if (returning && distance(center_x, center_y) < distance(was_x, was_y)) was_x = center_x, was_y = center_y, returning = false;
    moved_x = mx - was_x, moved_y = my - was_y, was_x = mx, was_y = my;
    if (known && !returning && distance(center_x, center_y) > center_y * .4f) setMousePositionRelative(window, int(center_x - mx), int(center_y - my)), returning = true;  // no Linux o motor pede a distância, e não o lugar
}
}  // namespace atelie
