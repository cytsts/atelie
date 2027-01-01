-- SPDX-License-Identifier: MIT
-- O caminho da história, da vila ao chefe, com o jogador simulado: em que nível se chega, quantas vezes se perde e quantas se vence o chefe da primeira vez.
-- As lutas são as que se veem nas cenas, mais as que se encontram andando. Mudou uma luta de lugar, ou uma ficha? Rode de novo:
--   build/nucleo/testar demos/rpg-pequeno --longos --so caminho
local common = incluir("testes/apoio/comum.lua")
local cards, party, rules = common.cards, common.party, common.rules
local TIMES = 300

-- Cada trecho acaba num lugar de descanso. `loja`: há uma perto dele.
local PATH = {
  {"ratos", "ratos", "ratos-e-morcego"}, {"ratos", "ratos-e-morcego"}, {"poco", "poco", "ratos-e-morcego"}, {"poco", "chamine"}, {"chamine", loja = true},
  {"chamine", "poco"}, {"chamine", "chamine"}, {"chamine", loja = true},
  {"escoras"}, {"chamine", "fogao-velho"}, {"escoras", loja = true},
  {"fogao-velho", "fogao-velho"}, {"turno-da-noite"}, {"turno-da-noite", loja = true},
}
-- O que os baús de cada trecho dão. O número é dinheiro.
local CHESTS = {[3] = {40, "sal-grosso"}, [7] = {"couro-de-mina", "folha-amarga", "folha-amarga"}, [10] = {"machado-de-rachar"}, [11] = {90, "caldo", "caldo"}, [12] = {"foice-de-prata", "sal-grosso"}, [14] = {120, "capa-encerada", "capa-encerada", "cafe", "cafe"}}
local WANTED = {"vara-de-cobre", "couro-de-mina", "couro-de-mina", "foice-de-prata", "machado-de-rachar", "capa-encerada"}

-- Quem pode veste o melhor que há guardado, e o que tirou fica para outro.
local function dress(all, group, kept)
  for _, hero in ipairs(group.heroes) do
    for at = #kept, 1, -1 do
      local card, on = all.equipamento[kept[at]], nil
      on = all.equipamento[hero.gear[card.lugar]]
      if card.nivel <= hero.level and card.nivel > (on and on.nivel or 0) and (#card.classes == 0 or cards.has(card.classes, all.heroi[hero.card].classe)) then
        local before = assert(party.equip(all, hero, card.lugar, kept[at]))
        table.remove(kept, at)
        if before ~= "" then kept[#kept + 1] = before end
      end
    end
  end
end
local function shop(all, group, kept)
  for _, item in ipairs({"caldo", "caldo", "caldo", "folha-amarga", "folha-amarga"}) do
    if (group.bag[item] or 0) < (item == "caldo" and 3 or 2) and group.money >= all.item[item].preco then group.bag[item], group.money = (group.bag[item] or 0) + 1, group.money - all.item[item].preco end
  end
  for _, name in ipairs(WANTED) do
    local card = all.equipamento[name]
    local useful = false
    for _, hero in ipairs(group.heroes) do
      local on = all.equipamento[hero.gear[card.lugar]]
      useful = useful or card.nivel <= hero.level and card.nivel > (on and on.nivel or 0) and (#card.classes == 0 or cards.has(card.classes, all.heroi[hero.card].classe))
    end
    if useful and group.money >= card.preco then
      group.money, kept[#kept + 1] = group.money - card.preco, name
      dress(all, group, kept)
    end
  end
end

local function battle(all, group, foes, seed)
  local fight = assert(rules.start(all, group, foes, seed))
  return common.finish(all, fight, common.random(~seed))
end

teste("o caminho leva ao nível do chefe, e o chefe se vence em parte das vezes", function()
  local all, levels, lost, won, fights = common.game(), {}, 0, 0, 0
  local parts = {}                                          -- por trecho: a soma dos níveis ao começar, e as derrotas
  for time = 1, TIMES do
    local group, seed, kept_gear = assert(party.new(all, common.team, 1)), time * 1000, {}
    group.bag, group.money = {caldo = 3, cafe = 1, ["sal-grosso"] = 1}, 30
    for at, part in ipairs(PATH) do
      local kept, tries, sum = common.text(group), 0, parts[at] or {levels = 0, lost = 0}
      parts[at], sum.levels = sum, sum.levels + group.heroes[1].level
      repeat
        local whole = true
        group = load("return " .. kept)()
        for _, foes in ipairs(part) do
          seed, fights = seed + 1, fights + 1
          local fight = battle(all, group, foes, seed)
          if fight.stage ~= "won" then whole, lost, tries, sum.lost = false, lost + 1, tries + 1, sum.lost + 1 break end
          group = fight.party
        end
        assert(tries < 200, "o trecho " .. at .. " não se vence")
      until whole
      for _, found in ipairs(CHESTS[at] or {}) do
        if type(found) == "number" then group.money = group.money + found
        elseif all.item[found] then group.bag[found] = (group.bag[found] or 0) + 1
        else kept_gear[#kept_gear + 1] = found end
      end
      dress(all, group, kept_gear)
      if part.loja then shop(all, group, kept_gear) end
      party.rest(all, group)
    end
    local level = group.heroes[1].level
    levels[level] = (levels[level] or 0) + 1
    if battle(all, group, "farol-de-dentro", seed + 1).stage == "won" then won = won + 1 end
  end
  for at, sum in ipairs(parts) do dizer(string.format("trecho %2d, %s: começa no nível %.1f, e se perde %.2f vez", at, table.concat(PATH[at], ", "), sum.levels / TIMES, sum.lost / TIMES)) end
  local said = {}
  for level = 1, all.rules.nivel_maximo do if levels[level] then said[#said + 1] = string.format("nível %d: %.0f%%", level, 100 * levels[level] / TIMES) end end
  dizer(string.format("chega ao chefe no %s; %.1f lutas e %.2f derrotas por vez; vence o chefe da primeira vez em %.0f%%", table.concat(said, ", "), fights / TIMES, lost / TIMES, 100 * won / TIMES))
  assert((levels[6] or 0) / TIMES >= 0.8, "o caminho não leva ao nível 6")
  assert(won / TIMES > 0.5 and won / TIMES < 0.85, "o chefe saiu da medida")
  assert(lost / TIMES < 3, "o caminho até o chefe derruba demais")
end)
