-- SPDX-License-Identifier: MIT
-- Um teste para cada regra das damas brasileiras, com o artigo do regulamento da FMJD, e a partida que se desfaz, grava e joga de novo.
local draughts = load(arquivo("regras/rules.lua"), "=rules.lua")()

local function same(got, wanted, about)
  if got ~= wanted then error(about .. ": veio " .. tostring(got) .. ", e devia ser " .. tostring(wanted), 2) end
end
-- Os lances de uma posição, em ordem, num texto só.
local function moves(position)
  local list = {}
  for i, move in ipairs(draughts.moves(assert(draughts.new(position)))) do list[i] = draughts.text(move) end
  table.sort(list)
  return table.concat(list, " ")
end
local function play(game, ...)
  for _, text in ipairs{...} do
    local chosen
    for _, move in ipairs(draughts.moves(game)) do if draughts.text(move) == text then chosen = move end end
    if not chosen then error("não se pode jogar " .. text, 2) end
    draughts.play(game, chosen)
  end
  return game
end
local function outcome(game)
  local winner, why = draughts.outcome(game)
  return winner and winner .. " " .. why or "continua"
end
-- Passeia `plies` meios-lances sem repetir posição, sem deixar o que tomar e só com damas, e cobra que a partida acabe no último deles, pelo
-- motivo dado. Nos meios-lances de `men` quem anda é uma pedra. `allow`, se vier, diz se o lance serve.
local function lasts(position, plies, why, men, allow)
  local game = assert(draughts.new(position))
  local seen = {}
  local function walk(i)                                    -- volta atrás quando o passeio fica sem saída
    if i > plies then return true end
    same(outcome(game), "continua", position .. ", antes do meio-lance " .. i)
    for _, move in ipairs(draughts.moves(game)) do
      local man = math.abs(game.board[move.from]) == 1
      draughts.play(game, move)
      local key = table.concat(game.board, " ") .. game.turn
      if not seen[key] and man == (men and men[i] or false) and draughts.generate(game.board, game.turn).most == 0 and (not allow or allow(game, i)) then
        seen[key] = true
        if walk(i + 1) then return true end
      end
      draughts.undo(game)
    end
  end
  if not walk(1) then error(position .. ": não achou passeio de " .. plies .. " meios-lances") end
  same(outcome(game), why, position .. ", depois de " .. plies .. " meios-lances")
  draughts.undo(game)
  same(outcome(game), "continua", position .. ", desfeito o último")
end
-- A dama preta, sozinha, está na diagonal grande?
local function on_long(game)
  for at = 1, 32 do if game.board[at] == -2 then return (at - 1) // 4 == 2 * ((at - 1) % 4) + (at - 1) // 4 % 2 end end
end

