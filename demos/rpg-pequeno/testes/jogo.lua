-- SPDX-License-Identifier: MIT
-- As fichas do jogo, as da pasta fichas/. Aqui não há número nem nome esperado: criar ou mudar ficha não quebra estes testes, e ficha com defeito,
-- sim. O equilíbrio delas se mede em testes/longos/.
local common = incluir("testes/apoio/comum.lua")
local rules = common.rules
local words = incluir("batalha/words.lua")

teste("as fichas do jogo não têm defeito", function()
  assert(#common.game().names.inimigo > 0, "não há inimigo nenhum")
end)

teste("cada grupo de inimigos se luta até o fim com cada herói, cada item e todo golpe já aprendido", function()
  local all, bag, most = common.game(), {}, 0
  for _, name in ipairs(all.names.item) do bag[name] = 1 end
  for _, foes in ipairs(all.names.grupo) do
    for first = 1, #all.names.heroi do
      local team, level = {}, first % 2 == 0 and all.grupo[foes].nivel or all.rules.nivel_maximo
      for i = 1, math.min(#all.names.heroi, all.rules.herois_ate) do team[i] = all.names.heroi[(first + i - 2) % #all.names.heroi + 1] end
      coroutine.yield()
      local fight = assert(rules.start(all, common.group(all, level, team, bag), foes, first))
      common.finish(all, fight, common.random(first), function(_, notices, spent)
        most = math.max(most, spent)
        for _, notice in ipairs(notices) do
          local said = words.say(all, fight, notice) or ""
          assert(not said:find("[{}]"), notice.what .. ": " .. said)
        end
      end)
      common.equal(rules.flaw(all, fight), nil, foes .. ": a luta que acabou")
    end
  end
  assert(most < 800000, "instruções: " .. most)
end)
