-- SPDX-License-Identifier: MIT
-- O que todo teste usa: conferir, dar nome a cada parte, e a partida escrita em lances.
local wrong, title = 0, ""

function test(name, run)
  title = name
  local before = wrong
  run()
  print((wrong == before and "passou  " or "FALHOU  ") .. name)
end

function equal(got, wanted, what)
  if got == wanted then return end
  wrong = wrong + 1
  print(("  %s: %s: veio %s, e era %s"):format(title, what or "valor", tostring(got), tostring(wanted)))
end

function finish() if wrong > 0 then error(wrong .. " conferências falharam", 0) end end

function position(fen) return assert(Chess.read_position(fen)) end

-- A partida em PGN e de volta, numa fatia só: aqui não há teto.
function to_pgn(...) return Chess.continue(Chess.write_game(...), math.huge) end
function from_pgn(text) return Chess.continue(Chess.read_game(text), math.huge) end

-- Joga "e4 e5 Nf3" na partida, conferindo cada lance.
function play(s, moves)
  for text in moves:gmatch("%S+") do assert(Chess.play(s, assert(Chess.read_move(s, text)))) end
  return s
end

-- Joga ao acaso, sempre o mesmo acaso para a mesma semente, até a partida ter `most` meios lances ou não haver lance. Não para nos empates.
function wander(s, most, seed, each)
  while s.count < most do
    local moves = Chess.moves(s)
    if #moves == 0 then break end
    seed = seed * 16807 % 2147483647
    Chess.make(s, moves[seed % #moves + 1])
    if each then each() end
  end
  return s
end

-- Para onde vai a peça desta casa, em ordem: "d3 d4". Peão que vira peça diz qual.
function reach(s, square)
  local names = {}
  for _, move in ipairs(Chess.moves(s, Chess.square(square))) do
    local _, to, becomes = Chess.parts(move)
    names[#names + 1] = Chess.name(to) .. ("NBRQ"):sub(becomes - 1, becomes == 0 and -9 or becomes - 1)
  end
  table.sort(names)
  return table.concat(names, " ")
end

-- As seis posições da Chess Programming Wiki, com a contagem publicada em cada profundidade. A última é a da tabela de docs/demos.md.
Known = {
  {Chess.Start, 20, 400, 8902, 197281, 4865609},
  {"r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 48, 2039, 97862, 4085603},
  {"8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 14, 191, 2812, 43238},
  {"r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 6, 264, 9467, 422333},
  {"rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 44, 1486, 62379, 2103487},
  {"r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10", 46, 2079, 89890, 3894594},
}

-- Conta nas seis posições, da profundidade 1 até a última, ou parando `less` antes dela.
function count_known(less)
  for i, one in ipairs(Known) do
    test(("contagem da posição %d até a profundidade %d"):format(i, #one - 1 - less), function()
      local s = position(one[1])
      for depth = 1, #one - 1 - less do equal(Chess.count(s, depth), one[depth + 1], "profundidade " .. depth) end
      equal(Chess.write_position(s), one[1], "posição depois de contar")
    end)
  end
  finish()
end