local tests = {
  {"o começo: doze pedras de cada lado, e as brancas saem (2.2 e 3.3)", function()
    local game = draughts.new()
    local white, black = 0, 0
    for at = 1, 32 do white, black = white + (game.board[at] == 1 and 1 or 0), black + (game.board[at] == -1 and 1 or 0) end
    same(white .. " " .. black .. " " .. game.turn, "12 12 1", "pedras e vez")
    same(moves(), "a3-b4 c3-b4 c3-d4 e3-d4 e3-f4 g3-f4 g3-h4", "lances")
  end},
  {"a pedra anda uma casa, só para a frente (3.5)", function()
    same(moves("W:Wd4:Bh8"), "d4-c5 d4-e5", "branca")
    same(moves("B:Wa1:Bd4"), "d4-c3 d4-e3", "preta")
  end},
  {"a dama anda quanto quiser, para os quatro lados, até o que a tapa (3.8)", function()
    same(moves("W:WKd4,b2,f6:Bb8"), "b2-a3 b2-c3 d4-a7 d4-b6 d4-c3 d4-c5 d4-e3 d4-e5 d4-f2 d4-g1 f6-e7 f6-g7", "lances")
  end},
  {"tomar é obrigatório (4.2)", function()
    same(moves("W:Wc3,g3:Bd4"), "c3:e5", "tomada na frente")
  end},
  {"a pedra toma também para trás (4.1)", function()
    same(moves("W:Wc5:Bd4"), "c5:e3", "branca")
    same(moves("B:Wd4:Bc3"), "c3:e5", "preta")
  end},
  {"a tomada segue enquanto houver o que tomar (4.5)", function()
    same(moves("W:Wa1:Bb2,d4,d6"), "a1:c3:e5:c7", "três de uma vez")
  end},
  {"duas pedras encostadas não se tomam, nem as próprias (4.2 e 4.7)", function()
    same(moves("W:Wa1,c1:Bb2,c3"), "c1:a3", "a de trás protege a da frente")
    same(moves("W:Wa1,b2:Bh8"), "b2-a3 b2-c3", "a própria não se pula")
  end},
  {"a dama toma de longe e para onde quiser depois (4.3)", function()
    same(moves("W:WKa1:Bd4"), "a1:e5 a1:f6 a1:g7 a1:h8", "pouso à escolha")
  end},
  {"a dama vira de direção para tomar mais, e só para onde dá para seguir (4.6)", function()
    same(moves("W:WKa1:Bd4,d6"), "a1:e5:b8 a1:e5:c7", "só e5 serve de parada")
  end},
  {"lei da maioria: vale o lance que toma mais (5.1)", function()
    same(moves("W:Wc3,h4:Bd4,d6,g5"), "c3:e5:c7", "a tomada de uma só não vale")
    same(moves("W:Wc3,g3:Bd4,d6,f4"), "c3:e5:c7 g3:e5:c7", "entre duas de duas, escolhe-se")
  end},
  {"na lei da maioria, dama e pedra valem o mesmo (5.1)", function()
    same(moves("W:Wa3,g3:BKb4,f4,f6"), "g3:e5:g7", "duas pedras antes de uma dama")
    same(moves("W:WKh2,a3:Bb4,g3"), "a3:c5 h2:b8 h2:c7 h2:d6 h2:e5 h2:f4", "a dama não precisa tomar antes da pedra")
  end},
  {"a pedra tomada só sai no fim, e não se pula duas vezes (4.8 e 4.11)", function()
    -- Da casa c3, a pedra de d4, já tomada, ainda tapa o caminho até a de f6. Se saísse na hora, seriam cinco.
    same(moves("W:WKa1:Bb4,b6,d4,d6,f6"), "a1:e5:c7:a5:c3 a1:e5:c7:a5:d2 a1:e5:c7:a5:e1", "quatro")
  end},
  {"na volta, pode-se parar na casa de onde se saiu (4.8)", function()
    same(moves("W:Wc3:Bd4,d6,b6,b4"), "c3:a5:c7:e5:c3", "quatro em roda; os dois sentidos dão no mesmo, e contam como um lance")
  end},
  {"a pedra que para na última fileira vira dama (3.6)", function()
    local game = play(draughts.new("W:Wc7:Ba3"), "c7-d8")
    same(game.board[30], 2, "branca em d8")
    game = play(draughts.new("B:Wh6:Bc3,b2"), "b2-a1")
    same(game.board[1], -2, "preta em a1")
    game = play(draughts.new("W:Wb6:Bc7,a3"), "b6:d8")
    same(game.board[30], 2, "a que chega tomando, e não tem mais o que tomar")
  end},
  {"a pedra que passa pela última fileira tomando continua pedra (5.2)", function()
    local game = play(draughts.new("W:Wb6:Bc7,e7,h2"), "b6:d8:f6")
    same(game.board[23], 1, "parou em f6")
  end},
  {"na última fileira, a pedra não segue tomando como dama (5.3)", function()
    local game = draughts.new("W:Wb6:Bc7,f6,a3")
    same(moves("W:Wb6:Bc7,f6,a3"), "b6:d8", "para em d8")
    play(game, "b6:d8", "a3-b2")
    same(draughts.text(draughts.moves(game)[1]):sub(1, 3), "d8:", "já é dama no lance seguinte")
  end},
  {"quem fica sem peças perde (7.1.3)", function()
    same(outcome(play(draughts.new("W:Wc3:Bd4"), "c3:e5")), "1 no_pieces", "brancas ganham")
    same(outcome(play(draughts.new("B:Wc3:Bd4"), "d4:b2")), "-1 no_pieces", "pretas ganham")
  end},
  {"quem está trancado perde (7.1.2)", function()
    same(outcome(play(draughts.new("W:Wa1,f2,g3:Bh4"), "a1-b2")), "1 no_moves", "a pedra de h4 não anda nem toma")
  end},
  {"a mesma posição três vezes empata (8.2)", function()
    local game = draughts.new("W:WKa1,a3,c1,e1:BKb8,h6,f8,d8")
    play(game, "a1-b2", "b8-a7", "b2-a1", "a7-b8", "a1-b2", "b8-a7", "b2-a1")
    same(outcome(game), "continua", "duas vezes ainda não")
    play(game, "a7-b8")
    same(outcome(game), "0 repetition", "a do começo conta")
  end},
  {"três damas contra uma: 15 lances de cada lado, mesmo com pedra que anda no meio (8.3)", function()
    lasts("W:WKb8,Kd8,Kf8,a3:BKg1", 30, "0 three_kings", {[11] = true})
  end},
  {"só damas andando, sem tomada: 15 lances de cada lado (8.4)", function()
    lasts("W:WKb8,Kd8:BKg1,Kh2", 30, "0 kings_only")
  end},
  {"os dois com dama e nada muda: 30 lances de cada lado com 4 e 5 peças, 60 com 6 e 7 (8.5)", function()
    lasts("W:WKb8,a3:BKg1,h6", 60, "0 balance", {[21] = true, [42] = true})
    lasts("W:WKb8,a3,c1:BKg1,h6", 60, "0 balance", {[21] = true, [42] = true})
    lasts("W:WKb8,a3,a1:BKg1,h6,h8", 120, "0 balance", {[21] = true, [42] = true, [63] = true, [84] = true, [105] = true})
    lasts("W:WKb8,a3,a1,c1:BKg1,h6,h8", 120, "0 balance", {[21] = true, [42] = true, [63] = true, [84] = true, [105] = true})
  end},
  {"três peças contra uma dama na diagonal grande: 5 lances de cada lado, enquanto ela estiver lá (8.6)", function()
    lasts("W:WKb8,Kd8,Kf8:BKa1", 10, "0 long_diagonal", nil, on_long)
    lasts("W:WKb8,a3,h2:BKa1", 10, "0 long_diagonal", nil, on_long)
    lasts("W:WKb8,Kd8,Kf8:BKa1", 30, "0 three_kings", nil, function(game, i) return on_long(game) == (i < 8) end)
  end},
  {"duas damas, dama e pedra, ou uma dama, contra uma dama: 5 lances de cada lado (8.7)", function()
    lasts("W:WKb8,Kd8:BKg1", 10, "0 few_pieces")
    lasts("W:WKb8,a3:BKg1", 10, "0 few_pieces")
    lasts("B:WKb8:BKg1,h6", 10, "0 few_pieces")
    lasts("W:WKb8:BKg1", 10, "0 few_pieces")
  end},
  {"tomar na última hora ganha, e não empata", function()
    local game = draughts.new("W:WKa1:BKg1")
    game.alone = 8
    play(game, "a1-d4", "g1:c5")                            -- a dama preta toma a branca no décimo meio-lance, em que a conta acabaria
    same(outcome(game), "-1 no_pieces", "vitória")
  end},
  {"depois do empate, por repetição ou por contagem, nada mais se joga, e a gravada abre", function()
    for why, game in pairs{
      repetition = play(draughts.new("W:WKa1,a3,c1,e1:BKb8,h6,f8,d8"), "a1-b2", "b8-a7", "b2-a1", "a7-b8", "a1-b2", "b8-a7", "b2-a1", "a7-b8"),
      few_pieces = play(draughts.new("W:WKb8:BKg1"), "b8-c7", "g1-f2", "c7-b8", "f2-e1", "b8-c7", "e1-f2", "c7-d8", "f2-g1", "d8-e7", "g1-h2"),
    } do
      same(outcome(game), "0 " .. why, "o empate")
      local plies, done, reason = #game.log, draughts.play(game, draughts.moves(game)[1])
      same(done, false, why .. ": lance depois do empate")
      same(reason, "a partida já acabou", "o motivo")
      same(#game.log, plies, "lances guardados")
      same(outcome(assert(draughts.replay(draughts.record(game)))), "0 " .. why, "a gravada")
    end
  end},
  {"na tomada valem as peças, em qualquer ordem, e não faltam nem se repetem", function()
    local game = draughts.new("W:Wc3:Bd4,d6,b6,b4")
    local move = draughts.moves(game)[1]
    local a, b, c, d = table.unpack(move.taken)
    for _, taken in ipairs{{a, b, c}, {a, b, c, c}, {a, a, b, c}, {a, b, c, d, d}} do
      same(draughts.play(game, {from = move.from, to = move.to, taken = taken}), false, "peças que não são as tomadas")
    end
    same(draughts.play(game, {from = move.from, to = move.to, taken = {d, c, b, a}}), true, "a mesma tomada, pelo outro lado")
  end},
  {"tomar e virar dama recomeçam as contas; pedra que anda, só a de damas", function()
    local game = draughts.new("W:WKb8,Ke1,a3,c7:BKg1,h6,Kh2")
    play(game, "e1-d2", "h2-g3")
    same(game.kings_only .. " " .. game.balance, "2 2", "duas damas andaram")
    play(game, "a3-b4")
    same(game.kings_only .. " " .. game.balance, "0 3", "andou uma pedra")
    play(game, "g1-f2", "b8-a7", "g3:b8")
    same(game.kings_only .. " " .. game.balance, "0 0", "uma dama tomou")
    game = play(draughts.new("W:WKa1,c7:BKh4"), "a1-b2", "h4-g3", "c7-d8")
    same(game.kings_only .. " " .. game.balance .. " " .. game.alone, "0 0 3", "a pedra virou dama, e o final continua o mesmo")
  end},
  {"desfazer volta tudo, e a partida gravada joga de novo", function()
    local function flat(value)                              -- a partida em texto, com as chaves em ordem: é o que se grava
      if type(value) ~= "table" then return type(value) .. ":" .. tostring(value) end
      local parts = {}
      for name, inside in pairs(value) do parts[#parts + 1] = tostring(name) .. "=" .. flat(inside) end
      table.sort(parts)
      return "{" .. table.concat(parts, ";") .. "}"
    end
    for round = 1, 30 do
      local game, before = draughts.new(nil, round % 2 == 0 and -round or nil), {}  -- a semente de um número negativo é das maiores
      while not draughts.outcome(game) do
        before[#before + 1] = flat(game)
        local list = draughts.moves(game)
        draughts.play(game, list[math.random(#list)])
      end
      if flat(game):find("function") or flat(game):find("userdata") then error("a partida tem o que não se grava") end
      same(flat(assert(draughts.replay(draughts.record(game)))), flat(game), "jogada de novo")
      for i = #before, 1, -1 do
        draughts.undo(game)
        same(flat(game), before[i], "desfeito até o lance " .. i - 1)
      end
      same(draughts.undo(game), false, "nada mais a desfazer")
    end
  end},
  {"lance que não pode, malfeito ou nenhum é recusado, com o motivo, e não muda nada", function()
    for _, position in ipairs{"W:Wc3,g3:Bd4,b6", "W:Wa1,c1:Bh8"} do
      local game = draughts.new(position, 5)
      local function state() return table.concat(game.board, " ") .. " " .. game.turn .. " " .. #game.log .. " " .. game.machine_seed .. " " .. game.balance end
      local before, legal = state(), draughts.moves(game)[1]
      local wrong = {
        false, 7, "c3-d4", true, print, {}, {9, 13}, {from = legal.from}, {to = legal.to}, {from = "a1", to = "b2"}, {from = {}, to = {}}, {from = 0, to = 99},
        {from = legal.to, to = legal.from}, {from = legal.from, to = legal.to, taken = 7}, {from = legal.from, to = legal.to, taken = {}},
        {from = legal.from, to = legal.to, taken = {1}}, {from = legal.from, to = legal.to, taken = {"13"}},
      }
      if legal.taken then wrong[#wrong + 1] = {from = legal.from, to = legal.to} end
      for i = 1, #wrong + 1 do                              -- o último é nil
        local done, why = draughts.play(game, wrong[i])
        same(done, false, "lance errado " .. i)
        same(type(why), "string", "o motivo do " .. i)
        same(state(), before, "a partida depois do " .. i)
      end
      same(draughts.play(game, {from = legal.from + 0.0, to = legal.to, taken = legal.taken}), true, "o lance certo")
      same(math.type(game.log[1].move.from), "integer", "fica o lance das regras, e não a tabela que veio de fora")
    end
  end},
  {"posição e partida erradas são recusadas", function()
    for _, text in ipairs{"", "W:Wa2:Bb6", "W:Wa1:Ba1", "W:Wc3:Bc3", "W:Wb8:Ba3", "X:Wa1:Bb6"} do
      if draughts.new(text) then error("aceitou " .. text) end
    end
    for _, seed in ipairs{7.0, "7", false} do
      if draughts.new(nil, seed) then error("aceitou a semente " .. tostring(seed)) end
    end
    for _, list in ipairs{{"W:Wa1:Bh8"}, {"W:Wa1:Bh8", "a1-b2"}, {"W:Wa1:Bh8", "1.5"}} do
      if draughts.replay(list) then error("aceitou gravada sem a semente no lugar") end
    end
    same(draughts.new(7), nil, "posição que é um número")
    for _, list in ipairs{false, 7, {}, {false, ""}, {7, ""}, {{}, ""}} do
      local game, wrong = draughts.replay(list)
      same(game, false, "gravada sem a posição")
      same(type(wrong), "string", "o motivo")
    end
    local game, wrong = draughts.replay{"W:Wa1:Bh8", "", "a1-b2", "h8-e5"}
    same(game, false, "lance que não existe")
    same(wrong, "lance 2: não se pode jogar h8-e5", "o recado")
  end},
}
local failed = 0
for _, test in ipairs(tests) do
  local good, wrong = pcall(test[2])
  if not good then failed = failed + 1; dizer("FALHOU " .. test[1] .. ": " .. tostring(wrong)) end
end
if failed > 0 then error("testes das regras que falharam: " .. failed, 0) end
dizer("regras: " .. #tests .. " testes passaram")
fim()
