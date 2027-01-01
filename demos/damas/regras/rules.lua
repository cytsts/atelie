-- SPDX-License-Identifier: MIT
-- As regras das damas brasileiras: lances possíveis, jogar, desfazer, vitória e empate. Só conta: não conhece tela, som, arquivo nem hora.
--
-- Fonte: FMJD, Official Rules of the game in draughts-64, com o artigo 5, da versão brasileira. Os números citados aqui são os artigos dela.
-- O endereço e o que foi preciso interpretar estão no README.md.
--
-- O tabuleiro é uma lista de 32 números, só com as casas escuras: a1 é a 1, c1 a 2, b2 a 5, e h8 a 32. Casa vazia é 0, pedra branca 1, dama
-- branca 2, pedra preta -1 e dama preta -2. O lado também é um número: 1 para as brancas e -1 para as pretas.
--
-- As regras não sorteiam nada. Só a máquina sorteia, pela semente dela, que fica na partida, em game.machine_seed: por isso a partida gravada
-- no meio continua como continuaria.
local draughts = {WHITE = 1, BLACK = -1}

-- O maior tamanho de uma partida, em meios-lances. A regra deixa uma partida durar milhares, e assim a gravada tem limite.
draughts.LONGEST = 1000

-- A semente tem 52 bits porque o Ateliê grava número como double: com 64, os últimos se perderiam ao gravar.
local SEED_MASK = (1 << 52) - 1

local START = "W:Wa1,c1,e1,g1,b2,d2,f2,h2,a3,c3,e3,g3:Bb6,d6,f6,h6,a7,c7,e7,g7,b8,d8,f8,h8"
-- Quantos meios-lances cabem em cada contagem de empate: o dobro dos lances da regra, porque conta os dois lados.
local KINGS_ONLY, THREE_KINGS, FEW_PIECES, LONG_DIAGONAL = 30, 30, 10, 10
local BALANCE = {[4] = 60, [5] = 60, [6] = 120, [7] = 120}

local names, numbers = {}, {}                               -- 1 -> "a1" e "a1" -> 1
local rays = {{}, {}, {}, {}}                               -- rays[direção][casa]: as casas dali até a borda. 1 e 2 sobem; 3 e 4 descem
local long = {}                                             -- as casas da diagonal grande, de a1 a h8

-- O sorteio: um inteiro de 1 a n, e a semente seguinte. Só conta com inteiros, e com a mesma semente responde sempre igual.
function draughts.draw(seed, n)
  seed = seed + 0x9E3779B97F4A7C15 & SEED_MASK
  local mixed = (seed ~ seed >> 30) * 0xBF58476D1CE4E5B9
  mixed = (mixed ~ mixed >> 27) * 0x94D049BB133111EB
  return ((mixed ~ mixed >> 31) >> 1) % n + 1, seed
end

local function square(column, row)                          -- de 0 a 7
  if column >= 0 and column < 8 and row >= 0 and row < 8 then return row * 4 + column // 2 + 1 end
