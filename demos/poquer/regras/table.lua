-- SPDX-License-Identifier: MIT
-- A mesa de Texas hold'em sem limite: cegas, as quatro rodadas de aposta, potes e quem leva. As fichas não valem nada.
--
-- A mesa é uma tabela só com números, textos, sim ou não e listas: grava-se e lê-se de volta sem perder nada. Quem a muda são só
-- `start` e `act`, menos `machine_seed`, que quem chama a máquina troca pela que ela devolve.
--
-- São dois sorteios, e o estado de cada um é um inteiro na mesa: `seed` embaralha as cartas, e `machine_seed` é o da máquina. Nenhum sai em
-- `view`, e as primeiras vêm de fora, uma sem sair da outra: quem soubesse a das cartas saberia a mão de todos.
local hands, draw = incluir("regras/hands.lua"), incluir("regras/draw.lua")
local game = {}

local cards_of = {flop = 3, turn = 1, river = 1}
local after = {preflop = "flop", flop = "turn", turn = "river"}

local function whole(n, least) return math.type(n) == "integer" and n >= least end

-- setup: players, de 2 a 10; chips, as fichas de cada um, ou uma lista; small e big, as cegas. seed e machine_seed, as
-- duas primeiras sementes: inteiros sorteados fora daqui, um de cada vez; só contam os 52 bits de baixo.
function game.new(setup)
  local players, small, big = setup.players, setup.small, setup.big
  assert(whole(players, 2) and players <= 10, "a mesa é de 2 a 10 jogadores")
  assert(whole(small, 1) and whole(big, small), "as cegas são inteiras, e a grande não é menor que a pequena")
  assert(math.type(setup.seed) == "integer" and math.type(setup.machine_seed) == "integer", "as sementes são dois inteiros")
  local seed, machine_seed = setup.seed & (1 << 52) - 1, setup.machine_seed & (1 << 52) - 1
  assert(seed ~= machine_seed, "a semente da máquina não pode ser a das cartas")
  local t = {small = small, big = big, button = players, big_seat = 0, hand = 0, street = "over", turn = 0, price = 0, step = big,
    board = {}, deck = {}, seats = {}, seed = seed, machine_seed = machine_seed}
  for i = 1, players do
    local chips = type(setup.chips) == "table" and setup.chips[i] or setup.chips
    assert(whole(chips, 1), "cada um começa com fichas inteiras, de uma para cima")
    -- bet: posto nesta rodada; total: posto nesta mão; acted: já falou depois do último aumento inteiro
    t.seats[i] = {chips = chips, bet = 0, total = 0, folded = true, acted = false, hole = {}}
  end
  return t
end

-- O próximo lugar, andando para a esquerda a partir de `from`, que passa em `test`. O próprio `from` é o último a ser olhado.
local function following(t, from, test)
  for i = 1, #t.seats do
    local at = (from + i - 1) % #t.seats + 1
    if test(t.seats[at]) then return at end
  end
  return 0
end

local function has_chips(seat) return seat.chips > 0 end
local function playing(seat) return not seat.folded end

local function amount_of(seats, test)
  local n = 0
  for _, seat in ipairs(seats) do if test(seat) then n = n + 1 end end
  return n
end

-- A soma de todas as fichas: nas mãos e no pote. Nunca muda.
function game.sum(t)
  local sum = 0
  for _, seat in ipairs(t.seats) do sum = sum + seat.chips + seat.total end
  return sum
end

-- Quem ficou com tudo, ou nil enquanto há jogo.
function game.winner(t)
  if t.street == "over" and amount_of(t.seats, has_chips) == 1 then return following(t, 1, has_chips) end
end

local function put(seat, chips)
  chips = math.min(chips, seat.chips)
  seat.chips, seat.bet, seat.total = seat.chips - chips, seat.bet + chips, seat.total + chips
end

-- Há outro, ainda na mão, que tem fichas para responder?
local function rival_can_answer(t, me)
  for _, seat in ipairs(t.seats) do
    if seat ~= me and playing(seat) and has_chips(seat) then return true end
  end
  return false
end

-- Até onde a aposta deste lugar tem de chegar para ele seguir. Se todos os outros já puseram tudo, basta cobrir o maior deles.
local function price_for(t, me)
  if rival_can_answer(t, me) then return t.price end
  local most = 0
  for _, seat in ipairs(t.seats) do
    if seat ~= me and playing(seat) then most = math.max(most, seat.bet) end
  end
  return math.min(most, t.price)
end

