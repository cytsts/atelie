// SPDX-License-Identifier: MIT
// Liga as telas do jogo à entrada do motor: as mesmas teclas, botões do controle e toques para todo jogo. Só quem tem janela a inclui: pede `atelie::engine`.
#pragma once
#include "atelie/actions.h"
#include "atelie/screens.h"

namespace atelie {
// Usa as ações de número `first` em diante, longe das do jogo. Uma por programa:
//     ScreenKeys keys{actions};
//     for (const ScreenEvent& e : screens.update(keys.read(screens, seconds))) ...
class ScreenKeys {
public:
    // `writing`: a tela tem onde escrever. Letra, espaço e Tab ficam com ela, e não andam nem acionam.
    explicit ScreenKeys(Actions& a, int first = 1 << 20, bool writing = false) : actions(a), base(first) {
        const auto bind = [&](int action, std::vector<Source> from) {
            if (writing) std::erase_if(from, [](const Source& s) { return s.kind == Source::Key && ((s.input >= K_A && s.input <= K_Z) || s.input == K_SPACE || s.input == K_TAB); });
            a.bind(base + action, std::move(from));
        };
        bind(Up, {K_UPARROW, K_W, GPAD_UP, Source::stick(GPAD_LY, 1)}), bind(Down, {K_DOWNARROW, K_S, GPAD_DOWN, Source::stick(GPAD_LY, -1)});
        bind(Left, {K_LEFTARROW, K_A, GPAD_LEFT, Source::stick(GPAD_LX, -1)}), bind(Right, {K_RIGHTARROW, K_D, GPAD_RIGHT, Source::stick(GPAD_LX, 1)});
        bind(Confirm, {K_ENTER, K_KP_ENTER, K_SPACE, GPAD_A}), bind(Back, {K_ESCAPE, GPAD_B, GPAD_START});  // Start abre a pausa, e fecha
        bind(Previous, {K_Q, GPAD_L1}), bind(Next, {K_E, K_TAB, GPAD_R1});
        bind(WheelUp, {MOUSE_WHEEL_UP}), bind(WheelDown, {MOUSE_WHEEL_DOWN});
    }
    // Uma vez por quadro, em `update`. `mouse` é onde está o cursor, em pontos da tela; sem ele, passar por cima de um botão não lhe dá o foco.
    ScreenInput read(const Screens& screens, float seconds, std::optional<Vec2> mouse = {}) {
        const float s = screens.space.scale;
        const auto down = [&](int a) { return actions.down(base + a); };
        const auto place = [&](std::optional<Vec2> p) { return p ? std::optional(Vec2{p->x / s, p->y / s}) : std::nullopt; };
        ScreenInput in{.mouse = place(mouse), .x = down(Right) - down(Left), .y = down(Down) - down(Up), .confirm = down(Confirm), .back = down(Back), .previous = down(Previous), .next = down(Next),
                       .wheel = float(down(WheelDown) - down(WheelUp)), .seconds = seconds, .lost = actions.lost};
        if (down(Touch)) in.finger = place(actions.place(base + Touch));
        // De quem é o dedo que encostar no próximo quadro: da tela que prende, tudo; do placar, só os botões. O resto continua sendo gesto do jogo.
        std::vector<Source> touch;
        if (screens.grabs()) touch.push_back(Source::touch({}));
        else for (const Region& r : screens.touch_areas()) touch.push_back(Source::touch({r.x * s, r.y * s, r.w * s, r.h * s}));
        actions.bind(base + Touch, std::move(touch));
        return in;
    }
    void release() { for (int a = Up; a <= Touch; a++) actions.bind(base + a, {}); }  // larga tudo: o dedo volta a ser do jogo

private:
    enum { Up, Down, Left, Right, Confirm, Back, Previous, Next, WheelUp, WheelDown, Touch };
    Actions& actions;
    int base;
};
}  // namespace atelie
