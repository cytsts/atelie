-- SPDX-License-Identifier: MIT
incluir("contagem.lua")

local function walk(steps) for _ = 1, steps do contagem.passo(1 / 60) end end

teste("acaba no passo certo, e avisa uma vez só", function()
  contagem.comecar("bomba", 0.5)
  walk(29)
  assert(contagem.resta("bomba") == 1 / 60 and not contagem.acabou("bomba"))
  walk(1)
  assert(contagem.resta("bomba") == nil and contagem.acabou("bomba") and not contagem.acabou("bomba"))
end)
teste("continua na cena seguinte, e uma não mexe na outra", function()
  contagem.comecar("bomba", 1)
  contagem.comecar("poder", 2)
  walk(30)
  contagem.parar("poder")
  contagem.abrir(contagem.fechar())
  assert(contagem.resta("bomba") == 0.5 and contagem.resta("poder") == nil)
end)
teste("recusa o tempo que não serve", function()
  assert(not pcall(contagem.comecar, "bomba", 0) and not pcall(contagem.comecar, "bomba"))
end)
