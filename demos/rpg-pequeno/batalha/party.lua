-- SPDX-License-Identifier: MIT
-- O grupo de quem joga: os heróis, a bolsa e o dinheiro. É o que a batalha recebe e devolve, e o resto do jogo guarda. Só dados:
--   {heroes = {{card = "dalva", level = 1, xp = 0, hp = 29, energy = 12, gear = {arma = "vara-de-acender", roupa = "", amuleto = ""}}},
--    bag = {caldo = 3}, money = 0}
-- Vida 0 é herói caído. `xp` é a que ele tem desde o último nível.
local cards = incluir("batalha/cards.lua")
local has = cards.has
local party = {}

party.stats_names = {hp = "vida", energy = "folego", attack = "ataque", defense = "defesa", spirit = "espirito", agility = "agilidade"}

-- A confere: inteiro entre os dois limites, e tabela só com estes nomes.
function party.whole(value, least, most) return math.type(value) == "integer" and value >= least and value <= most end
function party.only(value, names)
  if type(value) ~= "table" then return false end
  for key in pairs(value) do if not has(names, key) then return false end end
  return true
end
local whole, only = party.whole, party.only

-- As forças do herói com o nível e o que ele veste: hp e energy são a vida e o fôlego cheios.
function party.stats(all, hero)
  local class, stats = all.classe[all.heroi[hero.card].classe], {}
  for stat, field in pairs(party.stats_names) do
    local sum = math.floor(class[field] + class[field .. "_cresce"] * (hero.level - 1))
    for _, slot in ipairs(cards.slots) do
      local gear = all.equipamento[hero.gear[slot]]
      if gear then sum = sum + gear[field] end
    end
    stats[stat] = sum
  end
  return stats
end

