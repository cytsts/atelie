-- SPDX-License-Identifier: MIT
-- As fichas do jogo, as da pasta fichas/. Aqui não há número nem nome esperado: criar ou mudar ficha não quebra estes testes, e ficha com defeito,
-- sim. O equilíbrio delas se mede em testes/longos/.
local common = incluir("testes/apoio/comum.lua")
local rules = common.rules
local words = incluir("batalha/words.lua")

teste("as fichas do jogo não têm defeito", function()
  assert(#common.game().names.inimigo > 0, "não há inimigo nenhum")
end)

-- Luta até o fim, conferindo os avisos, a luta a cada pedido e o que ele gastou.
local function finish(all, fight, seed)
  common.finish(all, fight, common.random(seed), function(_, notices, spent)
    assert(spent < 800000, "instruções: " .. spent)
    for _, notice in ipairs(notices) do
      local said = words.say(all, fight, notice, texto) or ""
      assert(not said:find("[{}]"), notice.what .. ": " .. said)
    end
    common.equal(rules.flaw(all, fight), nil, "a luta, depois de um pedido")
  end)
end
-- Uma equipe que começa por este herói, e uma bolsa com um de cada item: nenhum fica de fora, por mais que se criem.
local function group(all, first, level)
  local team, bag, many = {}, {}, #all.names.heroi
  for i = 1, math.min(many, all.rules.herois_ate) do team[i] = all.names.heroi[(first + i - 2) % many + 1] end
  for _, name in ipairs(all.names.item) do bag[name] = 1 end
  return common.group(all, level, team, bag)
end

teste("cada grupo de inimigos se luta até o fim, com cada herói na frente, no nível esperado e no último", function()
  local all = common.game()
  for _, foes in ipairs(all.names.grupo) do
    for first = 1, #all.names.heroi do
      for _, level in ipairs({all.grupo[foes].nivel, all.rules.nivel_maximo}) do
        coroutine.yield()
        finish(all, assert(rules.start(all, group(all, first, level), foes, first)), first)
      end
    end
  end
end)

-- Uma luta montada para que tudo sirva: um aliado caído, todos feridos, fôlego cheio e todo golpe aprendido. De cada herói, cada opção, em cada alvo.
teste("cada golpe e cada item, em cada alvo que se oferece, funciona, e a luta segue até o fim", function()
  local all, used = common.game(), {}
  for first = 1, #all.names.heroi do
    coroutine.yield()
    local fight = assert(rules.start(all, group(all, first, all.rules.nivel_maximo), all.names.grupo[1], first))
    local heroes = fight.party.heroes
    for i, hero in ipairs(heroes) do hero.hp = i > 1 and i == #heroes and 0 or math.max(1, hero.hp // 2) end
    fight.order, fight.at, fight.stage = {1}, 1, "choose"
    for i = 2, #fight.status do if rules.fighter(fight, i).hp > 0 then fight.order[#fight.order + 1] = i end end
    common.equal(rules.flaw(all, fight), nil, "a luta montada")
    for _, option in ipairs(rules.options(all, fight)) do
      local name = option.skill or option.item or option.kind
      -- golpe mais caro que o fôlego cheio, equipe de um só e luta de que não se foge: aí a recusa está certa
      assert(not option.why or option.why == "falta fôlego" or option.kind == "flee" or #heroes == 1, name .. ": " .. tostring(option.why))
      for at, target in ipairs(not option.why and (option.all and {option.targets[1]} or option.targets or {false}) or {}) do
        coroutine.yield()
        local other = common.copy(fight)
        local notices, why = rules.act(all, other, common.request(option, target or nil))
        assert(notices, name .. ": " .. tostring(why))
        common.equal(rules.flaw(all, other), nil, name)
        if at == 1 then finish(all, other, first) end
        used[name] = true
      end
    end
  end
  for _, name in ipairs(all.names.item) do assert(used[name] or #all.names.heroi == 1, "ninguém usou " .. name) end
end)
