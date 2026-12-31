// SPDX-License-Identifier: MIT
// O que o jogador quer fazer, venha do dedo, do mouse, do teclado ou do controle. O jogo dá a cada ação as suas origens, uma vez, e
// depois só pergunta por ela:
//     enum { Jump, Left, Right };
//     actions.bind(Jump, {K_SPACE, GPAD_A, Source::tap()});
//     actions.bind(Left, {K_A, GPAD_LEFT, Source::stick(GPAD_LX, -1), Source::pull(Way::Left)});
//     if (actions.pressed(Jump)) jump();
//     x += (actions.value(Right) - actions.value(Left)) * speed * dt;
// O mouse com o botão da esquerda vale como um dedo. Nada aqui conhece janela nem aparelho: por isso se grava, e se repete em teste.
#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "atelie/base.h"
#include "atelie/keys.h"

namespace atelie {
struct Finger { int id; float x, y; };                      // em pontos da tela
// Tudo o que chegou num quadro. É isto que se grava.
struct Moment {
    struct Stick { InputEnum axis; float value; };
    float seconds = 0;                                      // de verdade, desde o quadro anterior: é por ele que se sabe se o dedo demorou
    float step() const { return seconds > .15f ? .05f : seconds; }  // o que o jogo anda: um quadro que travou não faz ninguém atravessar a parede
    int width = 0, height = 0;
    float mm = 96 / 25.4f;                                  // quantos pontos da tela cabem num milímetro: o dedo tem o mesmo tamanho em todo aparelho
    std::vector<InputEnum> held;                            // teclas e botões, do teclado, do mouse e do controle
    std::vector<Stick> sticks;                              // de −1 a 1, só os que saíram do meio
    std::vector<Finger> fingers;
    Vec2 look;                                              // quanto o mouse preso andou
    bool lost = false;                                      // a janela perdeu a vez: solta tudo, e o que foi solto não conta como toque
};

// Os dedos como o sistema os conta: um aviso por vez, com números que se repetem. Aqui cada dedo que encosta ganha um número só dele, e
// o que encosta e sai entre dois quadros ainda aparece num deles, para o toque rápido não se perder.
class Touches {
public:
    void down(int number, float x, float y), move(int number, float x, float y), up(int number);
    void cancel() { list.clear(), cancelled = true; }       // o sistema tomou o gesto para ele
    std::vector<Finger> take(bool& lost);                   // os deste quadro; `lost` diz que houve um `cancel`. Quem encosta depois de outro sair espera o quadro seguinte

private:
    struct One { int number; Finger finger; bool seen, gone; int began, ended; };  // começo e fim na ordem em que os avisos chegaram
    std::vector<One> list;
    int next = 0, turn = 0;
    bool cancelled = false;
};

enum class Way { Left, Right, Up, Down };
struct Area {                                               // em pontos da tela; sem largura é a tela inteira
    float x = 0, y = 0, width = 0, height = 0;
    bool has(Vec2 p) const { return width <= 0 || (p.x >= x && p.x < x + width && p.y >= y && p.y < y + height); }
};
// De onde vem uma ação.
struct Source {
    enum Kind { Key, Stick, Tap, Swipe, Pull, Touch } kind = Key;
    InputEnum input = INPUT_NONE;
    float sign = 1;
    Way way = Way::Left;
    int fingers = 1;
    Area area;

    Source(InputEnum key) : input(key) {}                   // tecla, botão do mouse ou do controle
    static Source stick(InputEnum axis, float sign) { Source s(axis); s.kind = Stick, s.sign = sign; return s; }  // a alavanca para um lado
    static Source tap(int fingers = 1, Area a = {}) { return gesture(Tap, Way::Left, fingers, a); }               // encostar e soltar logo, sem arrastar
    static Source swipe(Way w, int fingers = 1) { return gesture(Swipe, w, fingers, {}); }                        // arrastar depressa e soltar; vale um quadro só
    static Source pull(Way w, int fingers = 1) { return gesture(Pull, w, fingers, {}); }                          // arrastar e segurar, como uma alavanca: quanto mais longe, mais forte
    static Source touch(Area a) { return gesture(Touch, Way::Left, 1, a); }                                       // botão na tela: vale enquanto o dedo que começou nele não sai

private:
    static Source gesture(Kind k, Way w, int fingers, Area a) { Source s(INPUT_NONE); s.kind = k, s.way = w, s.fingers = fingers, s.area = a; return s; }
};

class Actions {
public:
    void bind(int action, std::vector<Source>);             // de novo quando a tela mudar de tamanho, se houver botão nela
    void read(const Moment&);                               // uma vez por quadro; o programa já chama

    float value(int action) const;                          // de 0 a 1
    bool down(int action) const { return value(action) > .5f; }
    bool pressed(int action) const;                         // começou neste quadro
    bool released(int action) const;
    std::optional<Vec2> place(int action) const;            // onde está o dedo que a fez; vazio se veio de tecla ou controle

    // O gesto de arrastar, para mapa, câmera e peça. Os dedos que estão num botão da tela ficam de fora.
    struct Drag {
        int fingers = 0;                                    // zero é nenhum. Não diminui no meio: quem levanta um de dois dedos ainda está no gesto de dois
        Vec2 from, at, moved;                               // `moved` é desde o quadro anterior
        float spread = 1;                                   // com dois dedos: quanto se afastaram desde o quadro anterior; 1 é nada
    } drag;

    // Os limites, em milímetros e segundos.
    float slop = 2.5f, full_pull = 12, long_swipe = 8, quick_tap = .35f, quick_swipe = .5f;

private:
    struct Track { int id; Vec2 from, at, before; bool button, here, fresh; };
    struct State { std::vector<Source> sources; float now = 0, before = 0; bool happened = false; std::optional<Vec2> place; };  // `happened`: um toque ou deslize neste quadro
    void follow(const Moment&);
    void finish(float mm);
    float measure(const Source&, const Moment&, std::optional<Vec2>& place) const;
    const State* find(int action) const { const auto i = states.find(action); return i == states.end() ? nullptr : &i->second; }

    std::map<int, State> states;
    std::vector<Track> tracks;
    struct { bool on = false, far = false; int fingers = 0, lifted = 0; float seconds = 0; Vec2 from, carried, pull; } gesture;
    struct { int fingers = 0; Vec2 place; } tap;            // só no quadro em que aconteceu
    struct { int fingers = 0; Way way = Way::Left; } swipe;
};

// A gravação: um momento por linha, em texto. `before` é o da linha anterior, para dizer a tela só quando ela muda.
std::string write_moment(const Moment&, const Moment& before);
bool read_moments(const std::string& text, std::vector<Moment>&, std::string& why);  // falso, com o motivo, se houver uma linha que não se entende
inline constexpr const char* MomentsHeader = "atelie-momentos 1\n";
}  // namespace atelie
