-- SPDX-License-Identifier: MIT
-- Os testes das regras. Na pasta do Ateliê: build/nucleo/testar PASTA-DESTE-JOGO
local regras = incluir("regras/jogo.lua")

teste("quem tira o último ganha", function()
  local jogo = regras.nova(1)
  for _, quantos in ipairs{3, 3, 3, 3} do jogo = regras.tirar(jogo, quantos) end
  assert(not regras.ganhou(jogo) and jogo.palitos == 1 and jogo.vez == 1)
  assert(not regras.tirar(jogo, 2), "tirou mais do que havia")
  assert(regras.ganhou(regras.tirar(jogo, 1)) == 1)
end)

teste("desfazer volta a mesa e a vez", function()
  local antes = regras.nova(2)
  local volta = regras.desfazer(regras.tirar(antes, 2))
  assert(volta.palitos == antes.palitos and volta.vez == antes.vez and #volta.jogadas == 0)
  assert(not regras.desfazer(antes))
end)

teste("a difícil, que começa com treze, ganha de qualquer jogada", function()
  local function joga(jogo)
    if regras.ganhou(jogo) then assert(regras.ganhou(jogo) == 1) return end
    if jogo.vez == 1 then return joga(regras.tirar(jogo, regras.pensar(jogo, 3, function() return 1 end))) end
    for quantos = 1, math.min(3, jogo.palitos) do joga(regras.tirar(jogo, quantos)) end
  end
  joga(regras.nova(1))
end)
