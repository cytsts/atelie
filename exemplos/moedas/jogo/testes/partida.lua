-- SPDX-License-Identifier: MIT
-- Os testes da partida. Na pasta do Ateliê: build/nucleo/testar exemplos/moedas/jogo
local partida = incluir("regras/partida.lua")

teste("ganha quem pega as três", function()
  local jogo = partida.nova()
  for i = 1, 3 do
    assert(not partida.ganhou(jogo))
    partida.pega(jogo, "moeda-" .. i)
    assert(partida.tem(jogo, "moeda-" .. i))
  end
  assert(partida.ganhou(jogo))
end)

teste("a mesma moeda não conta duas vezes", function()
  local jogo = partida.nova()
  for _ = 1, 5 do partida.pega(jogo, "moeda-1") end
  assert(#jogo.moedas == 1 and not partida.ganhou(jogo))
end)
