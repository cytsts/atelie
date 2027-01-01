-- SPDX-License-Identifier: MIT
-- Cada nível da máquina contra o de baixo.
local help = incluir("testes/apoio/comum.lua")
local machine = help.machine

-- Cem partidas em dupla, trocando de lado: pelo menos 60 para o nível de cima.
teste("cada nível ganha pelo menos 60 de cem partidas do de baixo", function()
  for level = 2, machine.LEVELS do
    local wins = 0
    for seed = 1, 100 do
      local side = seed % 2 + 1
      local levels = side == 1 and {level, level - 1, level, level - 1} or {level - 1, level, level - 1, level}
      if help.match("pairs", levels, seed).winner == side then wins = wins + 1 end
    end
    dizer("nível " .. level .. " contra o " .. level - 1 .. ": " .. wins .. " de 100")
    assert(wins >= 60, "o nível " .. level .. " devia ganhar pelo menos 60")
  end
end)
