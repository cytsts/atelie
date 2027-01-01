-- SPDX-License-Identifier: MIT
-- As regras do xadrez: o tabuleiro, os lances possíveis, fazer, desfazer e o fim da partida. Não conhece tela, som, toque, arquivo nem hora.
--
-- O tabuleiro é uma lista de 120 números: as 64 casas com uma beirada em volta, para a peça que sai dele bater em Off sem conta a mais.
-- a1 é 22, h1 é 29 e a8 é 92: uma casa para a frente das brancas soma 10. Peça branca é positiva; preta, negativa; casa vazia, 0.
-- Um lance é um número só: de onde sai, para onde vai e a peça em que o peão vira. Roque é o rei andando duas casas.
local Chess = {Pawn = 1, Knight = 2, Bishop = 3, Rook = 4, Queen = 5, King = 6}

local Off = 7                                               -- a beirada
local Straight, Diagonal = {1, -1, 10, -10}, {9, -9, 11, -11}
local Around = {1, -1, 10, -10, 9, -9, 11, -11}             -- as quatro primeiras são retas; as outras, diagonais
local Jumps = {21, 19, 12, 8, -21, -19, -12, -8}
local Slides = {[3] = Diagonal, [4] = Straight, [5] = Around}

local Squares = {}
for rank = 2, 9 do for file = 2, 9 do Squares[#Squares + 1] = rank * 10 + file end end
Chess.squares = Squares                                     -- as 64 casas, de a1 a h8

-- Direitos de roque: 1 e 2 das brancas, lado do rei e da dama; 4 e 8 das pretas. Mexer numa destas casas apaga o direito.
local Keep = {}
for square = 1, 120 do Keep[square] = 15 end
Keep[26], Keep[29], Keep[22], Keep[96], Keep[99], Keep[92] = 12, 14, 13, 3, 11, 7

-- A marca da posição é um número de 64 bits, feito de outros sorteados aqui, sempre iguais. Serve para achar a repetição.
local seed = 20261231
local function random()                                     -- xorshift de 64 bits
  seed = seed ~ seed << 13
  seed = seed ~ seed >> 7
  seed = seed ~ seed << 17
  return seed
end
local PieceKey, RightsKey, PassingKey, TurnKey = {}, {}, {}, random()
for i = 1, 13 * 128 do PieceKey[i] = random() end           -- (peça + 6) * 128 + casa
for i = 0, 15 do RightsKey[i] = random() end
for file = 2, 9 do PassingKey[file] = random() end

-- A casa é atacada por esse lado? `by` é 1 para as brancas e -1 para as pretas.
local function attacked(board, square, by)
  if board[square - 9 * by] == by or board[square - 11 * by] == by then return true end
  local knight = 2 * by
  for i = 1, 8 do if board[square + Jumps[i]] == knight then return true end end
  local queen, king = 5 * by, 6 * by
  for i = 1, 8 do
    local step = Around[i]
    local at = square + step
    local piece = board[at]
    if piece == king then return true end
    while piece == 0 do at = at + step; piece = board[at] end
    if piece == queen or piece == (i <= 4 and 4 or 3) * by then return true end
  end
  return false
end

-- O rei fica a salvo depois deste passo? Faz e desfaz no próprio tabuleiro. `king` é onde o rei estará.
local function safe(board, king, us, from, to)
  local piece, taken, passed = board[from], board[to], nil
  board[to], board[from] = piece, 0
  if piece == us and taken == 0 and (to - from) % 10 ~= 0 then passed = to - 10 * us; board[passed] = 0 end
  local good = not attacked(board, king, -us)
  board[from], board[to] = piece, taken
  if passed then board[passed] = -us end
  return good
end

-- O rei pode fazer o roque para esse lado, 1 o do rei e -1 o da dama? Não passa por casa atacada nem chega em xeque. Quem chama já viu que ele
-- não está em xeque.
local function can_castle(s, king, side)
  local board, us = s.board, s.turn
  local right = (side == 1 and 1 or 2) << (us == 1 and 0 or 2)
  return s.rights & right ~= 0 and board[king + side] == 0 and board[king + 2 * side] == 0 and (side == 1 or board[king - 3] == 0)
    and not attacked(board, king + side, -us) and not attacked(board, king + 2 * side, -us)
end

-- A tomada de passagem é mesmo possível? Só então ela muda a posição para a conta da repetição.
local function can_pass(s)
  local board, us, to = s.board, s.turn, s.passing
  if to == 0 then return 0 end
  local king = s.kings[us == 1 and 1 or 2]
  for side = -1, 1, 2 do
    local from = to - 10 * us + side
    if board[from] == us and safe(board, king, us, from, to) then return to % 10 end
  end
  return 0
end

-- Refaz as contas guardadas ao lado do tabuleiro: onde estão os reis e a marca. Para quem acabou de montar uma posição.
function Chess.settle(s)
  local key = RightsKey[s.rights]
  for _, square in ipairs(Squares) do
    local piece = s.board[square]
    if piece ~= 0 then key = key ~ PieceKey[(piece + 6) * 128 + square] end
    if piece == 6 then s.kings[1] = square elseif piece == -6 then s.kings[2] = square end
  end
  if s.turn == -1 then key = key ~ TurnKey end
  s.counted = can_pass(s)
  if s.counted > 0 then key = key ~ PassingKey[s.counted] end
  s.key = key
end

-- Um tabuleiro vazio. Quem monta posição é Chess.read_position, em notation.lua.
function Chess.empty()
  local s = {board = {}, kings = {0, 0}, turn = 1, rights = 0, passing = 0, counted = 0, clock = 0, number = 1, key = 0, count = 0, moves = {}, undo = {}, keys = {}}
  for square = 1, 120 do s.board[square] = Off end
  for _, square in ipairs(Squares) do s.board[square] = 0 end
  return s
end

-- Outra partida igual, para a máquina pensar sem mexer na que está na tela.
function Chess.copy(s)
  local other = {}
  for name, value in pairs(s) do other[name] = type(value) == "table" and table.move(value, 1, #value, 1, {}) or value end
  return other
end

function Chess.parts(move) return move & 127, move >> 7 & 127, move >> 14 end

-- Faz um lance que saiu de Chess.generate, sem conferir. Quem joga usa Chess.play.
function Chess.make(s, move)
  local board, us, key = s.board, s.turn, s.key
  local from, to, promotion = move & 127, move >> 7 & 127, move >> 14
  local piece, taken, rights = board[from], board[to], s.rights
  local n = s.count + 1
  s.count, s.moves[n], s.keys[n] = n, move, key
  s.undo[n] = taken + 6 | rights << 4 | s.counted << 8 | s.passing << 12 | s.clock << 19
  if s.counted > 0 then key = key ~ PassingKey[s.counted] end
  key = key ~ TurnKey ~ PieceKey[(piece + 6) * 128 + from]
  if taken ~= 0 then key = key ~ PieceKey[(taken + 6) * 128 + to] end
  local becomes = promotion == 0 and piece or promotion * us
  board[from], board[to] = 0, becomes
  key = key ~ PieceKey[(becomes + 6) * 128 + to]
  local passing, clock = 0, taken == 0 and s.clock + 1 or 0
  if piece == us then
    clock = 0
    local walked = to - from
    if walked == 20 or walked == -20 then
      passing = from + 10 * us
    elseif taken == 0 and walked % 10 ~= 0 then             -- tomada de passagem: o peão tomado está ao lado, e não na casa de chegada
      local passed = to - 10 * us
      board[passed] = 0
      key = key ~ PieceKey[(6 - us) * 128 + passed]
    end
  elseif piece == 6 * us then
    s.kings[us == 1 and 1 or 2] = to
    if to - from == 2 or from - to == 2 then                -- roque: a torre pula o rei
      local corner, beside = to > from and from + 3 or from - 4, (from + to) // 2
      board[corner], board[beside] = 0, 4 * us
      key = key ~ PieceKey[(4 * us + 6) * 128 + corner] ~ PieceKey[(4 * us + 6) * 128 + beside]
    end
  end
  local left = rights & Keep[from] & Keep[to]
  if left ~= rights then key = key ~ RightsKey[rights] ~ RightsKey[left]; s.rights = left end
  s.turn, s.clock, s.passing, s.counted = -us, clock, passing, 0
  if us == -1 then s.number = s.number + 1 end
  if passing ~= 0 and (board[to - 1] == -us or board[to + 1] == -us) then
    s.counted = can_pass(s)
    if s.counted > 0 then key = key ~ PassingKey[s.counted] end
  end
  s.key = key
end

-- Desfaz o último lance e o devolve, ou nil se não há nenhum.
function Chess.unmake(s)
  local n = s.count
  if n == 0 then return nil end
  local board, us, move, was = s.board, -s.turn, s.moves[n], s.undo[n]
  local from, to, promotion = move & 127, move >> 7 & 127, move >> 14
  local piece, taken = promotion == 0 and board[to] or us, (was & 15) - 6
  board[from], board[to] = piece, taken
  if piece == us then
    if taken == 0 and (to - from) % 10 ~= 0 then board[to - 10 * us] = -us end
  elseif piece == 6 * us then
    s.kings[us == 1 and 1 or 2] = from
    if to - from == 2 or from - to == 2 then
      board[(from + to) // 2], board[to > from and from + 3 or from - 4] = 0, 4 * us
    end
  end
  s.turn, s.rights, s.counted, s.passing, s.clock, s.key = us, was >> 4 & 15, was >> 8 & 15, was >> 12 & 127, was >> 19, s.keys[n]
  if us == -1 then s.number = s.number - 1 end
  s.count, s.moves[n], s.undo[n], s.keys[n] = n - 1, nil, nil, nil
  return move
end

local pins, stamp = {}, 0                                   -- rascunho de generate: peça presa tem o carimbo da vez
for square = 1, 120 do pins[square] = 0 end

-- Põe em `list` os lances possíveis e devolve quantos são e se o rei está em xeque. A lista se reaproveita: o que passar do total é sobra de antes.
-- Com `noisy`, só tomadas e peão que vira dama.
--
-- Só faz e desfaz o lance que pode deixar o rei em xeque: o do rei, o de peça presa, a tomada de passagem e todos, quando já há xeque.
function Chess.generate(s, list, noisy)
  local board, us, n = s.board, s.turn, 0
  local king = s.kings[us == 1 and 1 or 2]
  local check = attacked(board, king, -us)
  stamp = stamp + 1
  for i = 1, 8 do
    local step = Around[i]
    local at = king + step
    while board[at] == 0 do at = at + step end
    if board[at] * us > 0 and board[at] ~= Off then
      local own = at
      at = at + step
      while board[at] == 0 do at = at + step end
      local far = board[at] * -us
      if board[at] ~= Off and (far == 5 or far == (i <= 4 and 4 or 3)) then pins[own] = stamp end
    end
  end
  for i = 1, 64 do
    local from = Squares[i]
    local piece = board[from] * us
    if piece > 0 then
      local free = not check and pins[from] ~= stamp
      if piece == 1 then
        local up, rank = 10 * us, from // 10
        local last = rank == (us == 1 and 8 or 3)
        local to = from + up
        if board[to] == 0 then
          if last then
            if free or safe(board, king, us, from, to) then
              for becomes = 5, noisy and 5 or 2, -1 do n = n + 1; list[n] = from | to << 7 | becomes << 14 end
            end
          elseif not noisy then
            if free or safe(board, king, us, from, to) then n = n + 1; list[n] = from | to << 7 end
            if rank == (us == 1 and 3 or 8) and board[to + up] == 0 and (free or safe(board, king, us, from, to + up)) then
              n = n + 1; list[n] = from | to + up << 7
            end
          end
        end
        for side = -1, 1, 2 do
          to = from + up + side
          local taken = board[to]
          if taken * us < 0 and taken ~= Off then
            if free or safe(board, king, us, from, to) then
              if last then
                for becomes = 5, noisy and 5 or 2, -1 do n = n + 1; list[n] = from | to << 7 | becomes << 14 end
              else
                n = n + 1; list[n] = from | to << 7
              end
            end
          elseif to == s.passing and safe(board, king, us, from, to) then
            n = n + 1; list[n] = from | to << 7
          end
        end
      elseif piece == 2 then
        for j = 1, 8 do
          local to = from + Jumps[j]
          local taken = board[to]
          if (taken == 0 and not noisy or taken * us < 0 and taken ~= Off) and (free or safe(board, king, us, from, to)) then
            n = n + 1; list[n] = from | to << 7
          end
        end
      elseif piece == 6 then
        for j = 1, 8 do
          local to = from + Around[j]
          local taken = board[to]
          if (taken == 0 and not noisy or taken * us < 0 and taken ~= Off) and safe(board, to, us, from, to) then
            n = n + 1; list[n] = from | to << 7
          end
        end
        if not check and not noisy then
          for side = 1, -1, -2 do
            if can_castle(s, from, side) then n = n + 1; list[n] = from | from + 2 * side << 7 end
          end
        end
      else
        local steps = Slides[piece]
        for j = 1, #steps do
          local step = steps[j]
          local to = from + step
          local taken = board[to]
          while taken == 0 do
            if not noisy and (free or safe(board, king, us, from, to)) then n = n + 1; list[n] = from | to << 7 end
            to = to + step
            taken = board[to]
          end
          if taken * us < 0 and taken ~= Off and (free or safe(board, king, us, from, to)) then n = n + 1; list[n] = from | to << 7 end
        end
      end
    end
  end
  return n, check
end

-- Os lances possíveis, numa lista nova. Com `from`, só os da peça que está nessa casa.
function Chess.moves(s, from)
  local all, list = {}, {}
  for i = 1, (Chess.generate(s, all)) do
    if not from or all[i] & 127 == from then list[#list + 1] = all[i] end
  end
  return list
end

-- Este número é um lance possível? Diz o mesmo que procurá-lo na lista de Chess.generate, com uma fração das contas: olha só a peça que anda.
local function possible(s, move)
  if not move then return false end
  local from, to, promotion = move & 127, move >> 7 & 127, move >> 14
  local board, us = s.board, s.turn
  local piece, taken = (board[from] or Off) * us, board[to] or Off
  if piece < 1 or piece > 6 or taken == Off or taken * us > 0 then return false end
  local walked, king, good = to - from, s.kings[us == 1 and 1 or 2], false
  if piece == 1 then
    local up = 10 * us
    if walked == up then
      good = taken == 0
    elseif walked == 2 * up then
      good = taken == 0 and board[from + up] == 0 and from // 10 == (us == 1 and 3 or 8)
    elseif walked == up - 1 or walked == up + 1 then
      good = taken ~= 0 or to == s.passing
    end
    if to // 10 == (us == 1 and 9 or 2) then good = good and promotion >= 2 and promotion <= 5; promotion = 0 end
  elseif piece == 2 then
    for i = 1, 8 do good = good or walked == Jumps[i] end
  elseif piece == 6 then
    if walked == 2 or walked == -2 then return promotion == 0 and can_castle(s, from, walked // 2) and not attacked(board, from, -us) end
    for i = 1, 8 do good = good or walked == Around[i] end
    king = to
  else
    for _, step in ipairs(Slides[piece]) do
      local at = from + step
      while at ~= to and board[at] == 0 do at = at + step end
      good = good or at == to
    end
  end
  return good and promotion == 0 and safe(board, king, us, from, to)
end

-- O maior tamanho de uma partida, em meios lances. Até aí, abrir a guardada cabe numa chamada do motor.
Chess.Longest = 1000

-- Joga, se o lance for possível. Devolve se jogou e, se não, o motivo.
function Chess.play(s, move)
  if s.count >= Chess.Longest then return false, "a partida chegou a " .. Chess.Longest .. " meios lances, e não passa disso" end
  move = math.tointeger(move)
  if not possible(s, move) then return false, "não é possível" end
  Chess.make(s, move)
  return true
end

function Chess.in_check(s) return attacked(s.board, s.kings[s.turn == 1 and 1 or 2], -s.turn) end

-- Quantas vezes esta posição já apareceu, contando agora: mesmas peças, mesma vez, mesmos roques e mesma tomada de passagem.
-- Depois de tomada ou de lance de peão ela não volta; por isso basta olhar até onde o relógio alcança.
function Chess.times(s)
  local found, key, keys = 1, s.key, s.keys
  for i = s.count - 1, math.max(s.count - s.clock + 1, 1), -2 do
    if keys[i] == key then found = found + 1 end
  end
  return found
end

-- Ninguém tem peça para dar mate: rei contra rei, com um cavalo ou um bispo só, ou com bispos que andam todos na mesma cor.
local function too_few(board)
  local knights, bishops = 0, {[0] = 0, [1] = 0}
  for i = 1, 64 do
    local square = Squares[i]
    local piece = math.abs(board[square])
    if piece == 1 or piece == 4 or piece == 5 then return false end
    if piece == 2 then knights = knights + 1 end
    if piece == 3 then local color = (square // 10 + square) % 2; bishops[color] = bishops[color] + 1 end
  end
  if knights > 0 then return knights == 1 and bishops[0] + bishops[1] == 0 end
  return bishops[0] == 0 or bishops[1] == 0
end

-- Como está a partida: "playing", "mate" (perdeu quem tem a vez), ou o empate: "stalemate" (afogamento), "material" (falta de peças),
-- "repetition" (três vezes a mesma posição) e "fifty" (cinquenta lances de cada lado sem tomada nem peão). O mate vale mais que o empate.
function Chess.status(s)
  local n, check = Chess.generate(s, {})
  if n == 0 then return check and "mate" or "stalemate" end
  if too_few(s.board) then return "material" end
  if Chess.times(s) >= 3 then return "repetition" end
  if s.clock >= 100 then return "fifty" end
  return "playing"
end

-- Conta as sequências de lances até essa profundidade. É a prova do gerador.
function Chess.count(s, depth, lists)
  lists = lists or {}
  local list = lists[depth] or {}
  lists[depth] = list
  local n = Chess.generate(s, list)
  if depth <= 1 then return depth == 1 and n or 1 end
  local total = 0
  for i = 1, n do
    Chess.make(s, list[i])
    total = total + Chess.count(s, depth - 1, lists)
    Chess.unmake(s)
  end
  return total
end

return Chess
