-- SPDX-License-Identifier: MIT
-- A batalha por turno. Não sabe nada de tela, som, arquivo nem hora, e não traz número do jogo: todos vêm das fichas. A luta é uma tabela só de
-- números, textos, sim ou não e listas, e anda por pedidos pequenos:
--   fight.stage == "choose"   um herói espera: rules.options diz o que dá para fazer, e rules.act faz
--   fight.stage == "auto"     é a vez de um inimigo, ou de quem perdeu a vez: rules.advance
--   "won", "lost" ou "fled"   acabou. fight.party é o grupo como ficou
-- Cada pedido devolve os avisos em ordem, para o desenho e o som. O README diz quais são.
--
-- Quem luta tem um número: os heróis primeiro, na ordem do grupo, e depois os inimigos.
-- O sorteio é todo por semente, e ela fica na luta: guardada no meio, continua como continuaria.
local cards, party = incluir("batalha/cards.lua"), incluir("batalha/party.lua")
local has, whole, only = cards.has, party.whole, party.only
local rules = {}
local choose                                                -- a decisão do inimigo, de foes.lua

-- A semente tem 52 bits porque o Ateliê grava número como double: com 64, os últimos se perderiam ao gravar.
local SEED_MASK = (1 << 52) - 1

-- O sorteio: um inteiro de 1 a n, e a semente seguinte. Só conta com inteiros, e com a mesma semente responde sempre igual.
function rules.draw(seed, n)
  seed = seed + 0x9E3779B97F4A7C15 & SEED_MASK
  local mixed = (seed ~ seed >> 30) * 0xBF58476D1CE4E5B9
  mixed = (mixed ~ mixed >> 27) * 0x94D049BB133111EB
  return ((mixed ~ mixed >> 31) >> 1) % n + 1, seed
end
local function roll(fight, n)
  local drawn
  drawn, fight.seed = rules.draw(fight.seed, n)
  return drawn
end

local function copy(value)
  if type(value) ~= "table" then return value end
  local new = {}
  for k, v in pairs(value) do new[k] = copy(v) end
  return new
end

