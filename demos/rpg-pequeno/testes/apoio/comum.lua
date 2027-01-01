-- SPDX-License-Identifier: MIT
-- O que os testes dividem: as fichas, a conferência, um jogador simples que se simula e a luta do começo ao fim.
local common = {}
common.cards, common.party, common.rules = incluir("batalha/cards.lua"), incluir("batalha/party.lua"), incluir("batalha/rules.lua")
local cards, party, rules = common.cards, common.party, common.rules

common.team = {"dalva", "tiao", "nara"}
-- O que o jogador simulado leva na bolsa, em toda luta.
common.bag = {caldo = 3, cafe = 1, ["folha-amarga"] = 2, ["sal-grosso"] = 1}

function common.equal(got, wanted, what)
  if got ~= wanted then error(what .. ": veio " .. tostring(got) .. ", esperava " .. tostring(wanted), 2) end
end

-- As fichas do teste, de apoio/fichas.lua, com trocas: {["golpe fagulha custo"] = -3, ["golpe novo"] = "fagulha"}. A segunda cria uma ficha
-- copiada de outra. Com `from`, as fichas são as dessa tabela, com o mesmo padrão. Devolve duas funções que fazem as vezes de ficha e fichas.
local own = incluir("testes/apoio/fichas.lua")
function common.reader(changes, from)
  local source = from or own.cards
  local fields, copies = {}, {}
  for key, value in pairs(changes or {}) do
    local kind, name, field = key:match("^(%S+) (%S+) ?(%S*)$")
    if field == "" then copies[kind .. " " .. name] = value else fields[key] = value end
  end
  return function(kind, name, field)
    local changed = fields[kind .. " " .. name .. " " .. field]
    if changed ~= nil then return changed end
    local said = source[kind][copies[kind .. " " .. name] or name][field]
    if said ~= nil then return said end
    return own.defaults[kind][field]
  end, function(kind)
    local names = {}
    for name in pairs(source[kind]) do names[#names + 1] = name end
    for key in pairs(copies) do if key:match("^%S+") == kind then names[#names + 1] = key:match("%S+$") end end
    table.sort(names)
    return names
  end
end
-- As fichas do teste, como cards.load as devolve; e as do jogo, que se têm defeito já param o teste, com a lista deles.
function common.load(changes) return cards.load(common.reader(changes)) end
function common.game()
  local all, flaws = cards.load(ficha, fichas)
  return all or error(table.concat(flaws, "\n"), 2)
end

-- A tabela em texto, com os nomes em ordem: serve para comparar e para guardar. load("return " .. texto) a traz de volta.
function common.text(value)
  if type(value) ~= "table" then return type(value) == "string" and string.format("%q", value) or tostring(value) end
  local keys, parts = {}, {}
  for k in pairs(value) do keys[#keys + 1] = k end
  table.sort(keys, function(a, b) return tostring(a) < tostring(b) end)
  for _, k in ipairs(keys) do parts[#parts + 1] = "[" .. common.text(k) .. "]=" .. common.text(value[k]) end
  return "{" .. table.concat(parts, ",") .. "}"
end
function common.copy(value) return load("return " .. common.text(value))() end

-- A equipe neste nível, com a melhor roupa e a melhor arma que ele deixa vestir, e sem nada de sobra além da bolsa. Sem dizer quem nem o quê, são
-- a equipe e a bolsa comuns.
function common.group(all, level, team, bag)
  local group = assert(party.new(all, team or common.team, level))
  for _, hero in ipairs(group.heroes) do
    for _, slot in ipairs({"arma", "roupa"}) do
      local best = hero.gear[slot]
      for _, name in ipairs(all.names.equipamento) do
        local gear, class = all.equipamento[name], all.heroi[hero.card].classe
        if gear.lugar == slot and gear.nivel <= level and gear.nivel > (best == "" and 0 or all.equipamento[best].nivel) and (#gear.classes == 0 or cards.has(gear.classes, class)) then best = name end
      end
      assert(party.equip(all, hero, slot, best))
    end
  end
  party.rest(all, group)
  group.bag = common.copy(bag or common.bag)
  return group
end

-- O pedido que faz esta opção de rules.options, neste alvo. O que pega todos não leva alvo: todo pedido dos testes sai daqui.
function common.request(option, target)
  return {kind = option.kind, skill = option.skill, item = option.item, target = not option.all and target or nil}
end

-- O golpe de uma opção; nada em defender e fugir.
function common.skill(all, option)
  return all.golpe[option.kind == "attack" and all.rules.ataque or option.skill or option.item and all.item[option.item].golpe or ""]
end

-- O jogador simples: só olha o que a tela mostra e não guarda plano nenhum. Levanta quem caiu, cura quem está com menos de 40% da vida, acorda
-- quem dorme, e no resto bate no inimigo de menos vida com o golpe que mais tira. `draw(n)` é o sorteio dele, à parte do da luta.
function common.play(all, fight, draw)
  local options, me = rules.options(all, fight), rules.actor(fight)
  local function share(i) return rules.fighter(fight, i).hp / rules.stats(all, fight, i).hp end
  local function wakes(skill, i)
    for _, name in ipairs(skill.tira) do if all.estado[name].perde_vez and fight.status[i].states[name] then return true end end
    return false
  end
  local weakest
  for _, i in ipairs(rules.living(fight, "heroes")) do if not weakest or share(i) < share(weakest) then weakest = i end end
  local heal, hit, best
  for _, option in ipairs(options) do
    local skill = common.skill(all, option)
    if skill and not option.why then
      if skill.levanta then return common.request(option, option.targets[1]) end
      if skill.tipo == "cura" and share(weakest) < 0.4 and not heal and cards.has(option.targets, weakest) then heal = common.request(option, weakest) end
      if skill.tipo == "efeito" and cards.friendly(skill) then
        for _, i in ipairs(option.targets) do if i ~= me and wakes(skill, i) then return common.request(option, i) end end
      end
      if skill.tipo == "dano" and option.kind ~= "item" then
        local mine, target = rules.stats(all, fight, me), option.targets[1]
        for _, t in ipairs(option.targets) do if rules.fighter(fight, t).hp < rules.fighter(fight, target).hp then target = t end end
        local power = (skill.usa == "ataque" and mine.attack or mine.spirit) * skill.forca * (option.all and #option.targets or 1)
        local affinity = rules.affinity(all, fight, skill.elemento, target)
        power = power * (affinity == "strong" and all.rules.forte or affinity == "weak" and all.rules.fraco or 1)
        if not best or power > best then best, hit = power, common.request(option, target) end
      end
    end
  end
  if heal then return heal end
  if draw(10) == 1 then return common.request(options[1], options[1].targets[draw(#options[1].targets)]) end  -- de vez em quando, ele se distrai
  return hit
end

-- Um sorteio só do teste, à parte da semente da luta.
function common.random(seed)
  return function(n)
    local value
    value, seed = rules.draw(seed, n)
    return value
  end
end

-- Joga daqui até o fim. `watch(fight, notices, spent)` olha cada pedido, com as instruções que ele gastou.
-- `play` escolhe no lugar do jogador simples, se vier.
function common.finish(all, fight, draw, watch, play)
  local steps, most = 0, all.rules.rodadas_ate * #fight.status
  while fight.stage == "choose" or fight.stage == "auto" do
    coroutine.yield()                                       -- o teto de instruções é por vez, como no jogo
    local before, notices = restam(), nil
    if fight.stage == "auto" then notices = assert(rules.advance(all, fight)) else notices = assert(rules.act(all, fight, (play or common.play)(all, fight, draw))) end
    if watch then watch(fight, notices, before - restam()) end
    steps = steps + 1
    assert(steps <= most, "a luta não acaba")
  end
  return fight
end

function common.fight(all, level, foes, seed, watch)
  local fight = assert(rules.start(all, common.group(all, level), foes, seed))
  return common.finish(all, fight, common.random(~seed), watch)
end

return common
