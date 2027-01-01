// SPDX-License-Identifier: MIT
// Desenha as telas do jogo com o pincel: as caixas, os botões, as listas e quem tem o foco, nas cores do tema.
#pragma once
#include "atelie/screens.h"

namespace atelie {
// A janela como o pincel a vê, depois de `brush.begin`. `safe` e `mm` em pontos da tela: são `Program::safe_area()` e `Actions::mm`.
ScreenSpace screen_space(Brush&, Region safe, float mm);
void draw_screens(Brush&, Screens&);                        // todas as abertas, de baixo para cima
}  // namespace atelie
