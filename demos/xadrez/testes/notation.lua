-- SPDX-License-Identifier: MIT
-- Ler e gravar: a posição em FEN, a partida em PGN e o que o jogo guarda.
local check = incluir("testes/apoio/comum.lua")
local Chess = incluir("regras/notation.lua")
local equal, position, play, wander, to_pgn, from_pgn, spent = check.equal, check.position, check.play, check.wander, check.to_pgn, check.from_pgn, check.spent

teste("FEN lida e gravada de volta igual", function()
  local fens = {"rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq e6 0 2", "8/8/8/8/8/8/p7/K6k b - - 73 140", "r3k2r/8/8/8/8/8/8/R3K2R b Kq - 4 9"}
  for _, one in ipairs(check.known) do fens[#fens + 1] = one[1] end
  for _, fen in ipairs(fens) do equal(Chess.write_position(position(fen)), fen, "FEN") end
  equal(Chess.write_position(position("8/8/8/8/8/8/p7/K6k b - -")), "8/8/8/8/8/8/p7/K6k b - - 0 1", "sem os números")
end)

teste("FEN errada é recusada, com o motivo", function()
  local wrong = {
    {"", "são seis partes"}, {"8/8/8/8/8/8/8/K6k w - - 0", "são seis partes"}, {"8/8/8/8/8/8/K6k w - - 0 1", "são oito linhas"},
    {"8/8/8/8/8/8/8/K5k w - - 0 1", "não tem oito casas"}, {"8/8/8/8/8/8/8/K7k w - - 0 1", "casas demais"}, {"8/8/8/8/8/8/8/8/K6k w - - 0 1", "casas demais"},
    {"8/8/8/8/8/8/8/K5xk w - - 0 1", "não existe a peça x"}, {"8/8/8/8/8/8/8/K7 w - - 0 1", "um rei"}, {"8/8/8/8/8/8/8/KK5k w - - 0 1", "um rei"},
    {"8/8/8/8/8/8/8/KP5k w - - 0 1", "peão não fica"}, {"8/8/8/8/8/8/8/K6k x - - 0 1", "a vez"}, {"8/8/8/8/8/8/8/K6k w K - 0 1", "sem o rei ou a torre"},
    {"8/8/8/8/8/8/8/K6k w kK - 0 1", "nesta ordem"}, {"8/8/8/8/8/8/8/K6k w - e6 0 1", "nenhum peão"}, {"8/8/8/8/8/8/8/K6k w - e3 0 1", "passagem errada"},
    {"8/8/8/8/8/8/8/K6k w - - a 1", "são números"}, {"8/8/8/8/8/8/8/K5Rk w - - 0 1", "em xeque"},
  }
  for _, one in ipairs(wrong) do
    local s, why = Chess.read_position(one[1])
    equal(s, nil, one[1])
    equal(tostring(why):find(one[2], 1, true) ~= nil, true, one[1] .. ": " .. tostring(why))
  end
end)

teste("o lance como se escreve", function()
  local function write(fen, from, to, becomes) return Chess.write_move(position(fen), Chess.square(from) | Chess.square(to) << 7 | (becomes or 0) << 14) end
  equal(write("7k/8/8/8/8/8/8/R4R1K w - - 0 1", "a1", "d1"), "Rad1", "duas torres na mesma linha: diz a coluna")
  equal(write("R7/6k1/8/8/8/8/8/R6K w - - 0 1", "a1", "a4"), "R1a4", "na mesma coluna: diz a linha")
  equal(write("6k1/8/8/8/4Q2Q/8/K7/7Q w - - 0 1", "h4", "e1"), "Qh4e1", "três damas: diz a casa")
  equal(write("4r2k/8/8/8/8/4N3/8/N3K3 w - - 0 1", "a1", "c2"), "Nc2", "a outra está presa e não conta")
  equal(write("3r3k/4P3/8/8/8/8/8/K7 w - - 0 1", "e7", "d8", 5), "exd8=Q+", "toma, vira dama e dá xeque")
  equal(write("7k/R7/8/8/8/8/8/1R5K w - - 0 1", "b1", "b8"), "Rb8#", "mate")
  local s = position("7k/8/8/8/8/8/8/R4R1K w - - 0 1")
  equal(select(2, Chess.read_move(s, "Rd1")), "mais de uma peça pode fazer Rd1", "falta dizer qual")
  equal(select(2, Chess.read_move(s, "Rb9")), "não é um lance: Rb9", "casa que não existe")
  equal(select(2, Chess.read_move(s, "Rh4")), "lance que não é possível: Rh4", "casa aonde não chega")
  equal(select(2, Chess.read_move(position("7k/4P3/8/8/8/8/8/K7 w - - 0 1"), "e8")), "lance que não é possível: e8", "falta dizer no que o peão vira")
  s = position("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1")
  equal(Chess.read_move(s, "0-0"), Chess.read_move(s, "O-O"), "roque com zero")
  equal(Chess.read_move(s, "Kg1"), nil, "roque não se escreve como lance de rei")
end)

teste("lance escrito errado não é lido como outro", function()
  local function refused(moves, text)
    local s = play(Chess.read_position(), moves)
    local move, why = Chess.read_move(s, text)
    equal(move, nil, text .. " depois de " .. moves)
    equal(why, "lance que não é possível: " .. text, "o motivo")
  end
  refused("e4 d5", "d5")                                    -- só exd5 chega lá
  refused("e4 d5", "xd5")
  refused("e4 d5", "4xd5")
  refused("e4 a6 e5 d5", "d6")                              -- de passagem também diz a coluna
  refused("e4 d5", "exe5")                                  -- andar não é tomar
  refused("e4 d5", "Nxf3")
  local game, why = from_pgn("1. e4 d5 2. d5 *")
  equal(game, false, "no PGN")
  equal(why, "PGN: lance 2: lance que não é possível: d5", "o motivo no PGN")
  local s = play(Chess.read_position(), "e2-e4 d7-d5 e4xd5 Ng8-f6 Ng1-f3 Nf6xd5 h4 a6 h5 g7g5 hxg6")
  equal(Chess.write_position(s), "rnbqkb1r/1pp1pp1p/p5P1/3n4/8/5N2/PPPP1PP1/RNBQKB1R b KQkq - 0 6", "com a casa de saída continua valendo")
end)

local Short = [=[
[Event "Casual \"de \\ domingo\""]
[Site "?"]
[Date "2027.01.01"]
[Round "-"]
[White "Ana"]
[Black "João"]
[Result "1-0"]
[ECO "C20"]

1. e4 e5 2. Bc4 Nc6 3. Qh5 Nf6 4. Qxf7# 1-0
]=]
teste("os lances escritos, em fatias, são os de um por um", function()
  local s, wanted = Chess.read_position("4k3/P7/8/8/8/8/8/4K2R b K - 3 40"), {"Kd7", "O-O", "Kc7", "a8=Q"}
  play(s, table.concat(wanted, " "))
  local job, list, slices = Chess.write_moves(s), nil, 0
  Chess.unmake(s)                                            -- escreve-se como estava
  repeat list, slices = Chess.continue(job, 1), slices + 1 until list
  equal(table.concat(list, " "), table.concat(wanted, " "), "os lances")
  equal(slices > 3, true, "em fatias: " .. slices)
  equal(#Chess.continue(Chess.write_moves(Chess.read_position()), 20), 0, "partida sem lance")
  local function all(text, fen)                              -- joga, e escreve tudo de novo
    local job, written = Chess.write_moves(play(Chess.read_position(fen), text)), nil
    repeat written = Chess.continue(job, 2) until written
    equal(table.concat(written, " "), text, fen or "do começo")
  end
  all("f3 e5 g4 Qh4#")
  all("e4 e5 Bc4 Nc6 Qh5 Nf6 Qxf7#")
  all("e4 f5 Qh5+ g6 Qxg6+ hxg6")
  all("Nbd2 Kd8", "4k3/8/8/8/8/5N2/8/1N2K3 w - - 0 1")       -- dois cavalos chegam lá: diz a coluna
  all("N1f3 Kd8", "4k3/8/8/6N1/8/8/8/4K1N1 w - - 0 1")       -- na mesma coluna, a fileira
  all("Qh4e1 Kc8", "1k6/8/8/8/4Q2Q/8/8/K6Q w - - 0 1")       -- três damas: as duas
end)

teste("PGN lido e gravado de volta igual", function()
  local s, tags, result = from_pgn(Short)
  equal(s and to_pgn(s, tags, result), Short, "partida curta")
  equal(Chess.status(s), "mate", "como terminou")
  local later = to_pgn(play(position("4k3/P7/8/8/8/8/8/4K2R b K - 3 40"), "Kd7 O-O Kc7 a8=Q"), {{"White", "Bia"}})
  equal(later:find('[SetUp "1"]\n[FEN "4k3/P7/8/8/8/8/8/4K2R b K - 3 40"]\n\n40... Kd7 41. O-O Kc7 42. a8=Q *\n', 1, true) ~= nil, true, "de outra posição: " .. later)
  equal(to_pgn(from_pgn(later)), later, "de outra posição, de volta")
  equal(to_pgn(Chess.read_position(), nil, "0-1"):find("\n\n0%-1\n$") ~= nil, true, "desistiu antes de jogar")
  -- Uma partida longa ao acaso, com linhas quebradas.
  s = wander(Chess.read_position(), 300, 11)
  local long = to_pgn(s, {})
  for line in long:gmatch("[^\n]+") do if #line > 79 then equal(#line, 79, "tamanho da linha") end end
  equal(to_pgn(from_pgn(long)), long, "partida longa")
  equal(s.count > 100, true, "foi longa mesmo")
end)

teste("PGN de outros programas: comentário, variante, nota e espaço", function()
  local text = "\xEF\xBB\xBF[White \"Ana\"]\r\n\r\n% linha de outro programa\r\n1.e4 {o melhor (dizem)} e5 $1 2.Nf3 (2.f4 exf4 (2...d5) 3.Nf3) " ..
    "2...Nc6!? ; resto da linha\n3. Bb5 a6\n1/2-1/2\n\n"
  local s, tags, result = from_pgn(text)
  equal(s and Chess.write_position(s), "r1bqkbnr/1ppp1ppp/p1n5/1B2p3/4P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 0 4", "posição: " .. tostring(tags))
  equal(result, "1/2-1/2", "resultado")
end)

teste("PGN errado é recusado, com o motivo", function()
  local wrong = {
    {"1. e4 e5", "falta o resultado"}, {"1. e4 Ke6 *", "lance 1 das pretas: lance que não é possível: Ke6"}, {"1. e4 { e5 *", "comentário não fecha"},
    {"1. e4 ) *", "sem ter aberto"}, {'[White "Ana]\n*', "não fecha as aspas"}, {'[White "Ana" *', "não fecha"}, {'[A "1"][A "2"] *', "duas vezes"},
    {'[FEN "8/8"] *', "FEN"}, {"1. e4 * 1. d4 *", "uma partida por vez"}, {"1. ola *", "não é um lance: ola"}, {"", "falta o resultado"},
  }
  for _, one in ipairs(wrong) do
    local s, why = from_pgn(one[1])
    equal(s, false, one[1])
    equal(tostring(why):find(one[2], 1, true) ~= nil, true, one[1] .. ": " .. tostring(why))
  end
end)

teste("etiqueta e resultado que não se leriam de volta não são gravados", function()
  local s = play(Chess.read_position(), "e4 e5")
  local wrong = {
    {{{"White", "Ana\nBia"}}, nil, "a etiqueta White tem quebra de linha"}, {{{"Opening", "x\r"}}, nil, "a etiqueta Opening tem quebra de linha"},
    {{{"White", "Ana"}, {"White", "Bia"}}, nil, "a etiqueta White aparece duas vezes"}, {{{"ECO", "C20"}, {"ECO", "C20"}}, nil, "a etiqueta ECO aparece duas vezes"},
    {{{"Meu nome", "Ana"}}, nil, "nome de etiqueta"}, {{}, "2-0", "não existe o resultado 2-0"},
  }
  for i, one in ipairs(wrong) do
    local text, why = to_pgn(s, one[1], one[2])
    equal(text, false, "errada " .. i)
    equal(tostring(why):find(one[3], 1, true) ~= nil, true, "o motivo da " .. i .. ": " .. tostring(why))
  end
  local text = to_pgn(s, {{"White", 'Ana \\ "Bia"'}, {"Opening", ""}})
  local _, tags = from_pgn(text)
  equal(to_pgn(s, tags), text, "barra, aspas e vazio voltam iguais")
  equal(select(2, from_pgn('[White "Ana\\\nBia"] *')), "PGN: a etiqueta White tem quebra de linha", "a leitura também recusa")
end)

teste("o que se guarda é texto e números, e volta inteiro", function()
  local s = play(Chess.read_position(), "Nf3 Nf6 Ng1 Ng8 e4 a6 e5 d5 exd6")
  for name, value in pairs(s) do
    for _, one in pairs(type(value) == "table" and value or {value}) do
      equal(type(one) == "number" or type(one) == "string", true, "campo " .. name)
    end
  end
  local saved = Chess.save(s)
  local again = Chess.load(saved)
  equal(again and to_pgn(again), to_pgn(s), "a mesma partida")
  equal(again.key, s.key, "a mesma posição")
  saved.moves[2] = saved.moves[1]
  equal(Chess.load(saved), nil, "lance estragado")
  local broken = {
    {{moves = {}}, "onde ela começou"}, {{start = 7, moves = {}}, "onde ela começou"}, {{start = Chess.Start}, "a lista dos lances"},
    {{start = Chess.Start, moves = "e4"}, "a lista dos lances"}, {{}, "onde ela começou"}, {{start = "nada", moves = {}}, "FEN"},
    {{start = Chess.Start, moves = {"e4"}}, "lance 1: não é possível"}, {false, "onde ela começou"},
  }
  for i, one in ipairs(broken) do
    local good, game, why = pcall(Chess.load, one[1])
    equal(good, true, "estragada " .. i .. ", sem erro")
    equal(game, nil, "estragada " .. i)
    equal(tostring(why):find(one[2], 1, true) ~= nil, true, "o motivo da " .. i .. ": " .. tostring(why))
  end
end)

teste("a partida guardada mais longa abre numa chamada do motor, e maior que isso é recusada", function()
  local s = wander(Chess.read_position(), Chess.Longest, 1)
  equal(s.count, Chess.Longest, "a partida ficou do maior tamanho")
  local saved, again = Chess.save(s), nil
  local spent = spent(function() again = Chess.load(saved) end)
  dizer(("abrir %d meios lances: %d mil instruções"):format(s.count, spent // 1000))
  equal(spent < 600000, true, "bem abaixo do teto de um milhão")
  equal(again and again.key, s.key, "a mesma posição")
  local played, why = Chess.play(s, Chess.moves(s)[1])
  equal(played, false, "jogar mais um")
  equal(tostring(why):find("chegou a 1000 meios lances", 1, true) ~= nil, true, "o motivo ao jogar: " .. tostring(why))
  Chess.make(s, Chess.moves(s)[1])
  again, why = Chess.load(Chess.save(s))
  equal(again, nil, "abrir uma maior")
  equal(tostring(why):find("vai até 1000", 1, true) ~= nil, true, "o motivo ao abrir: " .. tostring(why))
end)

teste("PGN da partida mais longa, em fatias que cabem no teto do motor", function()
  local most, slices
  local function sliced(job)
    most, slices = 0, 0
    local got = table.pack(check.write(job, function(spent) most, slices = math.max(most, spent), slices + 1 end))
    dizer(("até %d mil instruções por fatia de 20, em %d fatias"):format(most // 1000, slices))
    equal(most < 500000, true, "metade do teto de um milhão")
    return table.unpack(got, 1, got.n)
  end
  local s = wander(Chess.read_position(), Chess.Longest, 1)
  local writing = Chess.write_game(s, {{"White", "Ana"}})
  local last = Chess.unmake(s)                              -- a partida anda enquanto se grava, e o texto é o de quando começou
  local text = sliced(writing)
  equal(s.count, Chess.Longest - 1, "gravar não mexeu na partida")
  Chess.make(s, last)
  equal(text, to_pgn(s, {{"White", "Ana"}}), "em fatias ou de uma vez, o mesmo texto")
  local again, tags, result = sliced(Chess.read_game(text))
  equal(again and again.key, s.key, "a mesma posição")
  equal(again and again.count, Chess.Longest, "todos os lances")
  equal(to_pgn(again, tags, result), text, "de volta igual")
  local moved = sliced(Chess.read_game(("{x} "):rep(2000) .. "1. e4 (" .. ("d4 "):rep(20000) .. ") *"))
  equal(moved and moved.count, 1, "comentários e variantes também contam como passo")
  local after = Chess.moves(s)[1]
  local longer = text:gsub("%S+\n$", "") .. Chess.write_move(s, after) .. " *"
  local game, why = from_pgn(longer)
  equal(game, false, "ler uma maior")
  equal(why, "PGN: a partida passa de 1000 meios lances", "o motivo ao ler")
  Chess.make(s, after)
  game, why = to_pgn(s)
  equal(game, false, "gravar uma maior")
  equal(why, "PGN: a partida passa de 1000 meios lances", "o motivo ao gravar")
end)

teste("vinte lances cabem no teto mesmo na posição com mais lances que se conhece", function()
  local s = position("R6R/3Q4/1Q4Q1/4Q3/2Q4Q/Q4Q2/pp1Q4/kBNN1KB1 w - - 0 1")
  local moves = Chess.moves(s)
  equal(#moves, 218, "lances")
  local spent = spent(function()
    for i = 1, 20 do Chess.make(s, Chess.read_move(s, Chess.write_move(s, moves[i * 10]))); Chess.unmake(s) end
  end)
  dizer(("escrever e ler vinte: %d mil instruções"):format(spent // 1000))
  equal(spent < 600000, true, "escrever e ler juntos, abaixo do teto de um milhão")
end)