-- Os golpes que ele já sabe, na ordem da classe.
function party.skills(all, hero)
  local known = {}
  for _, name in ipairs(all.classe[all.heroi[hero.card].classe].golpes) do
    if all.golpe[name].nivel <= hero.level then known[#known + 1] = name end
  end
  return known
end

-- Quanta experiência vai deste nível ao seguinte; nada no último.
function party.needed(all, hero)
  local class = all.classe[all.heroi[hero.card].classe]
  if hero.level < all.rules.nivel_maximo then return class.xp + class.xp_cresce * (hero.level - 1) end
end

-- Um grupo novo, com o que cada herói veste no começo, a bolsa vazia e todos inteiros.
function party.new(all, names, level)
  if not whole(level, 1, all.rules.nivel_maximo) then return nil, "o nível vai de 1 a " .. all.rules.nivel_maximo end
  if #names < 1 or #names > all.rules.herois_ate then return nil, "o grupo tem de 1 a " .. all.rules.herois_ate .. " heróis" end
  local group, seen = {heroes = {}, bag = {}, money = 0}, {}
  for i, name in ipairs(names) do
    local card = all.heroi[name]
    if not card then return nil, "não há o herói " .. tostring(name) end
    if seen[name] then return nil, name .. " está duas vezes no grupo" end
    seen[name] = true
    group.heroes[i] = {card = name, level = level, xp = 0, gear = {}}
    for _, slot in ipairs(cards.slots) do group.heroes[i].gear[slot] = card[slot] end
  end
  party.rest(all, group)
  return group
end

-- Descansar: todos de pé, com a vida e o fôlego cheios.
function party.rest(all, group)
  for _, hero in ipairs(group.heroes) do
    local stats = party.stats(all, hero)
    hero.hp, hero.energy = stats.hp, stats.energy
  end
end

-- Por que este herói não veste isto neste lugar; nada se veste. "" é tirar.
local function misfit(all, hero, slot, name)
  if not has(cards.slots, slot) then return "não há o lugar " .. tostring(slot) end
  if name == "" then return end
  local gear, class = all.equipamento[name], all.heroi[hero.card].classe
  if not gear then return "não há o equipamento " .. tostring(name) end
  if gear.lugar ~= slot then return name .. " se veste em " .. gear.lugar end
  if gear.nivel > hero.level then return name .. " pede o nível " .. gear.nivel end
  if #gear.classes > 0 and not has(gear.classes, class) then return class .. " não usa " .. name end
end

-- Veste, e devolve o que estava no lugar. Recusado, devolve nada e o motivo. Quem tira e guarda nas coisas do grupo é o resto do jogo.
function party.equip(all, hero, slot, name)
  local why = misfit(all, hero, slot, name)
  if why then return nil, why end
  local before = hero.gear[slot]
  hero.gear[slot] = name
  local stats = party.stats(all, hero)
  hero.hp, hero.energy = math.min(hero.hp, stats.hp), math.min(hero.energy, stats.energy)
  return before
end

-- Dá experiência. Cada nível novo soma à vida e ao fôlego o que o cheio cresceu. `tell(what, more)` recebe level e learned.
function party.gain(all, hero, xp, tell)
  hero.xp = hero.xp + xp
  local needed = party.needed(all, hero)
  while needed and hero.xp >= needed do
    local before, known = party.stats(all, hero), #party.skills(all, hero)
    hero.xp, hero.level = hero.xp - needed, hero.level + 1
    local after = party.stats(all, hero)
    hero.hp, hero.energy = hero.hp + after.hp - before.hp, hero.energy + after.energy - before.energy
    tell("level", {amount = hero.level})
    if #party.skills(all, hero) > known then
      for _, name in ipairs(party.skills(all, hero)) do if all.golpe[name].nivel == hero.level then tell("learned", {name = name}) end end
    end
    needed = party.needed(all, hero)
  end
  if not needed then hero.xp = 0 end
end

local MOST_MONEY = 1 << 52                                  -- o Ateliê grava número como double: daqui para cima ele perderia o fim

-- O que há de errado num grupo que veio de fora, como o de uma partida guardada; nada se está certo.
function party.flaw(all, group)
  if not only(group, {"heroes", "bag", "money"}) or type(group.heroes) ~= "table" or type(group.bag) ~= "table" then return "o grupo tem heroes, bag e money" end
  if not whole(group.money, 0, MOST_MONEY) then return "money: não é um dinheiro possível" end
  local count, seen = 0, {}
  for _ in pairs(group.heroes) do count = count + 1 end
  if count ~= #group.heroes or not whole(count, 1, all.rules.herois_ate) then return "heroes: são de 1 a " .. all.rules.herois_ate .. ", em lista" end
  for i, hero in ipairs(group.heroes) do
    local at = "heroes[" .. i .. "]"
    if not only(hero, {"card", "level", "xp", "hp", "energy", "gear"}) then return at .. ": não é um herói" end
    if not all.heroi[hero.card or ""] or seen[hero.card] then return at .. ".card: não há este herói, ou ele está duas vezes" end
    seen[hero.card] = true
    if not whole(hero.level, 1, all.rules.nivel_maximo) then return at .. ".level: vai de 1 a " .. all.rules.nivel_maximo end
    if not whole(hero.xp, 0, (party.needed(all, hero) or 1) - 1) then return at .. ".xp: não é a deste nível" end
    if not only(hero.gear, cards.slots) then return at .. ".gear: tem " .. table.concat(cards.slots, ", ") end
    for _, slot in ipairs(cards.slots) do
      local why = misfit(all, hero, slot, hero.gear[slot])
      if why then return at .. ".gear." .. slot .. ": " .. why end
    end
    local stats = party.stats(all, hero)
    if not whole(hero.hp, 0, stats.hp) then return at .. ".hp: vai de 0 a " .. stats.hp end
    if not whole(hero.energy, 0, stats.energy) then return at .. ".energy: vai de 0 a " .. stats.energy end
  end
  for name, many in pairs(group.bag) do
    if not all.item[name] then return "bag: não há o item " .. tostring(name) end
    if not whole(many, 1, all.rules.item_ate) then return "bag." .. name .. ": vai de 1 a " .. all.rules.item_ate end
  end
end

return party
