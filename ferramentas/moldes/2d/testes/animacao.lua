-- SPDX-License-Identifier: MIT
-- Os testes da animação. Na pasta do Ateliê: build/nucleo/testar PASTA-DESTE-JOGO
local animacao = incluir("regras/animacao.lua")

teste("quem quer ir para um lado, no chão e sem parede, anda", function()
  assert(animacao(1, true, 0) == "anda")
  assert(animacao(-0.5, true, 0) == "anda")
end)

teste("parado, no ar e contra a parede, as pernas não andam", function()
  assert(animacao(0, true, 0) == "para")
  assert(animacao(1, false, 0) == "para")
  assert(animacao(1, true, 1) == "para")
end)
