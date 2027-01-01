-- SPDX-License-Identifier: MIT
-- As regras e o placar, um teste para cada. Quem roda é run.lua.
tests = tests or {}
local function test(name, run) tests[#tests + 1] = {name = name, run = run} end
local function joined(list) return table.concat(list, " ") end
local function same(got, want, what) assert(got == want, what .. ": veio " .. tostring(got) .. ", e era " .. tostring(want)) end

local function after(moves, first)
  local game = rules.new_game(first)
  for _, cell in ipairs(moves) do game = assert(rules.play(game, cell)) end
  return game
end
-- Tudo o que um estado guarda, num texto só: serve para ver se dois são iguais.
local function text(game) return joined(game.cells) .. " | " .. game.turn .. " | " .. joined(game.moves) end

test("a partida começa vazia, com o xis ou com quem se pedir", function()
  same(text(rules.new_game()), "0 0 0 0 0 0 0 0 0 | 1 | ", "sem dizer quem")
  same(rules.new_game(2).turn, 2, "a bola começa")
end)

test("cada um joga uma vez, e a marca fica na casa escolhida", function()
  same(text(after({5, 1, 9})), "2 0 0 0 1 0 0 0 1 | 2 | 5 1 9", "três lances")
end)

test("jogar não mexe no estado de antes", function()
  local game = after({5})
  rules.play(game, 1)
  same(text(game), text(after({5})), "o de antes")
end)

test("casa ocupada ou que não existe é recusada, com o motivo", function()
  local game, why = rules.play(after({5}), 5)
  same(game, nil, "ocupada")
  same(why, "essa casa já está ocupada", "motivo")
  for _, cell in ipairs({0, 10, 1.5, "a"}) do
    game, why = rules.play(rules.new_game(), cell)
    same(game, nil, "casa " .. cell)
    same(why, "essa casa não existe", "motivo")
  end
end)

test("os lances possíveis são as casas vazias", function()
  same(joined(rules.legal_moves(rules.new_game())), "1 2 3 4 5 6 7 8 9", "no começo")
  same(joined(rules.legal_moves(after({5, 1, 9}))), "2 3 4 6 7 8", "depois de três")
end)

test("três em linha ganha, nas oito linhas, para os dois", function()
  for _, line in ipairs({{1, 2, 3}, {4, 5, 6}, {7, 8, 9}, {1, 4, 7}, {2, 5, 8}, {3, 6, 9}, {1, 5, 9}, {3, 5, 7}}) do
    for player = 1, 2 do
      local game = rules.new_game()
      for _, cell in ipairs(line) do game.cells[cell] = player end
      local result = assert(rules.result(game), "a linha " .. joined(line) .. " não ganhou")
      same(result.winner, player, "quem ganhou em " .. joined(line))
      same(joined(result.line), joined(line), "a linha")
    end
  end
end)

test("partida acabada não aceita mais lance", function()
  local game = after({1, 4, 2, 5, 3})
  same(#rules.legal_moves(game), 0, "lances")
  local more, why = rules.play(game, 9)
  same(more, nil, "mais um")
  same(why, "a partida já acabou", "motivo")
end)

test("tabuleiro cheio sem linha é velha", function()
  local moves = {1, 2, 3, 5, 4, 6, 8, 7}
  same(rules.result(after(moves)), nil, "com uma casa vazia")
  moves[9] = 9
  local result = rules.result(after(moves))
  same(result.winner, 0, "ninguém")
  same(result.line, nil, "sem linha")
end)

test("fechar linha na última casa é vitória, e não velha", function()
  same(rules.result(after({1, 2, 3, 4, 5, 6, 8, 7, 9})).winner, 1, "o xis")
end)

test("desfazer devolve cada estado de antes, até o começo", function()
  local game, past = rules.new_game(2), {}
  for _, cell in ipairs({1, 4, 2, 5, 3}) do
    past[#past + 1] = text(game)
    game = rules.play(game, cell)
  end
  for i = #past, 1, -1 do
    local now = text(game)
    local before = rules.undo(game)
    same(text(game), now, "desfazer não mexe no que recebeu")
    same(text(before), past[i], "o estado de antes do lance " .. i)
    game = before
  end
  local none, why = rules.undo(game)
  same(none, nil, "no começo")
  same(why, "não há lance para desfazer", "motivo")
end)

test("o placar soma vitória e velha, e quem começa se alterna", function()
  local zero = rules.new_score()
  local score = rules.add_result(zero, after({1, 4, 2, 5, 3}))
  same(joined(zero.wins) .. " " .. zero.draws .. " " .. zero.first, "0 0 0 1", "o de antes")
  same(joined(score.wins) .. " " .. score.draws .. " " .. score.first, "1 0 0 2", "o xis ganhou")
  score = rules.add_result(score, after({1, 4, 2, 5, 3}, 2))
  same(joined(score.wins) .. " " .. score.draws .. " " .. score.first, "1 1 0 1", "a bola ganhou")
  score = rules.add_result(score, after({1, 2, 3, 5, 4, 6, 8, 7, 9}))
  same(joined(score.wins) .. " " .. score.draws .. " " .. score.first, "1 1 1 2", "velha")
end)

test("partida que não acabou não entra no placar", function()
  local score, why = rules.add_result(rules.new_score(), after({5}))
  same(score, nil, "placar")
  same(why, "a partida ainda não acabou", "motivo")
end)

-- Números conhecidos do jogo: 5.478 posições e 255.168 partidas.
test("todas as partidas possíveis: o xis ganha 131.184, a bola 77.904, e 46.080 dão velha", function()
  local seen, positions = {}, 0
  local function count(game)
    local key = table.concat(game.cells)
    if seen[key] then return seen[key] end
    positions = positions + 1
    if positions % 200 == 0 then coroutine.yield() end
    local total = {[0] = 0, 0, 0}
    local result = rules.result(game)
    if result then total[result.winner] = 1 end
    for _, cell in ipairs(rules.legal_moves(game)) do
      local part = count(rules.play(game, cell))
      for who = 0, 2 do total[who] = total[who] + part[who] end
    end
    seen[key] = total
    return total
  end
  local total = count(rules.new_game())
  same(positions, 5478, "posições")
  same(total[1] .. " " .. total[2] .. " " .. total[0], "131184 77904 46080", "partidas")
end)
