-- SPDX-License-Identifier: MIT
-- A medida do equilíbrio, que demora: mil lutas contra cada grupo de inimigos, com a equipe no nível que a ficha do grupo espera.
local common = incluir("testes/apoio/comum.lua")
local FIGHTS = 1000

-- A equipe e a bolsa da medida: as comuns, sem o que as fichas do jogo já não têm. Sem ninguém dela, os três primeiros heróis.
local function measured(all)
  local team, bag = {}, {}
  for _, name in ipairs(common.team) do if all.heroi[name] and #team < all.rules.herois_ate then team[#team + 1] = name end end
  if #team == 0 then for i = 1, math.min(3, #all.names.heroi, all.rules.herois_ate) do team[i] = all.names.heroi[i] end end
  for name, many in pairs(common.bag) do if all.item[name] then bag[name] = math.min(many, all.rules.item_ate) end end
  return team, bag
end
local function group(all, level) return common.group(all, math.max(1, math.min(level, all.rules.nivel_maximo)), measured(all)) end

local function measure(all, foes, level)
  local won, rounds, hp, down, needed = 0, 0, 0, 0, 0
  for seed = 1, FIGHTS do
    local fight = assert(common.rules.start(all, group(all, level), foes, seed))
    common.finish(all, fight, common.random(~seed))
    rounds = rounds + fight.round
    if fight.stage == "won" then
      won = won + 1
      for _, hero in ipairs(fight.party.heroes) do
        hp, down = hp + hero.hp / common.party.stats(all, hero).hp / #fight.party.heroes, down + (hero.hp == 0 and 1 or 0)
      end
    end
  end
  for _, name in ipairs(all.grupo[foes].inimigos) do needed = needed + all.inimigo[name].xp end
  needed = (common.party.needed(all, group(all, level).heroes[1]) or 0) / needed
  dizer(string.format("%-15s nível %d: vence %5.1f%%, %4.1f rodadas; ao vencer, %3.0f%% da vida e %.2f caídos; %.1f lutas para o nível seguinte",
    foes, level, 100 * won / FIGHTS, rounds / FIGHTS, 100 * hp / math.max(won, 1), down / math.max(won, 1), needed))
  return won / FIGHTS
end

teste("no nível esperado, os grupos comuns caem quase sempre, e o chefe em parte das vezes", function()
  local all, wrong = common.game(), {}
  for _, foes in ipairs(all.names.grupo) do
    local card = all.grupo[foes]
    local share = measure(all, foes, card.nivel)
    if card.foge and share < 0.95 or not card.foge and (share < 0.45 or share > 0.8) then wrong[#wrong + 1] = foes end
  end
  common.equal(table.concat(wrong, ", "), "", "fora da medida")
end)

teste("o nível pesa: um a menos ganha menos do chefe, e um a mais ganha mais", function()
  local all = common.game()
  for _, foes in ipairs(all.names.grupo) do
    local level = all.grupo[foes].nivel
    if not all.grupo[foes].foge then
      local below, same, above = measure(all, foes, level - 1), measure(all, foes, level), measure(all, foes, level + 1)
      assert(below < same and same < above, foes .. ": o nível não pesa")
    end
  end
end)

-- Uma descida: as quatro lutas comuns de nível mais alto, da mais fácil à mais difícil, no nível da última, com a mesma bolsa e sem descansar. Diz de quantas em quantas a masmorra precisa de um lugar de descanso.
teste("duas lutas seguidas sem descansar se aguentam, e cada uma a mais pesa", function()
  local all, path, alive = common.game(), {}, {}
  for _, foes in ipairs(all.names.grupo) do if all.grupo[foes].foge then path[#path + 1] = foes end end
  table.sort(path, function(a, b)
    if all.grupo[a].nivel ~= all.grupo[b].nivel then return all.grupo[a].nivel < all.grupo[b].nivel end
    return a < b
  end)
  path = table.move(path, math.max(1, #path - 3), #path, 1, {})
  if #path == 0 then return dizer("não há luta comum para medir") end
  for at in ipairs(path) do alive[at] = 0 end
  for seed = 1, FIGHTS do
    local team = group(all, all.grupo[path[#path]].nivel)
    for at, foes in ipairs(path) do
      local fight = assert(common.rules.start(all, team, foes, seed * 10 + at))
      common.finish(all, fight, common.random(~(seed * 10 + at)))
      if fight.stage ~= "won" then break end
      team, alive[at] = fight.party, alive[at] + 1
    end
  end
  for at, many in ipairs(alive) do dizer(string.format("%d seguidas, sem descansar, até %s: de pé em %.1f%%", at, path[at], 100 * many / FIGHTS)) end
  assert(#path < 2 or alive[2] / FIGHTS >= 0.95, "duas seguidas já são demais")
end)
