// SPDX-License-Identifier: MIT
// As telas do jogo para o script: abrir, fechar, montar e mudar, e o aviso do que foi acionado, pelo nome. O guia é docs/telas.md.
#pragma once
#include "atelie/screens.h"
#include "atelie/script.h"

namespace atelie {
std::vector<ScriptFunction> screen_functions(Screens&);     // para juntar às de `script_functions`; as telas vivem mais que elas
inline constexpr const char* Activated = "acionou";         // o evento do script: acionou(nome, valor, tela)
bool send(Script&, const std::vector<ScreenEvent>&);        // falso se o script está parado, ou parou agora
}  // namespace atelie
