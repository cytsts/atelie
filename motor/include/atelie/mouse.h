// SPDX-License-Identifier: MIT
// O mouse preso à janela, para olhar em volta. O motor mede o mouse pela posição do cursor, que para na borda da tela: aqui,
// longe do meio da janela, ele é levado de volta, e o caminho de volta não conta como movimento.
#pragma once

struct WindowDesc;
namespace atelie {
class Mouse {
public:
    void capture(WindowDesc*, bool);                        // some o cursor e passa a contar em `moved_x` e `moved_y`
    void read(WindowDesc*, int width, int height, bool focused);  // uma vez por quadro
    bool captured = false;
    float moved_x = 0, moved_y = 0;                         // pontos desde o quadro anterior; para baixo é positivo. Zero se não estiver preso
    static float x(), y();                                  // onde está o cursor, em pontos da janela

private:
    float was_x = 0, was_y = 0;                             // onde ele estava, já contando o empurrão de volta
};
}  // namespace atelie
