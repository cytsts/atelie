// SPDX-License-Identifier: MIT
// Desenha a arrumação dos painéis com o pincel das telas: a faixa das abas, o fundo de cada lugar, as divisórias e, enquanto um painel é arrastado,
// onde ele vai cair. O miolo de cada painel é de quem chama. Não conhece placa de vídeo: só enche o `Brush`.
#pragma once
#include <functional>
#include <string>

#include "atelie/brush.h"
#include "atelie/dock.h"

namespace atelie {
// A arrumação já tem de estar no lugar, com `Dock::place`, na unidade do pincel. `body` é chamado uma vez para o painel que está à frente em cada
// lugar, com o nome dele e o retângulo do miolo; o pincel não corta o que passar dali.
void draw_dock(Brush&, const Dock&, const std::function<void(const std::string& panel, Rect body)>& body = {});
}  // namespace atelie
