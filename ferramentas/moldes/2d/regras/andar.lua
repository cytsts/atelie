-- SPDX-License-Identifier: MIT
-- A conta de andar, sem saber de tela nem de tecla: por isso testes/andar.lua a confere sozinha.

-- Para onde vai quem está em `x`. `lado` é -1 ou 1, `metade` vai do meio do corpo à beira, e `parede(x)` diz se ali é sólido.
-- Devolve o lugar novo, ou nada se há parede.
return function(x, lado, distancia, metade, parede)
  local novo = x + lado * distancia
  if not parede(novo + (lado > 0 and metade or -metade)) then return novo end
end
