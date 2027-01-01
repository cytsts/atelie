-- SPDX-License-Identifier: MIT
-- O adversário. Recebe só a visão de um jogador, sorteia as cartas que ele não vê e decide pela parte do pote que espera ganhar.
--
-- Pensa por número de contas, não por tempo: a mesma visão, com a mesma semente, dá a mesma jogada em qualquer aparelho. A semente é a da
-- máquina, `machine_seed` da mesa, e volta no fim da resposta, já andada: quem chama a guarda.
local hands, draw = incluir("regras/hands.lua"), incluir("regras/draw.lua")
local bot = {}

-- work: quantas contas por decisão, quando quem chama não diz. Uma conta é a mão de um rival num sorteio: contra nove, são nove
-- por sorteio, e a decisão custa quase o mesmo que contra um.
--   1  paga quase sempre, sem olhar o preço, e quase nunca aumenta
--   2  compara a chance com o preço, e aumenta com mão boa
--   3  além disso, desconfia de quem apostou alto, regula o tamanho da aposta e às vezes blefa
bot.levels = {{work = 30}, {work = 120}, {work = 300}}

-- Uma nota para as duas cartas antes da mesa: valor alto, par, mesmo naipe e vizinhas.
local function promise(a, b)
  local high, low = math.max(a // 4, b // 4), math.min(a // 4, b // 4)
  if high == low then return 30 + 3 * high end
  return 2 * high + low + (a % 4 == b % 4 and 4 or 0) + (high - low < 3 and 2 or 0)
end

-- Com quantos pares de cartas, dos que um rival pode ter, ele fica com o melhor: quem pôs mais fichas tende a ter mão melhor.
local function suspicion(view, seat)
  local pot = 0
  for _, one in ipairs(view.seats) do pot = pot + one.total end
  if view.street == "preflop" then return seat.bet > 4 * view.big and 4 or seat.bet > view.big and 2 or 1 end
  if seat.bet == 0 then return 1 end
  return seat.bet * 3 > pot - seat.bet and 3 or 2
end

-- A parte do pote que este jogador espera ganhar, de 0 a 1, sorteando `work` mãos de rivais e a mesa que falta.
-- Devolve também quantos são os rivais e a semente seguinte.
function bot.chance(view, work, seed, wary)
  local mine, board, seen = view.seats[view.me].hole, view.board, {}
  for _, card in ipairs(mine) do seen[card] = true end
  for _, card in ipairs(board) do seen[card] = true end
  local rest, rivals = {}, {}
  for card = 0, 51 do if not seen[card] then rest[#rest + 1] = card end end
  for at, seat in ipairs(view.seats) do
    if at ~= view.me and not seat.folded then rivals[#rivals + 1] = wary and suspicion(view, seat) or 1 end
  end
  if #rivals == 0 then return 1, 0, seed end                -- sobrou só ele: o pote já é dele

  local samples = math.max(1, work // #rivals)
  local seven, other, known, won = {mine[1], mine[2]}, {}, #board, 0
  for i, card in ipairs(board) do seven[i + 2], other[i + 2] = card, card end
  for _ = 1, samples do
    local left = #rest                                      -- rest[left + 1 ..] já saiu neste sorteio
    local function take()
      local at
      at, seed = draw(seed, left)
      rest[at], rest[left] = rest[left], rest[at]
      left = left - 1
      return rest[left + 1]
    end
    local pairs_of = {}
    for i, tries in ipairs(rivals) do
      local a, b = take(), take()
      if tries > 1 then
        local function worth(x, y)
          if known == 0 then return promise(x, y) end
          other[1], other[2] = x, y
          for k = known + 3, 7 do other[k] = nil end
          return hands.score(other)
        end
        local best = worth(a, b)
        for _ = 2, tries do
          local c, d = take(), take()
          local value = worth(c, d)
          if value > best then
            a, b, best = c, d, value
            rest[left + 1], rest[left + 3] = rest[left + 3], rest[left + 1]
            rest[left + 2], rest[left + 4] = rest[left + 4], rest[left + 2]
          end
          left = left + 2                                   -- o par deixado de lado volta para o monte
        end
      end
      pairs_of[i] = {a, b}
    end
    for k = known + 3, 7 do
      local card = take()
      seven[k], other[k] = card, card
    end
    local me, share = hands.score(seven), 1
    for _, pair in ipairs(pairs_of) do
      other[1], other[2] = pair[1], pair[2]
      local value = hands.score(other)
      if value > me then share = 0 break elseif value == me then share = share + 1 end
    end
    if share > 0 then won = won + 1 / share end
  end
  return won / samples, #rivals, seed
end

-- A jogada e, no aumento, a aposta total na rodada. `dice` é um número de 1 a 100.
local function choose(view, level, chance, rivals, dice)
  local moves, seat, pot = view.moves, view.seats[view.me], 0
  for _, one in ipairs(view.seats) do pot = pot + one.total end
  local cost, fair = moves.call or 0, 1 / (rivals + 1)

  local function raise(part)                                -- aumenta uma parte do pote; se já ia quase tudo, vai tudo
    local range = moves.raise
    local to = view.price + math.floor((pot + cost) * part)
    if to * 3 > range.to * 2 then to = range.to end
    return "raise", math.max(range.from, math.min(range.to, to))
  end
  local function stay() return moves.check and "check" or "call" end

  if level == 1 then
    if moves.raise and dice <= 5 then return "raise", moves.raise.from end
    return (moves.check or chance > fair * 0.5) and stay() or "fold"
  end

  local price = cost / (pot + cost)                         -- a parte do pote que é preciso ganhar para pagar sem perder
  if level == 2 then
    if moves.raise and chance > fair + (1 - fair) * 0.4 then return raise(0.5) end
    return (moves.check or chance > price) and stay() or "fold"
  end

  if moves.raise then
    if chance > fair + (1 - fair) * 0.5 then return raise(1) end
    if chance > fair + (1 - fair) * 0.2 and seat.bet <= view.big then return raise(0.6) end
    if moves.check and view.street ~= "preflop" and dice <= 12 then return raise(0.6) end    -- blefe
  end
  return (moves.check or chance > price) and stay() or "fold"
end

-- O que `act` da mesa recebe, a jogada e a aposta (nil, se não é aumento), e a semente seguinte da máquina.
function bot.decide(view, level, seed, work)
  assert(view.moves, "não é a vez deste jogador")
  local chance, rivals, dice
  chance, rivals, seed = bot.chance(view, work or bot.levels[level].work, seed, level == 3)
  dice, seed = draw(seed, 100)
  local move, amount = choose(view, level, chance, rivals, dice)
  return move, amount, seed
end

return bot
