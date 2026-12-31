// SPDX-License-Identifier: MIT
#include "atelie/keyboard.h"

#ifndef __ANDROID__
#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>
#endif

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

#ifndef __ANDROID__
static int key_of(KeySym s) {
    if (s >= XK_a && s <= XK_z) return K_A + int(s - XK_a);
    if (s >= XK_0 && s <= XK_9) return K_0 + int(s - XK_0);
    if (s >= XK_F1 && s <= XK_F12) return K_F1 + int(s - XK_F1);
    switch (s) {
        case XK_space: return K_SPACE;
        case XK_Shift_L: return K_LSHIFT;
        case XK_Shift_R: return K_RSHIFT;
        case XK_Control_L: return K_LCTRL;
        case XK_Escape: return K_ESCAPE;
        case XK_Tab: return K_TAB;
        case XK_Return: return K_ENTER;
        case XK_Up: return K_UPARROW;
        case XK_Down: return K_DOWNARROW;
        case XK_Left: return K_LEFTARROW;
        case XK_Right: return K_RIGHTARROW;
        default: return 0;
    }
}
static_assert(K_Z - K_A == 25 && K_9 - K_0 == 9 && K_F12 - K_F1 == 11);
#endif

float Keyboard::axis(InputEnum k) {
    constexpr float DeadZone = .18f;
    const float v = inputGetValue(0, k), a = std::fabs(v);
    return a < DeadZone ? 0 : std::copysign(std::min((a - DeadZone) / (1 - DeadZone), 1.f), v);
}

void Keyboard::read(_XDisplay* d, bool has_focus) {
    had_focus |= has_focus, focused = has_focus || !had_focus;
    bool physical[Count] = {};
#ifndef __ANDROID__
    if (d) {
        if (!mapped) for (int c = 8; c < 256; c++) if (const int k = key_of(XkbKeycodeToKeysym(d, KeyCode(c), 0, 0))) from_code[c] = (unsigned char)k, known[k] = true;
        mapped = true;
        char map[32] = {};
        XQueryKeymap(d, map);
        for (int c = 8; c < 256; c++) if (from_code[c] && (map[c / 8] >> (c % 8) & 1)) physical[from_code[c]] = true;
    }
#endif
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
