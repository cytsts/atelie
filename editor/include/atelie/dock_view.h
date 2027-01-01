// SPDX-License-Identifier: MIT
// Desenha a arrumação dos painéis com o pincel das telas: a faixa das abas, o fundo de cada lugar, as divisórias e, enquanto um painel é arrastado,
// onde ele vai cair. O miolo de cada painel é de quem chama. Não conhece placa de vídeo: só enche o `Brush`.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "atelie/brush.h"
#include "atelie/dock.h"

namespace atelie {
// A arrumação já tem de estar no lugar, com `Dock::place`, na unidade do pincel. `body` é chamado uma vez para o painel que está à frente em cada
// lugar, com o nome dele e o retângulo do miolo; o pincel não corta o que passar dali. O miolo dos painéis `bare`, quando estão à frente, fica sem
// fundo: é de quem já desenhou ali por baixo, como a cena 3D da vista e o mapa.
void draw_dock(Brush&, const Dock&, const std::function<void(const std::string& panel, Rect body)>& body = {}, const std::vector<std::string>& bare = {});
}  // namespace atelie
