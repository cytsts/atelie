-- SPDX-License-Identifier: MIT
-- A máquina que joga, nos três níveis. Quem roda é run.lua.
tests = tests or {}
local function test(name, run) tests[#tests + 1] = {name = name, run = run} end
local function joined(list) return table.concat(list, " ") end
local function same(got, want, what) assert(got == want, what .. ": veio " .. tostring(got) .. ", e era " .. tostring(want)) end
local levels = machine.levels

local function after(moves)
  local game = rules.new_game()
  for _, cell in ipairs(moves) do game = assert(rules.play(game, cell)) end
  return game
end
-- Um sorteio pequeno, só para os testes: a mesma semente dá a mesma sequência.
local function dice(seed)
  return function(n)
    seed = (seed * 1103515245 + 12345) & 0x7fffffff
    return (seed >> 8) % n + 1
  end
end

test("o fácil fecha a própria linha, e não vê a do outro", function()
  same(joined(machine.best_moves(after({1, 4, 2, 5}), levels.easy)), "3", "fechar")
  same(joined(machine.best_moves(after({1, 5, 2}), levels.easy)), "3 4 6 7 8 9", "o xis ameaça a casa 3")
end)

test("o médio fecha a própria linha antes de tapar, e tapa a do outro", function()
  same(joined(machine.best_moves(after({1, 4, 2, 5}), levels.medium)), "3", "fechar")
  same(joined(machine.best_moves(after({1, 5, 2}), levels.medium)), "3", "tapar")
end)

test("o difícil responde ao canto com o centro", function()
  same(joined(machine.best_moves(after({1}), levels.hard)), "5", "resposta")
end)

test("o difícil ganha logo quando pode, e adia a derrota que já é certa", function()
  same(joined(machine.best_moves(after({1, 2, 5, 3}), levels.hard)), "9", "fechar agora, e não depois")
  same(joined(machine.best_moves(after({1, 2, 5}), levels.hard)), "9", "tapar, mesmo perdido")
end)

test("a conta nunca passa do limite, e sem conta nenhuma todo lance serve", function()
  for _, budget in ipairs({0, 8, 9, 80, 81, 500, 6044, 6045}) do
    local _, count = machine.best_moves(rules.new_game(), budget)
    assert(count <= budget, "com limite " .. budget .. " fez " .. count)
    coroutine.yield()
  end
  same(#machine.best_moves(after({1, 5, 2}), 0), 6, "lances sem conta")
end)

test("o sorteio vem de fora e decide entre os melhores", function()
  local asked
  local game = after({1, 5, 2})
  same(machine.choose(game, levels.easy, function(n) asked = n return 2 end), 4, "o segundo da lista")
  same(asked, 6, "sorteou entre os seis")
  same(machine.choose(after({1, 4, 2, 5, 3}), levels.hard, dice(1)), nil, "partida acabada")
end)

-- Percorre tudo: do outro lado, todos os lances; do lado da máquina, todos os que ela pode sortear.
for side = 1, 2 do
  test("o difícil não perde em nenhuma partida possível, " .. (side == 1 and "começando" or "jogando depois"), function()
    local seen, ends = {}, {[0] = 0, 0, 0}
    local function walk(game)
      local key = table.concat(game.cells)
      if seen[key] then return end
      seen[key] = true
      local result = rules.result(game)
      if result then
        ends[result.winner] = ends[result.winner] + 1
        assert(result.winner ~= 3 - side, "perdeu com os lances " .. joined(game.moves))
        return
      end
      local moves = rules.legal_moves(game)
      if game.turn == side then
        moves = machine.best_moves(game, levels.hard)
        coroutine.yield()
      end
      assert(#moves > 0, "ficou sem lance")
      for _, cell in ipairs(moves) do walk(rules.play(game, cell)) end
    end
    walk(rules.new_game())
    assert(ends[side] > 0 and ends[0] > 0, "o passeio não chegou a vitórias e velhas")
  end)
end

-- Vitória vale um ponto, velha vale meio. São cem partidas, trocando de lado, como pede docs/demos.md.
for _, pair in ipairs({{"médio", "medium", "fácil", "easy"}, {"difícil", "hard", "médio", "medium"}}) do
  test("o " .. pair[1] .. " faz pelo menos 60 pontos em 100 contra o " .. pair[3], function()
    local draw, points = dice(2026), 0
    for round = 1, 100 do
      local strong = round % 2 + 1
      local game = rules.new_game()
      while not rules.result(game) do
        local level = game.turn == strong and pair[2] or pair[4]
        game = rules.play(game, machine.choose(game, levels[level], draw))
        coroutine.yield()
      end
      local winner = rules.result(game).winner
      points = points + (winner == strong and 1 or winner == 0 and 0.5 or 0)
    end
    assert(points >= 60, "fez " .. points)
  end)
end
