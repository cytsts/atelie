-- SPDX-License-Identifier: MIT
-- As regras do truco em dupla. Não sabe nada de tela, som, arquivo nem hora, e não conhece nenhuma variante pelo nome: o que muda de
-- uma região para outra vem na tabela da variante. A partida inteira é uma tabela só de números, textos, sim ou não e listas.
--
-- Os jogadores são 1, 2, 3 e 4, na ordem em que jogam. As duplas são 1 (jogadores 1 e 3) e 2 (jogadores 2 e 4).
-- Carta é um texto: o valor e a letra do naipe. "4P" é o quatro de paus.
--
-- O sorteio é todo por semente, e as sementes ficam na partida: state.seed é a das cartas, e state.machine_seed, a da máquina. Por isso a
-- partida gravada no meio continua como continuaria. As duas primeiras vêm de fora, e uma não sai da outra: quem soubesse a das cartas saberia
-- a mão de todos.
local rules = {}

-- A semente tem 52 bits porque o Ateliê grava número como double: com 64, os últimos se perderiam ao gravar.
local SEED_MASK = (1 << 52) - 1

function rules.team(player) return (player - 1) % 2 + 1 end
function rules.next_player(player) return player % 4 + 1 end

local function index(list, value)
  for i, item in ipairs(list) do if item == value then return i end end
end

local function copy(value)
  if type(value) ~= "table" then return value end
  local new = {}
  for k, v in pairs(value) do new[k] = copy(v) end
  return new
end

-- O sorteio: um inteiro de 1 a n, e a semente seguinte. Só conta com inteiros, e com a mesma semente responde sempre igual.
function rules.draw(seed, n)
  seed = seed + 0x9E3779B97F4A7C15 & SEED_MASK
  local mixed = (seed ~ seed >> 30) * 0xBF58476D1CE4E5B9
  mixed = (mixed ~ mixed >> 27) * 0x94D049BB133111EB
  return ((mixed ~ mixed >> 31) >> 1) % n + 1, seed
end

