// SPDX-License-Identifier: MIT
#include "atelie/keyboard.h"

#include <algorithm>
#include <cmath>
#include <cstring>

float inputGetValue(int32_t port, InputEnum), inputGetLastValue(int32_t port, InputEnum);  // do motor

namespace atelie {
static const char* const Names[] = {
#define NAME(x) #x,
    DECL_INPUTS(NAME)
#undef NAME
};
const char* Keyboard::name(InputEnum k) { return Names[k]; }

float Keyboard::axis(InputEnum k) {
    constexpr float DeadZone = .18f;
    const float v = inputGetValue(0, k), a = std::fabs(v);
    return a < DeadZone ? 0 : std::copysign(std::min((a - DeadZone) / (1 - DeadZone), 1.f), v);
}

void Keyboard::read(_XDisplay* d, bool has_focus) {
    had_focus |= has_focus, focused = has_focus || !had_focus;
    bool physical[Count] = {};
    if (d) look(d, physical);
    stuck.clear(), memcpy(before, now, sizeof before);
    for (int i = 1; i < Count; i++) {
        const auto k = InputEnum(i);
        if (i == MOUSE_X || i == MOUSE_Y || i == MOUSE_DX || i == MOUSE_DY || (i >= VGPAD_LX && i <= VGPAD_RY) || (i >= GPAD_LX && i <= GPAD_RY)) continue;
        const bool says = inputGetValue(0, k) > .5f, ended = inputGetLastValue(0, k) <= .5f;  // um toque mais curto que o quadro ainda vale
        const bool lost = says && d && known[i] && !physical[i] && !ended;
        if (lost && !was_stuck[i]) stuck.push_back(k);
        was_stuck[i] = lost, now[i] = says && !lost && focused;
    }
}

void Keyboard::repeat(const std::vector<InputEnum>& list) {
    stuck.clear(), memcpy(before, now, sizeof before), memset(now, 0, sizeof now), focused = true;
    for (const InputEnum k : list) now[k] = true;
}

std::string Keyboard::held() const {
    std::string s;
    for (int i = 1; i < Count; i++) if (now[i]) s += (s.empty() ? "" : "+") + std::string(Names[i] + (strncmp(Names[i], "K_", 2) ? 0 : 2));
    return s;
}
}  // namespace atelie