-- Os potes, do principal aos laterais: {chips, seats}, com quem disputa cada um. Quem desistiu deixa as fichas e não disputa.
-- Um pote se fecha onde alguém pôs tudo o que tinha; o último vai até a maior soma.
function game.pots(t)
  local levels, pots, top = {}, {}, 0
  for _, seat in ipairs(t.seats) do
    if playing(seat) then
      if seat.chips == 0 then levels[#levels + 1] = seat.total end
      top = math.max(top, seat.total)
    end
  end
  levels[#levels + 1] = top
  table.sort(levels)
  local from = 0
  for _, level in ipairs(levels) do
    if level > from then
      local upto = level == top and math.huge or level      -- o que um desistente pôs acima de todos cai no último
      local pot = {chips = 0, seats = {}}
      for at, seat in ipairs(t.seats) do
        pot.chips = pot.chips + math.max(0, math.min(seat.total, upto) - from)
        if playing(seat) and (seat.total >= level or seat.chips > 0) then pot.seats[#pot.seats + 1] = at end
      end
      pots[#pots + 1], from = pot, level
    end
  end
  return pots
end

-- Devolve a aposta que ninguém cobriu, reparte os potes e fecha a mão.
local function settle(t, show)
  local first, second = 0, 0                                -- as duas maiores somas postas nesta mão
  for _, seat in ipairs(t.seats) do
    if seat.total > first then first, second = seat.total, first elseif seat.total > second then second = seat.total end
  end
  local result = {shown = show, pots = {}, back = {seat = 0, chips = 0}}
  for at, seat in ipairs(t.seats) do
    if seat.total == first and first > second and playing(seat) then
      result.back = {seat = at, chips = first - second}
      seat.total, seat.chips = second, seat.chips + first - second
    end
  end

  local score = {}
  if show then
    for at, seat in ipairs(t.seats) do
      if playing(seat) then
        score[at] = hands.score(table.move(t.board, 1, 5, 3, {seat.hole[1], seat.hole[2]}))
      end
    end
  end
  for _, pot in ipairs(game.pots(t)) do
    local best, winners = -1, {}
    local at = t.button
    for _ = 1, #t.seats do                                  -- a partir da esquerda do botão: é a ordem de quem leva a ficha que sobra
      at = at % #t.seats + 1
      for _, one in ipairs(pot.seats) do
        if one == at then
          local value = score[at] or 0
          if value > best then best, winners = value, {at} elseif value == best then winners[#winners + 1] = at end
        end
      end
    end
    local share, left = pot.chips // #winners, pot.chips % #winners
    for i, winner in ipairs(winners) do
      t.seats[winner].chips = t.seats[winner].chips + share + (i <= left and 1 or 0)
    end
    result.pots[#result.pots + 1] = {chips = pot.chips, seats = pot.seats, winners = winners, category = show and hands.category(best) or 0}
  end
  for _, seat in ipairs(t.seats) do seat.total, seat.bet = 0, 0 end
  t.result, t.street, t.turn = result, "over", 0
end

-- Falta este lugar falar? Sim, se não cobriu a aposta, ou se ainda não falou e há quem responda.
local function must_speak(t, seat)
  if seat.folded or seat.chips == 0 then return false end
  return seat.bet < price_for(t, seat) or not seat.acted and rival_can_answer(t, seat)
end

-- Passa a vez a partir de `from`. Se ninguém mais fala, abre as cartas seguintes, até alguém falar ou a mão acabar.
local function advance(t, from)
  if amount_of(t.seats, playing) == 1 then return settle(t, false) end
  while true do
    t.turn = following(t, from, function(seat) return must_speak(t, seat) end)
    if t.turn > 0 then return end
    local street = after[t.street]
    if not street then return settle(t, true) end
    t.street, t.price, t.step, from = street, 0, t.big, t.button
    for _, seat in ipairs(t.seats) do seat.bet, seat.acted = 0, false end
    for _ = 1, cards_of[street] do t.board[#t.board + 1] = table.remove(t.deck) end
  end
end

-- Começa uma mão: anda o botão, embaralha, põe as cegas e dá duas cartas a cada um que tem fichas.
function game.start(t)
  assert(t.street == "over", "a mão de antes ainda não acabou")
  local players = amount_of(t.seats, has_chips)
  assert(players > 1, "a partida acabou")
  t.hand, t.street, t.result, t.board = t.hand + 1, "preflop", nil, {}
  t.button = following(t, t.button, has_chips)
  local small = players == 2 and t.button or following(t, t.button, has_chips)  -- de dois, o botão é a cega pequena
  local big = following(t, small, has_chips)
  if players == 2 and big == t.big_seat then                -- sobraram dois: ninguém paga a cega grande duas vezes seguidas
    t.button, small, big = big, big, small
  end
  t.big_seat, t.price, t.step = big, t.big, t.big

  t.deck = {}
  for card = 0, 51 do t.deck[card + 1] = card end
  for i = 52, 2, -1 do
    local j
    j, t.seed = draw(t.seed, i)
    t.deck[i], t.deck[j] = t.deck[j], t.deck[i]
  end
  for _, seat in ipairs(t.seats) do
    seat.folded, seat.acted, seat.hole, seat.bet, seat.total = not has_chips(seat), false, {}, 0, 0
  end
  local at = t.button
  for _ = 1, 2 * players do
    at = following(t, at, playing)
    table.insert(t.seats[at].hole, table.remove(t.deck))
  end
  put(t.seats[small], t.small)
  put(t.seats[big], t.big)
  advance(t, big)
end

-- O que pode fazer quem está na vez, ou nil quando a mão acabou.
--   check     passar, sem pôr nada          call       quantas fichas pagar custa; falta quando não há o que pagar
--   raise     {from, to}: até quanto a aposta dele nesta rodada pode ir; falta quando não pode aumentar
function game.moves(t)
  local seat = t.seats[t.turn]
  if not seat then return nil end
  local price, most = price_for(t, seat), seat.bet + seat.chips
  local moves = {fold = true, check = seat.bet >= price}
  if not moves.check then moves.call = math.min(price - seat.bet, seat.chips) end
  -- Apostar tudo por menos que um aumento inteiro não deixa quem já falou aumentar de novo; vários que somam um inteiro deixam.
  local open = not seat.acted or t.price - seat.bet >= t.step
  if open and most > t.price and rival_can_answer(t, seat) then
    moves.raise = {from = math.min(t.price + t.step, most), to = most}
  end
  return moves
end

-- Faz a jogada de quem está na vez: "fold", "check", "call", "raise" (com a aposta total dele na rodada) ou "all_in".
-- Devolve true, ou nil e o motivo; recusada, a mesa fica como estava.
function game.act(t, move, amount)
  local moves, seat = game.moves(t), t.seats[t.turn]
  if not moves then return nil, "não há jogada a fazer: a mão acabou" end
  if move == "all_in" then
    if moves.raise then move, amount = "raise", moves.raise.to
    elseif moves.call == seat.chips then move = "call"
    else return nil, "não pode aumentar agora" end
  end
  if move == "fold" then
    seat.folded = true
  elseif move == "check" then
    if not moves.check then return nil, "há aposta a pagar" end
  elseif move == "call" then
    if not moves.call then return nil, "não há aposta a pagar" end
    put(seat, moves.call)
  elseif move == "raise" then
    local range = moves.raise
    if not range then return nil, "não pode aumentar agora" end
    if math.type(amount) ~= "integer" or amount < range.from or amount > range.to then
      return nil, ("a aposta vai de %d a %d"):format(range.from, range.to)
    end
    put(seat, amount - seat.bet)
    if amount - t.price >= t.step then                      -- aumento inteiro: todos falam de novo
      t.step = amount - t.price
      for _, other in ipairs(t.seats) do other.acted = false end
    end
    t.price = amount
  else
    return nil, "não conheço a jogada " .. tostring(move)
  end
  seat.acted = true
  advance(t, t.turn)
  return true
end

local function copy(value)
  if type(value) ~= "table" then return value end
  local new = {}
  for key, inside in pairs(value) do new[key] = copy(inside) end
  return new
end

-- O que um jogador vê: uma cópia, sem o baralho e sem as cartas dos outros, a não ser as que foram abertas no fim.
-- É só isto que a máquina e a tela recebem.
function game.view(t, me)
  local view = {me = me, small = t.small, big = t.big, button = t.button, hand = t.hand, street = t.street, turn = t.turn,
    price = t.price, board = copy(t.board), pots = copy(game.pots(t)), result = copy(t.result), seats = {}}
  for at, seat in ipairs(t.seats) do
    local open = at == me or t.result and t.result.shown and playing(seat)
    view.seats[at] = {chips = seat.chips, bet = seat.bet, total = seat.total, folded = seat.folded, hole = open and copy(seat.hole) or {}}
  end
  if t.turn == me then view.moves = game.moves(t) end
  return view
end

return game
