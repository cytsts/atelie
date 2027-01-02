// SPDX-License-Identifier: MIT
// O que está apertado de verdade. O motor só solta uma tecla quando a janela recebe o aviso: se ela perde o foco com o W no
// fundo (troca de janela, foto da tela), o aviso não chega e o personagem anda sozinho. Aqui o servidor de janelas dá a última palavra.
#pragma once
#include <string>
#include <vector>

#include "atelie/keys.h"

struct _XDisplay;
namespace atelie {
class Keyboard {
public:
    static constexpr int Count = GPAD_R2 + 1;
    void read(_XDisplay*, bool has_focus);                  // uma vez por quadro
    void repeat(const std::vector<InputEnum>& held);        // o mesmo, a partir de uma gravação
    bool down(InputEnum k) const { return now[k]; }
    bool pressed(InputEnum k) const { return now[k] && !before[k]; }
    static float axis(InputEnum k);                         // do controle, com a folga do meio descontada
    static const char* name(InputEnum);
    std::string held() const;                               // os nomes, para o registro
    std::vector<InputEnum> stuck;                           // as que o motor deu por apertadas e já não estavam, desde o quadro anterior
    bool focused = true;

private:
    void look(_XDisplay*, bool* physical);                  // as que estão apertadas de verdade
    bool now[Count] = {}, before[Count] = {}, was_stuck[Count] = {};
    unsigned char from_code[256] = {};                      // a tecla do motor de cada tecla do teclado; zero é nenhuma
    bool known[Count] = {}, mapped = false, had_focus = false;
};
}  // namespace atelie
