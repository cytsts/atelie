-- SPDX-License-Identifier: MIT
-- Os testes das regras. Na pasta do Ateliê: build/nucleo/testar PASTA-DESTE-JOGO
local regras = incluir("regras/jogo.lua")

teste("ganha quem pega as três", function()
  local jogo = regras.nova()
  for i = 1, 3 do
    assert(not regras.fim(jogo))
    for _ = 1, 2 do regras.pega(jogo, "moeda-" .. i) end     -- a mesma não conta duas vezes
    assert(#jogo.moedas == i)
  end
  assert(regras.fim(jogo) == "ganhou")
end)

teste("perde quem deixa o tempo acabar", function()
  local jogo = regras.nova()
  jogo.tempo = regras.limite - 0.5
  assert(not regras.fim(jogo) and regras.resta(jogo) == 1)
  jogo.tempo = regras.limite
  assert(regras.fim(jogo) == "perdeu" and regras.resta(jogo) == 0)
end)
