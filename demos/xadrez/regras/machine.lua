-- SPDX-License-Identifier: MIT
-- A máquina do xadrez: olha os lances para a frente, com corte alfa-beta, e pensa por número de contas, nunca por tempo.
--
-- Uma conta é uma posição olhada. Com as mesmas contas ela escolhe sempre o mesmo lance, num aparelho rápido ou lento.
-- Pensa numa cópia da partida e em fatias, para caber entre um quadro e outro:
--
--   local thinking = Machine.start(game, Machine.Levels[2])
--   local move = Machine.continue(thinking, 50)            -- a cada quadro, até vir o lance
local Chess = incluir("regras/board.lua")
local Machine = {Levels = {60, 600, 6000}}                        -- contas por lance: fácil, médio e difícil

local Mate, Deepest = 30000, 60
local Worth = {[0] = 0, 100, 320, 330, 500, 900, 0}
local Weight = {[0] = 0, 0, 1, 1, 2, 4, 0}                  -- quanto cada peça diz que ainda não é final; no começo somam 24

-- Quanto vale cada peça em cada casa, para as brancas: peão que avança, peça no centro, rei no canto. As pretas têm o mesmo, espelhado e negativo.
local Place, KingEnd = {}, {}
for piece = -6, 6 do Place[piece] = {} end
for _, square in ipairs(Chess.squares) do
  local rank, file = square // 10 - 2, square % 10 - 2
  local edge = (math.abs(2 * rank - 7) + math.abs(2 * file - 7)) // 2  -- 1 no centro, 7 no canto
  local middle = file == 3 or file == 4
  local worth = {
    100 + ({0, 0, 3, 8, 18, 40, 80, 0})[rank + 1] + (middle and rank >= 2 and rank <= 4 and 14 or 0),
    320 + 24 - 8 * edge,
    330 + 14 - 4 * edge - (rank == 0 and 8 or 0),
    500 + (rank == 6 and 18 or 0) + (middle and 6 or 0),
    900 + 6 - 2 * edge,
    rank > 0 and -20 * rank or (file == 1 or file == 2 or file == 6) and 32 or (file == 0 or file == 7) and 20 or 0,
  }
  for piece = 1, 6 do Place[piece][square], Place[-piece][(9 - rank) * 10 + file + 2] = worth[piece], -worth[piece] end
  KingEnd[square] = 28 - 9 * edge                           -- no final, o rei vai para o centro, e quem perde é levado para o canto
end

