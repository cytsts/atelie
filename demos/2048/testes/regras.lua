-- SPDX-License-Identifier: MIT
-- Cada regra, com mesa escrita à mão.
local help = dofile("demos/2048/testes/apoio.lua")
local rules, draw, same = help.rules, help.draw, help.same

-- A mesa depois do lance, sem a peça sorteada.
local function slid(cells, direction)
  local after, motion = assert(rules.slide(help.at(cells), direction, draw))
  local seen = table.move(after.cells, 1, 16, 1, {})
  same(seen[motion.born.at], motion.born.value, "a peça sorteada não está onde o movimento diz")
  seen[motion.born.at] = 0
  return seen, motion, after
end

-- Uma fila só, deslizada para a esquerda.
local function lane(a, b, c, d)
  local seen = slid({a, b, c, d, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, "left")
  return table.move(seen, 1, 4, 1, {})
end

help.run({
  {"a partida nova tem duas peças, de 2 ou 4, e guarda o recorde", function()
    for seed = 1, 200 do
      local game, pieces = rules.new_game(seed, draw, 340), 0
      for _, value in ipairs(game.cells) do
        assert(value == 0 or value == 2 or value == 4)
        if value > 0 then pieces = pieces + 1 end
      end
      same({pieces, #game.cells, game.score, game.best, game.won, #game.past}, {2, 16, 0, 340, false, 0})
    end
    same(rules.new_game(1, draw).best, 0)
  end},
  {"as peças andam até encostar", function()
    same(lane(0, 0, 0, 2), {2, 0, 0, 0})
    same(lane(0, 2, 0, 4), {2, 4, 0, 0})
    same(lane(0, 2, 4, 8), {2, 4, 8, 0})
  end},
  {"iguais que se encontram juntam, uma vez só por lance", function()
    same(lane(2, 0, 0, 2), {4, 0, 0, 0})
    same(lane(2, 2, 2, 2), {4, 4, 0, 0})
    same(lane(2, 2, 2, 0), {4, 2, 0, 0}, "junta primeiro o par mais perto da parede")
    same(lane(4, 2, 2, 0), {4, 4, 0, 0}, "a que acabou de juntar não junta de novo")
    same(lane(2, 2, 4, 0), {4, 4, 0, 0}, "a que acabou de juntar não junta de novo")
    same(lane(2, 4, 2, 2), {2, 4, 4, 0})
  end},
  {"as quatro direções", function()
    local cells = {2, 0, 0, 2,  0, 4, 0, 0,  2, 0, 8, 0,  0, 4, 0, 2}
    same(slid(cells, "left"), {4, 0, 0, 0,  4, 0, 0, 0,  2, 8, 0, 0,  4, 2, 0, 0})
    same(slid(cells, "right"), {0, 0, 0, 4,  0, 0, 0, 4,  0, 0, 2, 8,  0, 0, 4, 2})
    same(slid(cells, "up"), {4, 8, 8, 4,  0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0})
    same(slid(cells, "down"), {0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0,  4, 8, 8, 4})
  end},
  {"o movimento diz de onde para onde, e o que juntou", function()
    local _, motion, after = slid({2, 0, 2, 4,  0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 8, 8}, "left")
    same(motion.moves, {
      {from = 1, to = 1, value = 2}, {from = 3, to = 1, value = 2}, {from = 4, to = 2, value = 4},
      {from = 15, to = 13, value = 8}, {from = 16, to = 13, value = 8},
    })
    same(motion.merges, {{at = 1, value = 4, from = {1, 3}}, {at = 13, value = 16, from = {15, 16}}})
    same({motion.points, motion.won, after.score, after.best}, {20, false, 20, 20})
  end},
  {"lance que não muda a mesa é recusado, e direção que não existe também", function()
    local game = help.at({2, 4, 0, 0,  8, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0})
    local before = help.text(game)
    same({rules.slide(game, "left", draw)}, {[2] = "nenhuma peça anda para esse lado"})
    same({rules.slide(game, "norte", draw)}, {[2] = "essa direção não existe"})
    same(rules.legal_moves(game), {"right", "down"})
    same(help.text(game), before)
  end},
  {"acaba quando a mesa enche e nada junta", function()
    local full = {2, 4, 2, 4,  4, 2, 4, 2,  2, 4, 2, 4,  4, 2, 4, 2}
    assert(rules.is_over(help.at(full)))
    full[16] = 4                                              -- igual à de cima e à da esquerda
    assert(not rules.is_over(help.at(full)), "mesa cheia com um par ainda não acabou")
  end},
  {"2048 ganha uma vez só, e a partida segue", function()
    local game = help.at({1024, 1024, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0,  512, 512, 0, 0})
    local after, motion = rules.slide(game, "left", draw)
    same({after.won, motion.won, after.score}, {true, true, 3072})
    after, motion = rules.slide(after, "right", draw)
    same({after.won, motion.won}, {true, false}, "o aviso não se repete")
    assert(not rules.is_over(after))
  end},
  {"o recorde só sobe, e só quando os pontos passam dele", function()
    local cells = {8, 8, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0}
    same(rules.slide(help.at(cells, 100, 500), "left", draw).best, 500)
    same(rules.slide(help.at(cells, 490, 500), "left", draw).best, 506)
  end},
  {"desfazer guarda os últimos lances, até o teto", function()
    same({rules.undo(rules.new_game(1, draw))}, {[2] = "não há lance para desfazer"})
    local game, seen = rules.new_game(3, draw), {}
    for _ = 1, rules.UNDO + 5 do
      seen[#seen + 1] = {game.cells, game.score, game.best, game.won, game.seed}
      game = rules.slide(game, rules.legal_moves(game)[1], draw)
    end
    for back = #seen, #seen - rules.UNDO + 1, -1 do
      game = assert(rules.undo(game))
      same({game.cells, game.score, game.best, game.won, game.seed}, seen[back])
    end
    assert(not rules.undo(game), "guardou mais do que o teto")
  end},
  {"a peça nova é 4 uma vez em dez, e cai em qualquer casa vazia", function()
    local fours, places = 0, {}
    local game = help.at({0, 2, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0})
    for seed = 1, 10000 do
      game.seed = seed
      local _, motion = rules.slide(game, "left", draw)
      if motion.born.value == 4 then fours = fours + 1 end
      places[motion.born.at] = (places[motion.born.at] or 0) + 1
    end
    assert(fours > 900 and fours < 1100, "saíram " .. fours .. " peças de 4 em dez mil")
    assert(not places[1], "nasceu em cima de outra peça")
    for cell = 2, 16 do assert((places[cell] or 0) > 500, "quase nunca nasce na casa " .. cell) end
  end},
})