-- ---- quem luta ----
function rules.is_hero(fight, i) return i <= #fight.party.heroes end
function rules.fighter(fight, i) return fight.party.heroes[i] or fight.foes[i - #fight.party.heroes] end
function rules.actor(fight) return fight.order[fight.at] end
local is_hero, fighter = rules.is_hero, rules.fighter

-- Os que estão de pé num lado, "heroes" ou "foes".
function rules.living(fight, side)
  local list, first = {}, side == "foes" and #fight.party.heroes or 0
  for i = first + 1, first + #(side == "foes" and fight.foes or fight.party.heroes) do
    if fighter(fight, i).hp > 0 then list[#list + 1] = i end
  end
  return list
end

-- As forças de agora: as do herói ou do inimigo, com a fase e os estados. hp e energy são os cheios, e não mudam na luta.
function rules.stats(all, fight, i)
  local one, stats = fighter(fight, i), {}
  local card = all.inimigo[one.card]
  if is_hero(fight, i) then stats = party.stats(all, one) else
    for stat, field in pairs(party.stats_names) do stats[stat] = card[field] end
  end
  for stat, field in pairs(party.stats_names) do
    if stat ~= "hp" and stat ~= "energy" then
      local value, phase = stats[stat], all.fase[one.phase or ""]
      if phase then value = value * phase[field] end
      for _, name in ipairs(all.names.estado) do
        if fight.status[i].states[name] then value = value * all.estado[name][field] end
      end
      stats[stat] = value
    end
  end
  return stats
end

-- As regras que valem para este inimigo agora: as da fase, ou as da ficha dele.
function rules.decisions(all, fight, i)
  local foe = fighter(fight, i)
  return foe.phase ~= "" and all.fase[foe.phase].decisoes or all.inimigo[foe.card].decisoes
end

local function foe_element(all, foe)
  local phase = all.fase[foe.phase]
  return phase and phase.elemento ~= "" and phase.elemento or all.inimigo[foe.card].elemento
end

-- "strong", "weak" ou nada: como este elemento pega neste alvo. O inimigo tem o dele; o herói, o que a roupa e o resto protegem.
function rules.affinity(all, fight, element, i)
  local card, one = all.elemento[element], fighter(fight, i)
  if not card then return end
  if is_hero(fight, i) then
    for _, slot in ipairs(cards.slots) do
      local gear = all.equipamento[one.gear[slot]]
      if gear and has(gear.protege, element) then return "weak" end
    end
    return
  end
  local other = foe_element(all, one)
  return has(card.forte, other) and "strong" or has(card.fraco, other) and "weak" or nil
end

local function resists(all, fight, i, state)
  local one = fighter(fight, i)
  if not is_hero(fight, i) then return has(all.inimigo[one.card].resiste, state) end
  for _, slot in ipairs(cards.slots) do
    local gear = all.equipamento[one.gear[slot]]
    if gear and has(gear.resiste, state) then return true end
  end
  return false
end

-- Em quem este golpe pode ser feito agora, e se pega todos de uma vez, sem escolher.
function rules.targets(fight, i, skill)
  if skill.alvo == "quem usa" then return {i}, true end
  local friendly, list = cards.friendly(skill), {}
  local heroes = friendly == is_hero(fight, i)
  local first, last = heroes and 1 or #fight.party.heroes + 1, heroes and #fight.party.heroes or #fight.status
  for t = first, last do
    if (fighter(fight, t).hp > 0) ~= skill.levanta then list[#list + 1] = t end
  end
  return list, skill.alvo == "todos os inimigos" or skill.alvo == "todos os aliados"
end

local function loses_turn(all, fight, i)
  for name in pairs(fight.status[i].states) do if all.estado[name].perde_vez then return true end end
  return false
end

-- ---- o que acontece com alguém ----
local function fall(fight, i, tell)
  fighter(fight, i).hp = 0
  fight.status[i] = {states = {}, guard = false}
  tell("fallen", {target = i})
end

-- O inimigo entra nas fases que a vida dele já alcançou. Os estados de antes acabam.
local function phases(all, fight, i, tell)
  local foe = fighter(fight, i)
  if is_hero(fight, i) then return end
  local card = all.inimigo[foe.card]
  local following = foe.phase == "" and card.fase or foe.phase ~= "" and all.fase[foe.phase].depois
  while following ~= "" and foe.hp * 100 <= all.fase[following].vida_ate * card.vida do
    foe.phase = following
    fight.status[i].states = {}
    tell("phase", {who = i, name = following})
    following = all.fase[following].depois
  end
end

local function lose(all, fight, i, amount, tell)
  local one = fighter(fight, i)
  one.hp = math.max(0, one.hp - amount)
  if one.hp == 0 then fall(fight, i, tell) else phases(all, fight, i, tell) end
end

local function set_state(all, fight, user, i, name, chance, tell)
  local state, states = all.estado[name], fight.status[i].states
  if resists(all, fight, i, name) then return tell("resist", {target = i, name = name}) end
  if roll(fight, 100) > chance then return end
  local turns = state.turnos_de + roll(fight, state.turnos_ate - state.turnos_de + 1) - 1
  if user == i then turns = turns + 1 end                   -- a vez de agora, que já está acabando, não conta
  states[name] = math.max(states[name] or 0, turns)
  tell("state", {target = i, name = name})
end

-- A conta do dano, com os sorteios dela.
local function damage(all, fight, user, i, skill, element)
  local set, physical = all.rules, skill.usa == "ataque"
  local mine, theirs = rules.stats(all, fight, user), rules.stats(all, fight, i)
  local amount = (physical and mine.attack or mine.spirit) * skill.forca + skill.soma
  amount = amount * set.defesa_metade / (set.defesa_metade + (physical and theirs.defense or theirs.spirit))
  local affinity = rules.affinity(all, fight, element, i)
  if affinity then amount = amount * (affinity == "strong" and set.forte or set.fraco) end
  local critical = roll(fight, 100) <= set.critico
  if critical then amount = amount * set.critico_forca end
  amount = amount * (100 - set.variacao + roll(fight, 2 * set.variacao + 1) - 1) / 100
  if fight.status[i].guard then amount = amount * set.guarda end
  return math.max(set.dano_minimo, math.floor(amount)), affinity, critical
end

local function hits(all, fight, user, i, skill)
  local set, bonus = all.rules, 0
  for name in pairs(fight.status[user].states) do bonus = bonus + all.estado[name].acerto end
  local quicker = rules.stats(all, fight, user).agility - rules.stats(all, fight, i).agility
  local chance = skill.acerto + bonus + quicker * set.acerto_agilidade
  return roll(fight, 100) <= math.max(set.acerto_minimo, math.min(set.acerto_maximo, chance))
end

-- Faz o golpe, alvo por alvo. `element` é o dele ou, no ataque comum, o da arma.
local function perform(all, fight, user, skill, targets, element, tell)
  for _, i in ipairs(targets) do
    local one, full = fighter(fight, i), nil
    if not cards.friendly(skill) and not hits(all, fight, user, i, skill) then tell("miss", {target = i}) goto continue end
    if skill.tipo == "dano" then
      local amount, affinity, critical = damage(all, fight, user, i, skill, element)
      tell("hit", {target = i, amount = amount, affinity = affinity, critical = critical or nil})
      for _, name in ipairs(all.names.estado) do
        if all.estado[name].acorda and fight.status[i].states[name] and amount > 0 then
          fight.status[i].states[name] = nil
          tell("over", {target = i, name = name})
        end
      end
      lose(all, fight, i, amount, tell)
      if one.hp == 0 then goto continue end
    end
    full = rules.stats(all, fight, i)
    if skill.tipo == "cura" then
      local mine = rules.stats(all, fight, user)
      local amount = math.floor((skill.usa == "ataque" and mine.attack or mine.spirit) * skill.forca + skill.soma)
      amount = math.max(0, math.min(amount, full.hp - one.hp))
      if skill.levanta then amount = math.max(1, amount) tell("raised", {target = i}) end
      one.hp = one.hp + amount
      if amount > 0 then tell("heal", {target = i, amount = amount}) end
    end
    if skill.folego > 0 then
      local amount = math.min(skill.folego, full.energy - one.energy)
      one.energy = one.energy + amount
      if amount > 0 then tell("energy", {target = i, amount = amount}) end
    end
    for _, name in ipairs(skill.tira) do
      if fight.status[i].states[name] then
        fight.status[i].states[name] = nil
        tell("over", {target = i, name = name})
      end
    end
    if skill.estado ~= "" then set_state(all, fight, user, i, skill.estado, skill.chance, tell) end
    ::continue::
  end
end

-- ---- a volta dos turnos ----
local function win(all, fight, tell)
  local xp, money = 0, 0
  fight.stage = "won"
  tell("won")
  for _, foe in ipairs(fight.foes) do
    local card = all.inimigo[foe.card]
    xp, money = xp + card.xp, money + card.dinheiro
  end
  for _, i in ipairs(rules.living(fight, "heroes")) do      -- quem está caído não aprende
    tell("xp", {who = i, amount = xp})
    party.gain(all, fighter(fight, i), xp, function(what, more) more.who = i tell(what, more) end)
  end
  fight.party.money = fight.party.money + money
  tell("money", {amount = money})
  for _, foe in ipairs(fight.foes) do
    local card, bag = all.inimigo[foe.card], fight.party.bag
    if card.deixa ~= "" and roll(fight, 100) <= card.chance and (bag[card.deixa] or 0) < all.rules.item_ate then
      bag[card.deixa] = (bag[card.deixa] or 0) + 1
      tell("found", {name = card.deixa})
    end
  end
end

-- Verdade se a luta acabou, com os avisos do fim.
local function ended(all, fight, tell)
  if #rules.living(fight, "heroes") == 0 then
    fight.stage = "lost"
    tell("lost")
  elseif #rules.living(fight, "foes") == 0 then win(all, fight, tell) end
  return fight.stage ~= "choose" and fight.stage ~= "auto"
end

local function new_round(all, fight, tell)
  fight.round, fight.at, fight.order = fight.round + 1, 1, {}
  local agility = {}
  for i = 1, #fight.status do
    if fighter(fight, i).hp > 0 then
      fight.order[#fight.order + 1] = i
      agility[i] = rules.stats(all, fight, i).agility
    end
  end
  table.sort(fight.order, function(a, b)                    -- no empate, o de número menor: a ordem nunca depende da máquina
    if agility[a] ~= agility[b] then return agility[a] > agility[b] end
    return a < b
  end)
  tell("round", {amount = fight.round})
end

-- Abre a vez do próximo de pé.
local function next_turn(all, fight, tell)
  repeat
    if fight.at == #fight.order and fight.round == all.rules.rodadas_ate then  -- ninguém derruba ninguém: sem este limite, a luta não acabaria
      fight.stage = "lost"
      tell("exhausted")
      return tell("lost")
    end
    fight.at = fight.at + 1
    if fight.at > #fight.order then new_round(all, fight, tell) end
  until fighter(fight, rules.actor(fight)).hp > 0
  local i = rules.actor(fight)
  fight.status[i].guard = false
  fight.stage = is_hero(fight, i) and not loses_turn(all, fight, i) and "choose" or "auto"
  tell("turn", {who = i})
end

-- Fecha a vez. Se o que se fez já acabou a luta, nada mais acontece. Se não, o veneno e parecidos contam, os estados gastam um turno, e passa adiante.
local function end_turn(all, fight, tell)
  if ended(all, fight, tell) then return end
  local i = rules.actor(fight)
  for _, name in ipairs(all.names.estado) do
    local one, state, states = fighter(fight, i), all.estado[name], fight.status[i].states
    if states[name] and one.hp > 0 then
      local full = rules.stats(all, fight, i).hp
      if state.vida < 0 then
        local amount = math.max(1, math.floor(full * -state.vida / 100))
        tell("hurt", {target = i, amount = amount, name = name})
        lose(all, fight, i, amount, tell)
      elseif state.vida > 0 and one.hp < full then
        local amount = math.min(full - one.hp, math.max(1, math.floor(full * state.vida / 100)))
        one.hp = one.hp + amount
        tell("heal", {target = i, amount = amount, name = name})
      end
      states = fight.status[i].states                       -- quem caiu ou mudou de fase perdeu os de antes
      if states[name] then
        states[name] = states[name] - 1
        if states[name] == 0 then
          states[name] = nil
          tell("over", {target = i, name = name})
        end
      end
    end
  end
  if not ended(all, fight, tell) then next_turn(all, fight, tell) end
end

local function teller()
  local notices = {}
  return notices, function(what, more)
    local notice = more or {}
    notice.what = what
    notices[#notices + 1] = notice
  end
end

-- ---- os pedidos ----

-- Começa a luta. O grupo é copiado: o de fora não muda. `seed` é um inteiro sorteado pelo jogo. Devolve a luta e os primeiros avisos, ou nada e o motivo.
function rules.start(all, group, foes, seed)
  local why = party.flaw(all, group)
  if why then return nil, "grupo: " .. why end
  local card = all.grupo[foes]
  if not card then return nil, "não há o grupo de inimigos " .. tostring(foes) end
  if math.type(seed) ~= "integer" then return nil, "a semente é um inteiro" end
  local fight = {group = foes, seed = seed & SEED_MASK, round = 0, order = {}, at = 0, stage = "auto", tries = 0, party = copy(group), foes = {}, status = {}}
  for i, name in ipairs(card.inimigos) do
    fight.foes[i] = {card = name, hp = all.inimigo[name].vida, energy = all.inimigo[name].folego, phase = ""}
  end
  for i = 1, #fight.party.heroes + #fight.foes do fight.status[i] = {states = {}, guard = false} end
  if #rules.living(fight, "heroes") == 0 then return nil, "ninguém do grupo está de pé" end
  local notices, tell = teller()
  next_turn(all, fight, tell)
  return fight, notices
end

-- Tudo o que o herói da vez pode pedir. O que não dá agora vem também, com `why`, para a tela mostrar apagado:
--   {kind = "attack", targets = {4, 5}}
--   {kind = "skill", skill = "fagulha", cost = 3, targets = {4, 5}}     com all = true, pega todos, e não se diz o alvo
--   {kind = "item", item = "caldo", many = 2, targets = {1, 2, 3}}
--   {kind = "defend"}     {kind = "flee", chance = 50}
function rules.options(all, fight)
  if fight.stage ~= "choose" then return {} end
  local i, list = rules.actor(fight), {}
  local function add(option, skill)
    option.targets, option.all = rules.targets(fight, i, skill)
    option.all = option.all or nil
    if #option.targets == 0 then option.why = "não há em quem usar" end
    if option.cost and option.cost > fighter(fight, i).energy then option.why = "falta fôlego" end
    list[#list + 1] = option
  end
  add({kind = "attack"}, all.golpe[all.rules.ataque])
  for _, name in ipairs(party.skills(all, fighter(fight, i))) do
    add({kind = "skill", skill = name, cost = all.golpe[name].custo}, all.golpe[name])
  end
  for _, name in ipairs(all.names.item) do
    if fight.party.bag[name] then add({kind = "item", item = name, many = fight.party.bag[name]}, all.golpe[all.item[name].golpe]) end
  end
  list[#list + 1] = {kind = "defend"}
  local chance = math.min(100, all.rules.fuga + fight.tries * all.rules.fuga_cresce)
  list[#list + 1] = {kind = "flee", chance = chance, why = not all.grupo[fight.group].foge and "desta luta não se foge" or nil}
  return list
end

-- Faz o que o herói da vez pediu, como {kind = "skill", skill = "fagulha", target = 4}, e fecha a vez dele. Devolve os avisos; recusado, nada e o
-- motivo, e a luta fica como estava.
function rules.act(all, fight, action)
  if fight.stage ~= "choose" then return nil, "não é a vez de um herói" end
  if type(action) ~= "table" then return nil, "o pedido é uma tabela, como {kind = \"defend\"}" end
  local option
  for _, one in ipairs(rules.options(all, fight)) do
    if one.kind == action.kind and one.skill == action.skill and one.item == action.item then option = one break end
  end
  if not option then return nil, "isto ele não pode fazer: " .. tostring(action.skill or action.item or action.kind) end
  if option.why then return nil, option.why end
  if option.all and action.target then return nil, "este pega todos: não se diz o alvo" end
  if option.targets and not option.all and not has(option.targets, action.target) then return nil, "alvo que não serve: " .. tostring(action.target) end

  local i, notices, tell = rules.actor(fight), teller()
  local one, targets = fighter(fight, i), option.all and option.targets or {action.target}
  if option.kind == "attack" then
    local skill, weapon = all.golpe[all.rules.ataque], all.equipamento[one.gear.arma]
    tell("attack", {who = i, target = action.target, name = all.rules.ataque})
    perform(all, fight, i, skill, targets, skill.elemento ~= "" and skill.elemento or weapon and weapon.elemento or "", tell)
  elseif option.kind == "skill" then
    local skill = all.golpe[option.skill]
    one.energy = one.energy - skill.custo
    tell("skill", {who = i, target = action.target, name = option.skill})
    perform(all, fight, i, skill, targets, skill.elemento, tell)
  elseif option.kind == "item" then
    local bag, skill = fight.party.bag, all.golpe[all.item[option.item].golpe]
    bag[option.item] = option.many > 1 and option.many - 1 or nil
    tell("item", {who = i, target = action.target, name = option.item})
    perform(all, fight, i, skill, targets, skill.elemento, tell)
  elseif option.kind == "defend" then
    local amount = math.min(all.rules.guarda_folego, rules.stats(all, fight, i).energy - one.energy)
    fight.status[i].guard, one.energy = true, one.energy + amount
    tell("defend", {who = i, amount = amount})
  else
    if roll(fight, 100) <= option.chance then
      fight.stage = "fled"
      tell("fled", {who = i})
      return notices
    end
    fight.tries = fight.tries + 1
    tell("trapped", {who = i})
  end
  end_turn(all, fight, tell)
  return notices
end

-- A vez de quem não escolhe: um inimigo, ou quem perdeu a vez. Faz uma só, e devolve os avisos.
function rules.advance(all, fight)
  if fight.stage ~= "auto" then return nil, "não é a vez de um inimigo" end
  local i, notices, tell = rules.actor(fight), teller()
  if loses_turn(all, fight, i) then tell("lost_turn", {who = i}) else
    local name, target = choose(all, fight, i, function(n) return roll(fight, n) end)
    local skill, foe = all.golpe[name], fighter(fight, i)
    foe.energy = foe.energy - skill.custo
    tell(name == all.rules.ataque and "attack" or "skill", {who = i, target = target, name = name})
    perform(all, fight, i, skill, target and {target} or rules.targets(fight, i, skill), skill.elemento, tell)
  end
  end_turn(all, fight, tell)
  return notices
end

-- ---- fora da luta ----
-- O item serve fora dela? Serve o que cura, levanta ou dá fôlego aos do grupo. Estado só existe na luta.
function rules.useful(all, item)
  local skill = all.golpe[all.item[item].golpe]
  return cards.friendly(skill) and (skill.tipo == "cura" or skill.folego > 0)
end
-- Pega o grupo todo de uma vez? Então não se pergunta em quem.
function rules.whole(all, item) return all.golpe[all.item[item].golpe].alvo == "todos os aliados" end
-- Usa um item da bolsa, com a conta da luta. `i` é o herói que o recebe, e é a força dele que conta; no que pega todos, é quem o usa. O grupo que se dá
-- não muda: devolve outro, e os avisos. Se não serve ou não mudaria nada, devolve nada e o motivo, e o item não se gasta.
function rules.use(all, group, item, i)
  if not group.bag[item] then return nil, "não há este item na bolsa" end
  if not rules.useful(all, item) then return nil, "este item só serve na luta" end
  if not group.heroes[i] then return nil, "não há este herói" end
  local fight = {party = copy(group), foes = {}, status = {}, seed = 0}
  for at = 1, #group.heroes do fight.status[at] = {states = {}, guard = false} end
  local skill = copy(all.golpe[all.item[item].golpe])
  skill.estado = ""
  local targets, whole = rules.targets(fight, i, skill)
  if skill.alvo == "quem usa" and fighter(fight, i).hp == 0 then targets = {} end
  if not whole then targets = has(targets, i) and {i} or {} end
  local notices, tell = teller()
  perform(all, fight, i, skill, targets, "", tell)
  if #notices == 0 then return nil, "não muda nada" end
  local bag = fight.party.bag
  bag[item] = bag[item] > 1 and bag[item] - 1 or nil
  return fight.party, notices
end

-- ---- a luta que veio de fora ----
local STAGES = {"choose", "auto", "won", "lost", "fled"}

local function is_list(value, size)
  local count = 0
  if type(value) ~= "table" then return false end
  for _ in pairs(value) do count = count + 1 end
  return count == #value and (not size or count == size)
end

-- O que há de errado numa luta guardada; nada se ela está certa e pode continuar. Use antes de continuar uma que veio do disco.
function rules.flaw(all, fight)
  if not only(fight, {"group", "seed", "round", "order", "at", "stage", "tries", "party", "foes", "status"}) then return "não é uma luta" end
  local why = party.flaw(all, fight.party)
  if why then return "party: " .. why end
  local card = all.grupo[fight.group or ""]
  if not card then return "group: não há este grupo de inimigos" end
  if not whole(fight.seed, 0, SEED_MASK) then return "seed: não é uma semente" end
  if not whole(fight.round, 1, all.rules.rodadas_ate) or not whole(fight.tries, 0, SEED_MASK) then return "round e tries: são contas de 1 e de 0 para cima, e round vai até " .. all.rules.rodadas_ate end
  if not has(STAGES, fight.stage) then return "stage: não há este momento" end
  if not is_list(fight.foes, #card.inimigos) then return "foes: o grupo tem " .. #card.inimigos end
  for i, foe in ipairs(fight.foes) do
    local at, kind = "foes[" .. i .. "]", all.inimigo[card.inimigos[i]]
    if not only(foe, {"card", "hp", "energy", "phase"}) or foe.card ~= card.inimigos[i] then return at .. ": não é " .. card.inimigos[i] end
    if not whole(foe.hp, 0, kind.vida) then return at .. ".hp: vai de 0 a " .. kind.vida end
    if not whole(foe.energy, 0, kind.folego) then return at .. ".energy: vai de 0 a " .. kind.folego end
    local phase = kind.fase
    while phase ~= "" and phase ~= foe.phase do phase = all.fase[phase].depois end
    if foe.phase ~= phase then return at .. ".phase: não é uma fase dele" end
  end
  local many = #fight.party.heroes + #fight.foes
  if not is_list(fight.status, many) then return "status: são " .. many end
  for i, status in ipairs(fight.status) do
    local at = "status[" .. i .. "]"
    if not only(status, {"states", "guard"}) or type(status.guard) ~= "boolean" or type(status.states) ~= "table" then return at .. ": tem states e guard" end
    for name, turns in pairs(status.states) do
      if not all.estado[name] then return at .. ": não há o estado " .. tostring(name) end
      if not whole(turns, 1, all.estado[name].turnos_ate + 1) then return at .. ".states." .. name .. ": são turnos demais, ou de menos" end
      if fighter(fight, i).hp == 0 then return at .. ": quem caiu não tem estado" end
    end
  end
  local seen = {}
  if not is_list(fight.order) or #fight.order == 0 then return "order: falta a ordem dos turnos" end
  for _, i in ipairs(fight.order) do
    if not whole(i, 1, many) or seen[i] then return "order: cada um aparece uma vez" end
    seen[i] = true
  end
  if not whole(fight.at, 1, #fight.order) then return "at: vai de 1 a " .. #fight.order end
  local heroes, foes, i = #rules.living(fight, "heroes"), #rules.living(fight, "foes"), rules.actor(fight)
  local stage = heroes == 0 and "lost" or foes == 0 and "won" or is_hero(fight, i) and not loses_turn(all, fight, i) and "choose" or "auto"
  if fight.stage == "fled" and card.foge and heroes > 0 and foes > 0 then return end
  if fight.stage == "lost" and heroes > 0 and foes > 0 and fight.round == all.rules.rodadas_ate and fight.at == #fight.order then return end
  if fight.stage ~= stage then return "stage: é " .. fight.stage .. ", e por quem está de pé seria " .. stage end
  if (stage == "choose" or stage == "auto") and fighter(fight, i).hp == 0 then return "at: a vez é de quem caiu" end
end

choose = incluir("batalha/foes.lua")(rules)
return rules