function rules.deck(variant)
  local cards = {}
  for _, rank in ipairs(variant.order) do
    for _, suit in ipairs(variant.suits) do cards[#cards + 1] = rank .. suit end
  end
  return cards
end

-- A força de cada carta nesta mão: o lugar na ordem, e acima de todas as manilhas. Força igual é empate.
function rules.strengths(variant, vira)
  local strength, top = {}, #variant.order
  local turned = variant.manilhas == "vira" and variant.order[index(variant.order, vira:sub(1, 1)) % top + 1]
  for place, rank in ipairs(variant.order) do
    for value, suit in ipairs(variant.suits) do
      local fixed = not turned and index(variant.manilhas, rank .. suit)
      strength[rank .. suit] = rank == turned and top + value or fixed and top + fixed or place
    end
  end
  return strength
end

local function deal(variant, state)
  local cards, j = rules.deck(variant), nil
  for i = #cards, 2, -1 do
    j, state.seed = rules.draw(state.seed, i)
    cards[i], cards[j] = cards[j], cards[i]
  end
  state.hands = {{}, {}, {}, {}}
  for i = 1, 12 do table.insert(state.hands[(i - 1) % 4 + 1], cards[i]) end
  state.vira = variant.manilhas == "vira" and cards[13] or nil
  state.first = rules.next_player(state.dealer)               -- o "mão": quem abre
  state.turn, state.stage = state.first, "play"
  state.tricks = {{leader = state.first, plays = {}}}
  state.level, state.worth = 1, variant.stakes[1]
  state.asked, state.raiser, state.caller, state.resume = nil, nil, nil, nil
  state.closed, state.blind, state.shown = false, false, nil
  state.result = nil
  local near = {state.score[1] >= variant.last.score, state.score[2] >= variant.last.score}
  if near[1] and near[2] then
    if variant.iron then state.closed, state.blind, state.worth = true, true, variant.iron.worth end
  elseif near[1] or near[2] then
    state.closed, state.stage, state.shown = true, "last", near[1] and 1 or 2
    if rules.team(state.first) ~= state.shown then state.turn = rules.next_player(state.first) end
  end
end

-- Uma partida nova. As duas sementes são inteiros sorteados fora daqui, um de cada vez; só contam os 52 bits de baixo.
function rules.new_game(variant, seed, machine_seed)
  assert(math.type(seed) == "integer" and math.type(machine_seed) == "integer", "as sementes são dois inteiros")
  seed, machine_seed = seed & SEED_MASK, machine_seed & SEED_MASK
  assert(seed ~= machine_seed, "a semente da máquina não pode ser a das cartas")
  local state = {variant = variant.name, score = {0, 0}, machine_seed = machine_seed}
  state.dealer, state.seed = rules.draw(seed, 4)
  deal(variant, state)
  return state
end

-- Dá as cartas da mão seguinte. Só vale em "scored", que é quando a tela mostra o que aconteceu.
function rules.next_hand(variant, state)
  if state.stage ~= "scored" then return nil, "a mão ainda não acabou" end
  state.dealer = rules.next_player(state.dealer)
  deal(variant, state)
  return true
end

-- Tudo o que quem está na vez pode fazer:
--   {kind = "play", card = "4P"}   jogar a carta; na mão de ferro, {kind = "play", place = 2}, porque ninguém as vê
--   {kind = "raise"}               pedir truco, ou o aumento seguinte; em resposta a um pedido, aceita e pede mais
--   {kind = "accept"}              aceitar o pedido, ou jogar a mão de onze
--   {kind = "run"}                 correr
function rules.actions(variant, state)
  local list = {}
  local function can_raise(level) return not state.closed and level < #variant.stakes end
  if state.stage == "play" then
    for place, card in ipairs(state.hands[state.turn]) do
      list[place] = state.blind and {kind = "play", place = place} or {kind = "play", card = card}
    end
    if can_raise(state.level) and state.raiser ~= rules.team(state.turn) then list[#list + 1] = {kind = "raise"} end
  elseif state.stage == "reply" then
    list = {{kind = "accept"}, {kind = "run"}}
    if can_raise(state.asked) then list[3] = {kind = "raise"} end
  elseif state.stage == "last" then
    list = {{kind = "accept"}, {kind = "run"}}
  end
  return list
end

-- Quem ganhou a mão, pelas vazas já fechadas (1 e 2 são as duplas, 0 é empate). nil: falta jogar. 0: ninguém.
function rules.hand_winner(winners, first_team, all_tied)
  local a, b, c = winners[1], winners[2], winners[3]
  if not b then return nil end
  if a == 0 then
    if b ~= 0 then return b end
    if not c then return nil end
    if c ~= 0 then return c end
    return all_tied == "first" and first_team or 0
  end
  if b == 0 or b == a then return a end
  if not c then return nil end
  return c == 0 and a or c
end

-- Quem ganhou a vaza e quem abre a próxima. Cartas iguais da mesma dupla não empatam: a vaza é dela. trick.best é quem jogou a maior carta, o
-- primeiro se há iguais: é para a tela, e nenhuma regra o lê.
local function close_trick(variant, trick, strength)
  local best, first, teams = 0, nil, {}
  for _, play in ipairs(trick.plays) do
    local value = strength[play.card]
    if value > best then best, first, teams = value, play.player, {} end
    if value == best then teams[rules.team(play.player)] = true end
  end
  trick.best = first
  if teams[1] and teams[2] then
    trick.winner = 0
    return variant.tie_leads == "first_tied" and first or trick.leader
  end
  trick.winner = rules.team(first)
  return first
end

local function score(variant, state, team, points, why)
  state.result = {team = team, points = points, why = why}
  if team > 0 then state.score[team] = math.min(state.score[team] + points, variant.goal) end
  state.stage = team > 0 and state.score[team] >= variant.goal and "over" or "scored"
  state.turn, state.asked, state.caller, state.resume = nil, nil, nil, nil
end

local function play(variant, state, place)
  local player, trick = state.turn, state.tricks[#state.tricks]
  trick.plays[#trick.plays + 1] = {player = player, card = table.remove(state.hands[player], place)}
  if #trick.plays < 4 then
    state.turn = rules.next_player(player)
    return
  end
  local leader, winners = close_trick(variant, trick, rules.strengths(variant, state.vira)), {}
  for i, closed in ipairs(state.tricks) do winners[i] = closed.winner end
  local team = rules.hand_winner(winners, rules.team(state.first), variant.all_tied)
  if team then return score(variant, state, team, team > 0 and state.worth or 0, "tricks") end
  state.tricks[#state.tricks + 1] = {leader = leader, plays = {}}
  state.turn = leader
end

-- Por que o pedido não vale agora, ou nada se ele vale.
local function why_no_raise(variant, state)
  if state.stage == "scored" or state.stage == "over" then return "a mão já acabou" end
  if state.closed then return "nesta mão ninguém pede" end
  if (state.stage == "reply" and state.asked or state.level) >= #variant.stakes then return "já se pediu o máximo" end
  if state.stage == "play" and state.raiser == rules.team(state.turn) then return "quem pediu por último não pede de novo" end
end

-- Faz a jogada de quem está na vez. Jogada que não está em `actions` é recusada com o motivo, e a partida não muda.
function rules.apply(variant, state, action)
  if type(action) ~= "table" then return nil, "a jogada é uma tabela, com o tipo em kind" end
  local place
  for _, legal in ipairs(rules.actions(variant, state)) do
    if legal.kind == action.kind and legal.card == action.card and legal.place == action.place then
      place = legal.place or legal.card and index(state.hands[state.turn], legal.card) or 0
    end
  end
  if not place then return nil, action.kind == "raise" and why_no_raise(variant, state) or "não pode: " .. tostring(action.kind) end
  local team = rules.team(state.turn)
  if action.kind == "play" then
    play(variant, state, place)
  elseif action.kind == "raise" then                            -- em resposta, aceita o que foi pedido e pede o seguinte
    local caller, answers = state.turn, rules.next_player(state.turn)          -- responde o adversário seguinte
    if state.stage == "play" then state.resume = caller else state.level, answers = state.asked, state.caller end  -- ou quem pediu antes
    state.worth = variant.stakes[state.level]
    state.asked, state.raiser, state.stage = state.level + 1, team, "reply"
    state.caller, state.turn = caller, answers
  elseif action.kind == "run" then
    score(variant, state, 3 - team, state.stage == "last" and variant.last.run or state.worth, "run")
  elseif state.stage == "last" then
    state.stage, state.turn, state.worth = "play", state.first, variant.last.worth
  else
    state.level, state.worth = state.asked, variant.stakes[state.asked]
    state.stage, state.turn = "play", state.resume
    state.asked, state.caller, state.resume = nil, nil, nil
  end
  return true
end

-- O que um jogador vê, e nada mais: a mão dele, a mesa e o placar. É só isto que a máquina recebe. Na mão de onze entra a carta do
-- parceiro, e na de ferro sai a dele mesmo. As sementes não vão. A cópia é campo a campo: campo novo na partida não aparece aqui sozinho.
function rules.view(variant, state, player)
  local counts = {}
  for i, hand in ipairs(state.hands) do counts[i] = #hand end
  return {
    me = player, score = copy(state.score), dealer = state.dealer, first = state.first, turn = state.turn, stage = state.stage,
    vira = state.vira, tricks = copy(state.tricks), counts = counts,
    level = state.level, worth = state.worth, asked = state.asked, raiser = state.raiser, caller = state.caller,
    resume = state.resume,
    closed = state.closed, blind = state.blind, result = copy(state.result),
    hand = not state.blind and copy(state.hands[player]) or nil,
    partner = state.shown == rules.team(player) and copy(state.hands[(player + 1) % 4 + 1]) or nil,
    actions = state.turn == player and rules.actions(variant, state) or {},
  }
end

return rules
