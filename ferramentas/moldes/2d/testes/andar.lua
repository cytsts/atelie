-- SPDX-License-Identifier: MIT
-- Os testes da conta de andar. Na pasta do Ateliê: build/nucleo/testar PASTA-DESTE-JOGO
local andar = incluir("regras/andar.lua")

local function parede(x) return x < 0 or x > 100 end

teste("sem parede, anda a distância pedida para cada lado", function()
  assert(andar(50, 1, 3, 5, parede) == 53)
  assert(andar(50, -1, 3, 5, parede) == 47)
end)

teste("para quando a beira do corpo encosta na parede, e não o meio dele", function()
  assert(andar(93, 1, 2, 5, parede) == 95)
  assert(andar(94, 1, 2, 5, parede) == nil)
  assert(andar(6, -1, 2, 5, parede) == nil)
end)
