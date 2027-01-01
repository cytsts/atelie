-- SPDX-License-Identifier: MIT
-- O que os testes dividem: conferir, montar uma posição, escrever a partida em lances, e as contas compridas em pedaços. O teto de instruções é por
-- chamada, e coroutine.yield() faz as vezes do passo seguinte do jogo.
local Chess = incluir("regras/notation.lua")
local Machine = incluir("regras/machine.lua")
local check = {}

function check.equal(got, wanted, what)
  if got ~= wanted then error(("%s: veio %s, e era %s"):format(what or "valor", tostring(got), tostring(wanted)), 2) end
end
local equal = check.equal

function check.position(fen) return assert(Chess.read_position(fen)) end

-- Faz um trabalho até o fim, `slice` por vez, e devolve o que ele deu. `each`, se vier, recebe quantas instruções cada pedaço gastou.
local function work(continue, job, slice, each)
  local got
  repeat
    coroutine.yield()
    local before = restam()
    got = table.pack(continue(job, slice))
    if each then each(before - restam()) end
  until got[1] ~= nil
  return table.unpack(got, 1, got.n)
end
function check.write(job, each) return work(Chess.continue, job, 20, each) end
function check.think(thinking, slice, each) return work(Machine.continue, thinking, slice or 50, each) end

-- A partida em PGN e de volta, e o lance da máquina com tantas contas.
function check.to_pgn(...) return check.write(Chess.write_game(...)) end
function check.from_pgn(text) return check.write(Chess.read_game(text)) end
function check.move(s, budget) return check.think(Machine.start(s, budget)) end

-- Quantas instruções uma chamada gasta, de mil em mil. Ela tem o teto inteiro.
function check.spent(run)
  coroutine.yield()
  local before = restam()
  run()
  return before - restam()
end

-- Joga "e4 e5 Nf3" na partida, conferindo cada lance.
function check.play(s, moves)
  for text in moves:gmatch("%S+") do assert(Chess.play(s, assert(Chess.read_move(s, text)))) end
  return s
end

-- Joga ao acaso, sempre o mesmo acaso para a mesma semente, até a partida ter `most` meios lances ou não haver lance. Não para nos empates.
function check.wander(s, most, seed, each)
  while s.count < most do
    if s.count % 20 == 0 then coroutine.yield() end
    local moves = Chess.moves(s)
    if #moves == 0 then break end
    seed = seed * 16807 % 2147483647
    Chess.make(s, moves[seed % #moves + 1])
    if each then each() end
  end
  return s
end

-- Para onde vai a peça desta casa, em ordem: "d3 d4". Peão que vira peça diz qual.
function check.reach(s, square)
  local names = {}
  for _, move in ipairs(Chess.moves(s, Chess.square(square))) do
    local _, to, becomes = Chess.parts(move)
    names[#names + 1] = Chess.name(to) .. ("NBRQ"):sub(becomes - 1, becomes == 0 and -9 or becomes - 1)
  end
  table.sort(names)
  return table.concat(names, " ")
end

-- As seis posições da Chess Programming Wiki, com a contagem publicada em cada profundidade. A última é a da tabela de docs/demos.md.
check.known = {
  {Chess.Start, 20, 400, 8902, 197281, 4865609},
  {"r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 48, 2039, 97862, 4085603},
  {"8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 14, 191, 2812, 43238},
  {"r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 6, 264, 9467, 422333},
  {"rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 44, 1486, 62379, 2103487},
  {"r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10", 46, 2079, 89890, 3894594},
}

-- Quantas sequências há, com a conta das regras nos dois últimos lances e em pedaços antes deles.
local function count(s, depth)
  if depth <= 2 then return Chess.count(s, depth) end
  local total = 0
  for _, move in ipairs(Chess.moves(s)) do
    Chess.make(s, move)
    total = total + count(s, depth - 1)
    Chess.unmake(s)
    coroutine.yield()
  end
  return total
end

-- Um teste para cada uma das seis posições, da profundidade 1 até a última, ou parando `less` antes dela.
function check.counts(less)
  for i, one in ipairs(check.known) do
    teste(("contagem da posição %d até a profundidade %d"):format(i, #one - 1 - less), function()
      local s = check.position(one[1])
      for depth = 1, #one - 1 - less do equal(count(s, depth), one[depth + 1], "profundidade " .. depth) end
      equal(Chess.write_position(s), one[1], "posição depois de contar")
    end)
  end
end

return check