-- Quanto a posição vale para quem tem a vez, em centésimos de peão.
function Machine.value(s)
  local board, squares, score, weight, pawns = s.board, Chess.squares, 0, 0, 0
  for i = 1, 64 do
    local square = squares[i]
    local piece = board[square]
    if piece ~= 0 then
      score = score + Place[piece][square]
      if piece == 1 or piece == -1 then pawns = pawns + 1 else weight = weight + Weight[piece < 0 and -piece or piece] end
    end
  end
  if weight < 24 then                                       -- do começo para o final, o lugar do rei muda aos poucos
    local white, black = s.kings[1], s.kings[2]
    local opening = Place[6][white] + Place[-6][black]
    local lead = score - opening
    local ending = KingEnd[white] - KingEnd[black]
    if weight <= 8 and (lead > 300 or lead < -300) then     -- com vantagem, o rei de quem ganha chega perto para dar o mate
      local far = math.max(math.abs(white // 10 - black // 10), math.abs(white % 10 - black % 10))
      ending = ending + (lead > 0 and 7 - far or far - 7) * 8
    end
    if pawns == 0 and weight <= 1 then return 0 end         -- um cavalo ou um bispo só não dá mate
    local king = opening * weight + ending * (24 - weight)
    score = lead + (king < 0 and -(-king // 24) or king // 24)  -- arredonda igual para os dois lados
  end
  return score * s.turn
end

-- Uma conta a mais. Devolve se acabaram; no fim da fatia, para aqui e continua no quadro seguinte.
local function spend(t)
  t.nodes = t.nodes + 1
  if t.nodes > t.budget then t.over = true; return true end
  if t.nodes >= t.pause then coroutine.yield() end
  return false
end

-- Dá nota aos lances, para o melhor vir primeiro: com ele na frente, o corte alfa-beta poupa quase todos os outros.
local function rank(t, ply, n, first)
  local board, list, marks, killer = t.game.board, t.lists[ply], t.marks[ply], t.killers[ply]
  for i = 1, n do
    local move = list[i]
    local taken = board[move >> 7 & 127]
    if move == first then
      marks[i] = 1 << 40
    elseif taken ~= 0 or move >> 14 ~= 0 then               -- a peça maior, tomada pela menor
      local piece = board[move & 127]
      marks[i] = (1 << 30) + (Worth[taken < 0 and -taken or taken] + Worth[move >> 14]) * 16 - Worth[piece < 0 and -piece or piece]
    elseif move == killer then
      marks[i] = 1 << 29
    else
      marks[i] = t.history[move] or 0
    end
  end
end

-- Traz para o lugar `i` o melhor dos que faltam.
local function pick(list, marks, i, n)
  local best = i
  for j = i + 1, n do if marks[j] > marks[best] then best = j end end
  list[i], list[best], marks[i], marks[best] = list[best], list[i], marks[best], marks[i]
  return list[i]
end

local function open(t, ply)
  if not t.lists[ply] then t.lists[ply], t.marks[ply] = {}, {} end
  return t.lists[ply], t.marks[ply]
end

-- No fundo da busca, segue só as tomadas até a poeira baixar: parar no meio de uma troca engana a conta.
local function quiet(t, ply, low, high)
  local s = t.game
  local value = Machine.value(s)
  if value >= high or ply >= Deepest then return value end
  if value > low then low = value end
  local list, marks = open(t, ply)
  local n = Chess.generate(s, list, true)
  rank(t, ply, n)
  for i = 1, n do
    Chess.make(s, pick(list, marks, i, n))
    local score = spend(t) and 0 or -quiet(t, ply + 1, -high, -low)
    Chess.unmake(s)
    if t.over then return 0 end
    if score > value then
      value = score
      if score > low then low = score end
      if low >= high then break end
    end
  end
  return value
end

-- O melhor que quem tem a vez consegue, olhando `depth` lances à frente. Só importa o que fica entre `low` e `high`.
local function search(t, depth, ply, low, high)
  local s = t.game
  if ply > 0 and Chess.times(s) > 1 then return 0 end       -- já esteve aqui: conta como empate, e a máquina não anda em círculo
  if ply >= Deepest then return Machine.value(s) end
  if depth <= 0 and not Chess.in_check(s) then return quiet(t, ply, low, high) end
  local list, marks = open(t, ply)
  local n, check = Chess.generate(s, list)
  if n == 0 then return check and ply - Mate or 0 end       -- o mate mais perto vale mais
  if ply > 0 and s.clock >= 100 then return 0 end
  if check then depth = depth + 1 end                       -- em xeque há poucas respostas: olha uma a mais
  local key, value, best = s.key, -Mate, nil
  rank(t, ply, n, t.best[key])
  for i = 1, n do
    local move = pick(list, marks, i, n)
    Chess.make(s, move)
    local score = spend(t) and 0 or -search(t, depth - 1, ply + 1, -high, -low)
    Chess.unmake(s)
    if t.over then break end
    if score > value then
      value, best = score, move
      if ply == 0 then t.move, t.score = move, score end
      if score > low then low = score end
      if low >= high then
        if s.board[move >> 7 & 127] == 0 then t.killers[ply], t.history[move] = move, (t.history[move] or 0) + depth * depth end
        break
      end
    end
  end
  if best then t.best[key] = best end
  return value
end

-- Começa a pensar, com esse número de contas. A partida pode ser desenhada, e até mudar, enquanto isso: a máquina usa uma cópia.
-- Os campos dizem o que houve: `nodes` é quantas contas gastou, `depth` até onde olhou inteiro e `score` quanto acha que a posição vale.
function Machine.start(game, budget)
  local t = {game = Chess.copy(game), budget = budget, nodes = 0, pause = math.huge, depth = 0, lists = {}, marks = {}, killers = {}, history = {}, best = {}}
  t.work = coroutine.create(function()
    t.done = Chess.status(t.game) ~= "playing"
    if t.done then return end                               -- acabou, em mate ou em qualquer empate: fica sem lance
    local moves = Chess.moves(t.game)
    t.move, t.done = moves[1], #moves < 2                   -- sem escolha, não há o que pensar
    for depth = 1, t.done and 0 or Deepest do
      local score = search(t, depth, 0, -Mate, Mate)
      if t.over then break end
      t.depth = depth
      if math.abs(score) > Mate - Deepest - 1 then break end -- achou mate
    end
    t.done = true
  end)
  return t
end

-- Pensa mais um pouco, até `slice` contas. Devolve o lance quando acabar, e nil enquanto pensa. Partida acabada, pelo mate ou por empate, não tem
-- lance: aí vem false.
function Machine.continue(t, slice)
  if coroutine.status(t.work) == "suspended" then
    t.pause = t.nodes + slice
    local good, wrong = coroutine.resume(t.work)
    if not good then error(wrong, 0) end
  end
  if coroutine.status(t.work) == "dead" then return t.move or false end
  return nil
end

-- Pensa de uma vez só. Serve para teste; num jogo, trava o quadro.
function Machine.think(game, budget) return Machine.continue(Machine.start(game, budget), math.huge) end

return Machine