end
for row = 0, 7 do
  for column = row % 2, 7, 2 do
    local here = square(column, row)
    names[here] = string.char(97 + column) .. row + 1
    numbers[names[here]] = here
    long[here] = row == column
    for direction, step in ipairs{{-1, 1}, {1, 1}, {-1, -1}, {1, -1}} do
      local ray, x, y = {}, column + step[1], row + step[2]
      while square(x, y) do
        ray[#ray + 1] = square(x, y)
        x, y = x + step[1], y + step[2]
      end
      rays[direction][here] = ray
    end
  end
end

local function crowns(side, at) return side == 1 and at > 28 or side == -1 and at < 5 end

-- Segue uma tomada a partir de `at` e guarda em `found` as que tomam mais pedras até agora (5.1). A pedra tomada só sai do tabuleiro no fim
-- (4.11): até lá ela vale como uma nossa, que ninguém pula, e por isso não é pulada duas vezes (4.8).
local function follow(board, side, king, from, at, taken, path, mask, found)
  local more = false
  for direction = 1, 4 do                                   -- a pedra também toma para trás (4.1)
    local ray = rays[direction][at]
    local i = 1
    if king then while board[ray[i]] == 0 do i = i + 1 end end
    local victim = ray[i]
    if victim and board[victim] * side < 0 and board[ray[i + 1]] == 0 then
      more = true
      local was = board[victim]
      board[victim] = side
      taken[#taken + 1] = victim
      repeat
        i = i + 1
        path[#path + 1] = ray[i]
        follow(board, side, king, from, ray[i], taken, path, mask | 1 << victim, found)
        path[#path] = nil
      until not king or board[ray[i + 1]] ~= 0
      taken[#taken] = nil
      board[victim] = was
    end
  end
  if more or #taken == 0 or #taken < found.most then return end
  if #taken > found.most then
    found.most = #taken
    for i = #found, 1, -1 do found[i] = nil end
  end
  for _, other in ipairs(found) do                          -- outro caminho que toma as mesmas pedras e para na mesma casa é o mesmo lance
    if other.from == from and other.to == at and other.mask == mask then return end
  end
  found[#found + 1] = {from = from, to = at, mask = mask, taken = table.move(taken, 1, #taken, 1, {}), path = table.move(path, 1, #path, 1, {})}
end

-- Os lances possíveis num tabuleiro. Havendo tomada, só ela vale (4.2 e 4.3). Cada um é {from, to}, e a tomada traz ainda `taken`, as casas
-- das pedras tomadas, e `path`, as casas onde se para no caminho.
function draughts.generate(board, side)
  local found = {most = 0}
  for from = 1, 32 do
    local piece = board[from] * side
    if piece > 0 then
      board[from] = 0                                       -- a casa de onde se sai fica livre para a volta
      follow(board, side, piece == 2, from, from, {}, {}, 0, found)
      board[from] = piece * side
    end
  end
  if found.most > 0 then return found end
  for from = 1, 32 do
    local piece = board[from] * side
    if piece == 1 then
      for direction = side == 1 and 1 or 3, side == 1 and 2 or 4 do
        local to = rays[direction][from][1]
        if board[to] == 0 then found[#found + 1] = {from = from, to = to} end
      end
    elseif piece == 2 then
      for direction = 1, 4 do
        for _, to in ipairs(rays[direction][from]) do
          if board[to] ~= 0 then break end
          found[#found + 1] = {from = from, to = to}
        end
      end
    end
  end
  return found
end

-- Faz o lance só no tabuleiro, e devolve o que `unmake` precisa para voltar: a peça que andou e as que saíram.
function draughts.make(board, move)
  local piece, out = board[move.from], nil
  board[move.from] = 0
  if move.taken then
    out = {}
    for i, at in ipairs(move.taken) do out[i], board[at] = board[at], 0 end
  end
  -- Vira dama só a pedra que para na última fileira (3.6). A que passa por ela tomando continua pedra (5.2).
  board[move.to] = (piece == 1 or piece == -1) and crowns(piece, move.to) and piece * 2 or piece
  return piece, out
end

function draughts.unmake(board, move, piece, out)
  board[move.to] = 0
  if out then for i, at in ipairs(move.taken) do board[at] = out[i] end end
  board[move.from] = piece
end

local function count(board)
  local men, kings, lone = {[1] = 0, [-1] = 0}, {[1] = 0, [-1] = 0}, {}
  for at = 1, 32 do
    local piece = board[at]
    if piece == 1 or piece == -1 then men[piece] = men[piece] + 1
    elseif piece ~= 0 then kings[piece // 2], lone[piece // 2] = kings[piece // 2] + 1, at end
  end
  return men, kings, lone
end

-- O final de uma dama sozinha: qual é, e se ela está na diagonal grande contra três peças.
local function ending(board)
  local men, kings, lone = count(board)
  for side = -1, 1, 2 do
    local other = -side
    if men[side] == 0 and kings[side] == 1 and kings[other] > 0 then
      local all = men[other] + kings[other]
      return kings[other] >= 3 and "three_kings" or all <= 2 and "few_pieces" or "", all == 3 and long[lone[side]]
    end
  end
  return "", false
end

local function key(board, turn) return table.concat(board, ",") .. (turn == 1 and "w" or "b") end

-- Uma partida nova. Sem `position`, a do começo, com a vez das brancas (3.3). A posição se escreve "W:Wa1,Kc3:Bb6": de quem é a vez, as
-- brancas e as pretas, com K antes da casa de uma dama.
--
-- `machine_seed` é um inteiro sorteado fora daqui, e só contam os 52 bits de baixo. Sem máquina, não precisa.
--
-- A partida é uma tabela só de números, textos e outras tabelas assim: dá para gravar e ler de volta.
function draughts.new(position, machine_seed)
  if machine_seed ~= nil and math.type(machine_seed) ~= "integer" then return nil, "a semente da máquina é um inteiro" end
  position = position or START
  if type(position) ~= "string" then return nil, "a posição é um texto" end
  local turn, white, black = position:match("^([WB]):W([^:]*):B([^:]*)$")
  if not turn then return nil, "a posição se escreve como W:Wa1,Kc3:Bb6" end
  local board = {}
  for at = 1, 32 do board[at] = 0 end
  for side, list in pairs{[1] = white, [-1] = black} do
    for item in list:gmatch("[^,]+") do
      local king, name = item:match("^(K?)(%w+)$")
      local at = numbers[name]
      if not at or board[at] ~= 0 then return nil, "casa que não existe, ou repetida: " .. item end
      if king == "" and crowns(side, at) then return nil, "pedra na fileira em que já seria dama: " .. item end
      board[at] = king == "K" and side * 2 or side
    end
  end
  local game = {start = position, board = board, turn = turn == "W" and 1 or -1, log = {}}
  game.machine_seed = machine_seed and machine_seed & SEED_MASK
  game.first = key(board, game.turn)
  -- Há quantos meios-lances: só dama anda, sem tomada; ninguém toma nem vira dama; dura este final; a dama sozinha está na diagonal grande.
  game.kings_only, game.balance, game.alone, game.diagonal = 0, 0, 0, 0
  game.ending, game.on_diagonal = ending(board)
  return game
end

function draughts.moves(game) return draughts.generate(game.board, game.turn) end

-- As mesmas peças tomadas, em qualquer ordem: dois caminhos que tomam as mesmas são o mesmo lance.
local function same_taken(one, other)
  if not one or type(other) ~= "table" then return one == other end
  if #one ~= #other then return false end
  for _, at in ipairs(one) do
    local found = false
    for _, also in ipairs(other) do found = found or also == at end
    if not found then return false end
  end
  return true
end

-- Joga um lance que já se sabe possível.
local function advance(game, move)
  local step = {move = move, kings_only = game.kings_only, balance = game.balance, alone = game.alone, diagonal = game.diagonal, ending = game.ending, on_diagonal = game.on_diagonal}
  step.piece, step.out = draughts.make(game.board, move)
  local man, crowned = step.piece == 1 or step.piece == -1, game.board[move.to] ~= step.piece
  game.turn = -game.turn
  game.kings_only = (man or step.out) and 0 or game.kings_only + 1
  game.balance = (crowned or step.out) and 0 or game.balance + 1
  game.ending, game.on_diagonal = ending(game.board)
  game.alone = (step.out or game.ending ~= step.ending) and 0 or game.alone + 1
  game.diagonal = (step.out or not (game.on_diagonal and step.on_diagonal)) and 0 or game.diagonal + 1
  step.key = key(game.board, game.turn)
  game.log[#game.log + 1] = step
end

-- Desfaz o último lance. Falso se não há nenhum.
function draughts.undo(game)
  local step = table.remove(game.log)
  if not step then return false end
  draughts.unmake(game.board, step.move, step.piece, step.out)
  game.turn = -game.turn
  for _, field in ipairs{"kings_only", "balance", "alone", "diagonal", "ending", "on_diagonal"} do game[field] = step[field] end
  return true
end

-- Quantas vezes a posição de agora já apareceu. Pedra que anda e tomada não voltam: só se olha até a última delas.
local function repeated(game)
  local steps, times = #game.log, 1
  local now = steps > 0 and game.log[steps].key or game.first
  for back = 1, game.kings_only do
    local before = steps - back
    if (before > 0 and game.log[before].key or game.first) == now then times = times + 1 end
  end
  return times
end

-- O que `outcome` responde, com os lances possíveis já listados.
local function ended(game, moves)
  local men, kings = count(game.board)
  local turn = game.turn
  if men[turn] + kings[turn] == 0 then return -turn, "no_pieces" end
  if #moves == 0 then return -turn, "no_moves" end
  if repeated(game) >= 3 then return 0, "repetition" end
  if game.diagonal >= LONG_DIAGONAL then return 0, "long_diagonal" end
  if game.ending == "few_pieces" and game.alone >= FEW_PIECES then return 0, "few_pieces" end
  if game.ending == "three_kings" and game.alone >= THREE_KINGS then return 0, "three_kings" end
  if game.kings_only >= KINGS_ONLY then return 0, "kings_only" end
  local limit = BALANCE[men[1] + men[-1] + kings[1] + kings[-1]]
  if limit and kings[1] > 0 and kings[-1] > 0 and game.balance >= limit then return 0, "balance" end
end

-- Como a partida acabou, ou nada se ela continua: quem ganhou, 1 ou -1, ou 0 se empatou; e por quê, num destes nomes:
--   no_pieces      quem joga não tem mais peças (7.1.3)
--   no_moves       quem joga está trancado (7.1.2)
--   repetition     a mesma posição, com a mesma vez, pela terceira vez (8.2)
--   three_kings    três damas ou mais contra uma, 15 lances de cada lado (8.3)
--   kings_only     15 lances de cada lado só de damas, sem tomada (8.4)
--   balance        os dois com dama, sem tomada nem dama nova: 30 lances de cada lado com 4 ou 5 peças, 60 com 6 ou 7 (8.5)
--   long_diagonal  três peças, com dama, contra uma dama na diagonal grande, 5 lances de cada lado (8.6)
--   too_long       chegou ao tamanho máximo, draughts.LONGEST, sem vencedor; quem diz é o projeto, e não a FMJD
--   few_pieces     duas damas, dama e pedra, ou uma dama, contra uma dama, 5 lances de cada lado (8.7)
function draughts.outcome(game)
  local winner, why = ended(game, draughts.moves(game))
  if not why and #game.log >= draughts.LONGEST then return 0, "too_long" end
  return winner, why
end

local TOO_LONG = "a partida passa do tamanho máximo, de " .. draughts.LONGEST .. " meios-lances"

-- Joga um dos lances que `moves` devolveu: contam a origem, o destino e as peças tomadas. Recusado, devolve false e o porquê, e nada muda.
-- Depois do fim, com vitória ou empate, nada mais se joga.
function draughts.play(game, move)
  if type(move) ~= "table" then return false, "o lance é uma tabela, com from e to, e com taken na tomada" end
  local moves = draughts.moves(game)
  if ended(game, moves) then return false, "a partida já acabou" end
  if #game.log >= draughts.LONGEST then return false, TOO_LONG end
  for _, one in ipairs(moves) do                            -- vale o lance das regras, e não a tabela que veio de fora
    if one.from == move.from and one.to == move.to and same_taken(one.taken, move.taken) then
      advance(game, one)
      return true
    end
  end
  return false, "esse lance não se pode jogar agora"
end

-- O lance como se escreve (9.5): "c3-d4", e a tomada com todas as casas onde se para, "c3:e5:g7".
function draughts.text(move)
  if not move.path then return names[move.from] .. "-" .. names[move.to] end
  local parts = {names[move.from]}
  for _, at in ipairs(move.path) do parts[#parts + 1] = names[at] end
  return table.concat(parts, ":")
end

-- A partida inteira numa lista só de textos, que é o que cabe num campo do Ateliê: a posição do começo, a semente da máquina agora, ou nada
-- no lugar dela, e os lances. Comprida demais, devolve false e o porquê.
function draughts.record(game)
  if #game.log > draughts.LONGEST then return false, TOO_LONG end
  local list = {game.start, game.machine_seed and tostring(game.machine_seed) or ""}
  for i, step in ipairs(game.log) do list[i + 2] = draughts.text(step.move) end
  return list
end

-- Joga de novo uma partida gravada, aos poucos para caber no teto do script, e recusa o que a regra não deixa. Devolve uma função: cada
-- chamada, com quantos meios-lances refazer agora, devolve nil enquanto falta; no fim, a partida, ou false e o porquê.
-- A lista é copiada ao começar: mudá-la depois não muda o que se lê.
draughts.SLICE = 100                                        -- quantos meios-lances refazer por passo do jogo
function draughts.replaying(list)
  local game, wrong, done = nil, nil, 2
  if type(list) ~= "table" or type(list[1]) ~= "string" then
    wrong = "a partida gravada é uma lista de textos, e o primeiro é a posição do começo"
  elseif #list - 2 > draughts.LONGEST then
    wrong = TOO_LONG
  elseif list[2] ~= "" and not tonumber(list[2]) then
    wrong = "depois da posição vem a semente da máquina, ou um texto vazio"
  else
    game, wrong = draughts.new(list[1], tonumber(list[2]))
    list = table.move(list, 1, #list, 1, {})
  end
  return function(slice)
    if wrong then return false, wrong end
    for i = done + 1, math.min(#list, done + slice) do
      local moves, text, chosen = draughts.moves(game), list[i], nil
      local from, to = tostring(text):match("^(%w%w).*(%w%w)$")
      for _, move in ipairs(moves) do                       -- escrever todos os lances custa caro: só os que saem e param no mesmo lugar
        if names[move.from] == from and names[move.to] == to and draughts.text(move) == text then chosen = move end
      end
      if not chosen or ended(game, moves) then
        wrong = "lance " .. i - 2 .. ": não se pode jogar " .. tostring(text)
        return false, wrong
      end
      advance(game, chosen)
      done = i
    end
    if done >= #list then return game end
  end
end

-- O mesmo, de uma vez: só para partida curta, ou fora do teto do script.
function draughts.replay(list) return draughts.replaying(list)(math.huge) end

return draughts
