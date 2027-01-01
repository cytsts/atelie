-- SPDX-License-Identifier: MIT
-- A medida do equilíbrio, que demora: mil lutas contra cada grupo de inimigos, com a equipe no nível que a ficha do grupo espera.
local common = incluir("testes/apoio/comum.lua")
local FIGHTS = 1000

local function measure(all, foes, level)
  local won, rounds, hp, down, needed = 0, 0, 0, 0, 0
  for seed = 1, FIGHTS do
    local fight = common.fight(all, level, foes, seed)
    rounds = rounds + fight.round
    if fight.stage == "won" then
      won = won + 1
      for _, hero in ipairs(fight.party.heroes) do
        hp, down = hp + hero.hp / common.party.stats(all, hero).hp / #fight.party.heroes, down + (hero.hp == 0 and 1 or 0)
      end
    end
  end
  for _, name in ipairs(all.grupo[foes].inimigos) do needed = needed + all.inimigo[name].xp end
  needed = (common.party.needed(all, {card = common.team[1], level = level}) or 0) / needed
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
      local below, same, above = measure(all, foes, math.max(1, level - 1)), measure(all, foes, level), measure(all, foes, level + 1)
      assert(below < same and same < above, foes .. ": o nível não pesa")
    end
  end
end)

-- Uma descida: lutas seguidas no nível 5, com a mesma bolsa e sem descansar. Diz de quantas em quantas a masmorra precisa de um lugar de descanso.
teste("duas lutas seguidas sem descansar se aguentam, e cada uma a mais pesa", function()
  local all, alive = common.game(), {0, 0, 0, 0}
  for seed = 1, FIGHTS do
    local group = common.group(all, 5)
    for at, foes in ipairs({"chamine", "fogao-velho", "escoras", "turno-da-noite"}) do
      local fight = assert(common.rules.start(all, group, foes, seed * 10 + at))
      common.finish(all, fight, common.random(~(seed * 10 + at)))
      if fight.stage ~= "won" then break end
      group, alive[at] = fight.party, alive[at] + 1
    end
  end
  for at, many in ipairs(alive) do dizer(string.format("%d seguidas, sem descansar: de pé em %.1f%%", at, 100 * many / FIGHTS)) end
  assert(alive[2] / FIGHTS >= 0.95, "duas seguidas já são demais")
end)
