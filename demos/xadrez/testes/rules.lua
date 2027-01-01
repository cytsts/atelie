-- SPDX-License-Identifier: MIT
-- Cada regra do xadrez com o seu teste, e as posições são pequenas para se ver o erro.
local check = incluir("testes/apoio/comum.lua")
local Chess = incluir("regras/notation.lua")
local equal, position, play, reach, wander = check.equal, check.position, check.play, check.reach, check.wander

teste("torre, bispo e dama andam até a beirada ou até topar", function()
  equal(reach(position("7k/8/8/8/3R4/8/3P4/K7 w - - 0 1"), "d4"), "a4 b4 c4 d3 d5 d6 d7 d8 e4 f4 g4 h4", "torre")
  equal(reach(position("8/6p1/7k/8/3B4/8/1P6/K7 w - - 0 1"), "d4"), "a7 b6 c3 c5 e3 e5 f2 f6 g1 g7", "bispo")
  equal(#Chess.moves(position("8/8/7k/8/3Q4/8/8/K7 w - - 0 1"), Chess.square("d4")), 26, "dama: 27 casas menos a do rei")
end)

teste("cavalo pula", function()
  equal(reach(Chess.read_position(), "b1"), "a3 c3", "no começo")
  equal(reach(position("7k/8/8/8/3N4/8/8/K7 w - - 0 1"), "d4"), "b3 b5 c2 c6 e2 e6 f3 f5", "no meio")
end)

teste("rei anda uma casa e não entra em xeque", function()
  equal(reach(position("7k/8/8/8/8/8/r7/4K3 w - - 0 1"), "e1"), "d1 f1", "a torre guarda a segunda linha")
  equal(reach(position("4r2k/8/8/8/4K3/8/8/8 w - - 0 1"), "e4"), "d3 d4 d5 f3 f4 f5", "não foge na linha da torre")
  equal(reach(position("8/8/8/8/3k4/8/3K4/8 w - - 0 1"), "d2"), "c1 c2 d1 e1 e2", "um rei não encosta no outro")
end)

teste("peão anda uma, duas no começo, e toma de lado", function()
  equal(reach(position("7k/8/8/8/8/3p1p2/4P3/K7 w - - 0 1"), "e2"), "d3 e3 e4 f3", "brancas")
  equal(reach(position("7k/4p3/3P1P2/8/8/8/8/K7 b - - 0 1"), "e7"), "d6 e5 e6 f6", "pretas")
  equal(reach(position("7k/8/8/8/4p3/8/4P3/K7 w - - 0 1"), "e2"), "e3", "não pula para casa ocupada")
  equal(reach(position("7k/8/8/8/8/4p3/4P3/K7 w - - 0 1"), "e2"), "", "parado")
  equal(reach(position("7k/8/8/8/8/4P3/8/K7 w - - 0 1"), "e3"), "e4", "duas só na primeira vez")
end)

teste("peão que chega ao fim vira dama, torre, bispo ou cavalo", function()
  local s = position("3r3k/4P3/8/8/8/8/8/K7 w - - 0 1")
  equal(reach(s, "e7"), "d8B d8N d8Q d8R e8B e8N e8Q e8R", "andando e tomando")
  play(s, "exd8=N")
  equal(Chess.write_position(s), "3N3k/8/8/8/8/8/8/K7 b - - 0 1", "cavalo")
  Chess.unmake(s)
  equal(Chess.write_position(s), "3r3k/4P3/8/8/8/8/8/K7 w - - 0 1", "desfeito")
  equal(reach(position("7k/8/8/8/8/8/p7/7K b - - 0 1"), "a2"), "a1B a1N a1Q a1R", "pretas")
end)

teste("tomada de passagem: só no lance seguinte, e tira o peão do lado", function()
  local s = play(Chess.read_position(), "e4 a6 e5 d5")
  equal(reach(s, "e5"), "d6 e6", "logo depois")
  play(s, "exd6")
  equal(Chess.write_position(s), "rnbqkbnr/1pp1pppp/p2P4/8/8/8/PPPP1PPP/RNBQKBNR b KQkq - 0 3", "tomou")
  Chess.unmake(s)
  equal(Chess.write_position(s), "rnbqkbnr/1pp1pppp/p7/3pP3/8/8/PPPP1PPP/RNBQKBNR w KQkq d6 0 3", "desfeito")
  play(s, "h3 h6")
  equal(reach(s, "e5"), "e6", "um lance depois, não pode mais")
  equal(reach(position("8/8/8/8/3pP2k/8/8/K7 b - e3 0 1"), "d4"), "d3 e3", "pretas")
  equal(reach(position("8/8/8/8/R2pP2k/8/8/K7 b - e3 0 1"), "d4"), "d3", "tiraria os dois peões da frente do rei")
  equal(reach(position("8/8/8/4k3/3pP3/8/8/K7 b - e3 0 1"), "d4"), "d3 e3", "pode")
  equal(reach(position("8/8/8/6k1/3pP3/8/8/K1B5 b - e3 0 1"), "d4"), "e3", "tapa o xeque do bispo")
end)

teste("peça presa não abre o rei, e xeque obriga a responder", function()
  equal(reach(position("4r2k/8/8/8/8/8/4N3/4K3 w - - 0 1"), "e2"), "", "cavalo preso")
  equal(reach(position("4r2k/8/8/8/8/8/4R3/4K3 w - - 0 1"), "e2"), "e3 e4 e5 e6 e7 e8", "torre presa anda na linha")
  local s = position("4r2k/8/8/8/8/8/3P1B2/R3K3 w - - 0 1")
  equal(Chess.in_check(s), true, "está em xeque")
  equal(reach(s, "f2"), "e3", "o bispo tapa")
  equal(reach(s, "a1"), "", "a torre não ajuda")
  equal(reach(position("4r1k1/8/8/8/8/5n2/8/4K2R w - - 0 1"), "h1"), "", "em xeque duplo, só o rei anda")
end)

teste("roque dos dois lados, e a torre vai junto", function()
  local fen = "r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1"
  local s = position(fen)
  equal(reach(s, "e1"), "c1 d1 d2 e2 f1 f2 g1", "os dois")
  play(s, "O-O O-O-O")
  equal(Chess.write_position(s), "2kr3r/8/8/8/8/8/8/R4RK1 w - - 2 2", "feitos")
  Chess.unmake(s); Chess.unmake(s)
  equal(Chess.write_position(s), fen, "desfeitos")
  play(s, "O-O-O O-O")
  equal(Chess.write_position(s), "r4rk1/8/8/8/8/8/8/2KR3R w - - 2 2", "os outros dois")
end)

teste("quando o roque não pode", function()
  local function castles(fen)
    local s, names = position(fen), ""
    for _, move in ipairs(Chess.moves(s, s.kings[1])) do
      local from, to = Chess.parts(move)
      if math.abs(to - from) == 2 then names = names .. (to > from and "K" or "Q") end
    end
    return names
  end
  equal(castles("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1"), "KQ", "livre")
  equal(castles("4k3/8/8/8/8/8/8/R3K2R w Q - 0 1"), "Q", "sem direito de um lado")
  equal(castles("4k3/8/8/8/8/8/8/RN2K1NR w KQ - 0 1"), "", "com peça no meio")
  equal(castles("4k3/8/8/8/4r3/8/8/R3K2R w KQ - 0 1"), "", "em xeque")
  equal(castles("4k3/8/8/8/5r2/8/8/R3K2R w KQ - 0 1"), "Q", "passando por casa atacada")
  equal(castles("4k3/8/8/8/2r5/8/8/R3K2R w KQ - 0 1"), "K", "chegando em xeque")
  equal(castles("4k3/8/8/8/1r6/8/8/R3K2R w KQ - 0 1"), "KQ", "a casa da torre pode ser atacada")
  local function rights(moves) return Chess.write_position(play(position("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1"), moves)):match("^%S+ %S+ (%S+)") end
  equal(rights("Ke2 Ra7 Ke1"), "k", "o rei andou e voltou")
  equal(rights("Rh2 Ke7 Rh1"), "Q", "a torre andou e voltou")
  equal(rights("Rxa8+"), "Kk", "a torre foi tomada")
end)

teste("mate", function()
  local s = play(Chess.read_position(), "f3 e5 g4 Qh4")
  equal(Chess.status(s), "mate", "mate do louco")
  equal(#Chess.moves(s), 0, "sem lance")
  equal(Chess.result(s), "0-1", "pretas venceram")
  equal(Chess.status(play(Chess.read_position(), "e4 e5 Bc4 Nc6 Qh5 Nf6 Qxf7")), "mate", "mate do pastor")
  equal(Chess.status(position("R6k/8/7K/8/8/8/8/8 b - - 100 80")), "mate", "no centésimo lance, o mate vale mais que o empate")
  equal(Chess.status(play(Chess.read_position(), "e4 f6 Qh5")), "playing", "xeque que se responde não é mate")
end)

teste("empate por afogamento", function()
  equal(Chess.status(position("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1")), "stalemate", "sem lance e sem xeque")
  equal(Chess.result(position("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1")), "1/2-1/2", "resultado")
  equal(Chess.status(position("7k/5Q2/6K1/8/8/8/p7/8 b - - 0 1")), "playing", "um peão ainda anda")
end)

teste("empate por repetição: três vezes a mesma posição", function()
  local s = play(Chess.read_position(), "Nf3 Nf6 Ng1 Ng8")
  equal(Chess.times(s), 2, "voltou ao começo")
  play(s, "Nf3 Nf6 Ng1")
  equal(Chess.status(s), "playing", "ainda não")
  play(s, "Ng8")
  equal(Chess.status(s), "repetition", "terceira vez")
  Chess.unmake(s)
  equal(Chess.status(s), "playing", "desfeito")
  s = play(position("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1"), "Ke2 Ke7 Ke1 Ke8 Ke2 Ke7 Ke1 Ke8")
  equal(Chess.times(s), 2, "sem os roques, a posição do começo era outra")
  s = play(Chess.read_position(), "e4 a6 e5 d5 Nf3 Nf6 Ng1 Ng8 Nf3 Nf6 Ng1 Ng8")
  equal(Chess.times(s), 2, "com a tomada de passagem possível, era outra")
  s = play(Chess.read_position(), "e4 Nf6 Nf3 Ng8 Ng1 Nf6 Nf3 Ng8 Ng1")
  equal(Chess.times(s), 3, "peão que andou duas e ninguém pode tomar não muda a posição")
end)

teste("empate por cinquenta lances", function()
  local s = position("7k/8/8/8/8/8/4P3/R6K w - - 98 90")
  play(s, "Ra2")
  equal(Chess.status(s), "playing", "noventa e nove")
  play(s, "Kg7")
  equal(Chess.status(s), "fifty", "cem")
  Chess.unmake(s)
  equal(s.clock, 99, "desfeito")
  equal(play(position("7k/8/8/8/8/8/4P3/R6K w - - 99 90"), "e3").clock, 0, "peão recomeça a conta")
  equal(play(position("r6k/8/8/8/8/8/4P3/R6K w - - 99 90"), "Rxa8").clock, 0, "tomada também")
end)

teste("empate por falta de peças", function()
  local few = {"8/8/8/8/8/8/8/K6k w - - 0 1", "8/8/8/8/8/8/8/KN5k w - - 0 1", "8/8/8/8/8/8/8/Kb5k w - - 0 1", "8/8/8/8/8/8/1B6/K1b4k w - - 0 1"}
  for _, fen in ipairs(few) do equal(Chess.status(position(fen)), "material", fen) end
  local enough = {
    "8/8/8/8/8/8/P7/K6k w - - 0 1", "8/8/8/8/8/2N5/8/KN5k w - - 0 1", "8/8/8/8/8/8/2B5/K1b4k w - - 0 1", "8/8/8/8/8/8/1R6/K6k w - - 0 1",
    "8/8/8/8/8/2B5/8/KN5k w - - 0 1",
  }
  for _, fen in ipairs(enough) do equal(Chess.status(position(fen)), "playing", fen) end
end)

teste("lance que não pode é recusado, e desfazer volta tudo", function()
  local s = Chess.read_position()
  equal(Chess.play(s, Chess.square("e2") | Chess.square("e5") << 7), false, "peão de três casas")
  equal(Chess.unmake(s), nil, "nada a desfazer")
  equal(Chess.write_position(s), Chess.Start, "nada mudou")
  -- Mil lances ao acaso: em cada um, a conta feita aos poucos é igual à refeita do zero. Depois, tudo de volta.
  local number, seen = 7, {}
  for i = 1, 1000 do
    local moves = Chess.moves(s)
    if #moves == 0 then break end
    if i % 50 == 0 then coroutine.yield() end
    number = (number * 16807) % 2147483647
    seen[i] = {Chess.write_position(s), s.key, s.kings[1], s.kings[2]}
    Chess.make(s, moves[number % #moves + 1])
    local key = s.key
    Chess.settle(s)
    if s.key ~= key then equal(s.key, key, "marca da posição no lance " .. i) break end
  end
  for i = s.count, 1, -1 do
    if i % 50 == 0 then coroutine.yield() end
    Chess.unmake(s)
    local now = {Chess.write_position(s), s.key, s.kings[1], s.kings[2]}
    for j = 1, 4 do equal(now[j], seen[i][j], "desfazendo o lance " .. i) end
  end
  equal(#seen > 100, true, "a partida ao acaso foi longa")
end)

teste("conferir um lance só diz o mesmo que a lista dos possíveis, para todo número", function()
  local function agree(s)
    local known, before, found = {}, Chess.write_position(s), 0
    for _, move in ipairs(Chess.moves(s)) do known[move] = true end
    for move = 0, (1 << 17) - 1 do
      if move % 2048 == 0 then coroutine.yield() end
      if Chess.play(s, move) then
        found = found + 1
        if not known[move] then equal(move, nil, before .. ": aceitou") end
        Chess.unmake(s)
      elseif known[move] then
        equal(nil, move, before .. ": recusou")
      end
    end
    equal(Chess.write_position(s), before, "a posição depois de conferir")
    return found
  end
  local castles = {"r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1", "r3k2r/8/8/8/8/8/8/R3K2R b Kq - 0 1", "4k3/8/8/8/8/8/4r3/R3K2R w KQ - 0 1", "1r2k1r1/8/8/8/8/8/8/R3K2R w KQ - 0 1",
    "rn2k1nr/8/8/8/8/8/8/R3K2R b kq - 0 1", "8/8/8/8/k2Pp2Q/8/8/3K4 b - d3 0 1", "4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1"}
  for _, one in ipairs(check.known) do agree(position(one[1])) end
  for _, fen in ipairs(castles) do agree(position(fen)) end
  for seed = 1, 4 do                                        -- e em partidas ao acaso, a cada vinte lances
    local s, total = Chess.read_position(), 0
    wander(s, 200, seed, function() if s.count % 20 == 0 then total = total + agree(s) end end)
    equal(total > 50, true, "conferiu lances de verdade")
  end
  local s = Chess.read_position()
  for _, move in ipairs{-1, 1 << 17 | 32 | 42 << 7, 1.5, "e4", {}, false} do equal(Chess.play(s, move), false, "não é um lance: " .. tostring(move)) end
end)
