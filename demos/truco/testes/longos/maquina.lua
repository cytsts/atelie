-- SPDX-License-Identifier: MIT
-- As medidas de mil partidas da máquina, que demoram: cada nível contra o de baixo, e os blefes. As contas são as de docs/demos.md.
local common = incluir("testes/apoio/comum.lua")
local machine, equal = common.machine, common.equal

teste("cada nível faz pelo menos 60 pontos em cem contra o de baixo, trocando de lado", function()
  local weak = {}
  for _, variant in ipairs(common.variants) do
    for i = 2, #machine.order do
      local high, low, points = machine.order[i], machine.order[i - 1], 0
      for seed = 1, 1000 do
        local side = seed % 2 + 1
        local levels = {low, low}
        levels[side] = high
        if common.match(variant, seed, levels).score[side] == variant.goal then points = points + 1 end
      end
      dizer(string.format("%s, %s contra %s: %.1f em cem", variant.name, high, low, points / 10))
      if points < 600 then weak[#weak + 1] = variant.name .. " " .. high end
    end
  end
  equal(table.concat(weak, ", "), "", "níveis fracos")
end)

-- Olhar um pedido custa mil sorteios. Olha um em cada EVERY: com 1, olha todos.
local EVERY = 8
for _, variant in ipairs(common.variants) do
  teste("em mil partidas do " .. variant.name .. ", de 5% a 30% dos pedidos são blefe", function()
    local wrong = {}
    for _, level in ipairs(machine.order) do
      local asks, looked, bluffs, mind = 0, 0, 0, 7
      for seed = 1, 1000 do
        common.match(variant, seed, {level, level}, function(_, view, action)
          if action.kind ~= "raise" then return end
          asks = asks + 1
          if asks % EVERY ~= 0 then return end
          looked = looked + 1
          local chance
          chance, mind = common.chance(view, variant, mind)
          if chance < 1 / 3 then bluffs = bluffs + 1 end
        end)
      end
      local share = 100 * bluffs / looked
      dizer(string.format("%s, %s: %d pedidos, %d olhados, %.1f%% de blefe", variant.name, level, asks, looked, share))
      if share < 5 or share > 30 then wrong[#wrong + 1] = variant.name .. " " .. level end
    end
    equal(table.concat(wrong, ", "), "", "fora da medida")
  end)
end
