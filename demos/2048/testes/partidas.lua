-- SPDX-License-Identifier: MIT
-- Mil partidas inteiras, com lances sorteados. As contas daqui não usam as das regras: o que foi sorteado se anota no próprio sorteio.
local help = dofile("demos/2048/testes/apoio.lua")
local rules, draw, same = help.rules, help.rules.draw, help.same

-- Metade das partidas sorteia entre todos os lances; a outra prefere um canto, e vai bem mais longe.
local function choose(game, seed, number)
  local legal = rules.legal_moves(game)
  if number % 2 == 0 then
    for _, wanted in ipairs({"down", "left", "right"}) do
      for _, direction in ipairs(legal) do
        if direction == wanted then return direction, seed end
      end
    end
  end
  local pick
  pick, seed = draw(seed, #legal)
  return legal[pick], seed
end

local function play(number, look)
  local game, seed = rules.new_game(number), -number
  while not rules.is_over(game) do
    local direction
    direction, seed = choose(game, seed, number)
    local after, motion = assert(rules.slide(game, direction))
    if look then look(game, direction, after, motion) end
    game = after
  end
  return game
end

-- Pontos que as peças da mesa valem: uma peça de 2^k feita só de 2 rendeu (k - 1) * 2^k. Cada 4 sorteado rendeu 4 a menos.
local function worth(cells, fours)
  local sum = -4 * fours
  for _, value in ipairs(cells) do
    local times, left = -1, value
    while left > 1 do times, left = times + 1, left // 2 end
    if value > 0 then sum = sum + times * value end
  end
  return sum
end

help.run({
  {"em mil partidas, a soma e os pontos são sempre os devidos", function()
    local moves, biggest = 0, 0
    for number = 1, 1000 do
      local calls, drawn, fours = 0, 0, 0
      function rules.draw(seed, n)                             -- o primeiro sorteio de cada par é a casa; o segundo, o valor
        local got, after = draw(seed, n)
        calls = calls + 1
        if calls % 2 == 0 then
          drawn = drawn + (got == 10 and 4 or 2)
          fours = fours + (got == 10 and 1 or 0)
        end
        return got, after
      end
      local function check(game)
        local sum = 0
        for _, value in ipairs(game.cells) do sum, biggest = sum + value, math.max(biggest, value) end
        if sum ~= drawn then error("partida " .. number .. ": a mesa soma " .. sum .. ", e foram sorteados " .. drawn) end
        same(game.score, worth(game.cells, fours), "pontos da partida " .. number)
      end
      local game, seed = rules.new_game(number), -number
      check(game)
      while not rules.is_over(game) do
        local direction
        direction, seed = choose(game, seed, number)
        game = assert(rules.slide(game, direction))
        moves = moves + 1
        check(game)
      end
    end
    rules.draw = draw                                          -- os testes seguintes usam o das regras
    print("        " .. moves .. " lances; a maior peça foi " .. biggest)
  end},
  {"o sorteio das regras está de volta", function() assert(rules.draw == draw, "ficou o que anota") end},
  {"o movimento, refeito à mão, dá a mesma mesa; e a partida de antes não muda", function()
    for number = 1, 40 do
      play(number, function(game, direction, after, motion)
        local cells, pieces = {}, 0
        for cell = 1, 16 do cells[cell] = 0 end
        for _, move in ipairs(motion.moves) do
          assert(game.cells[move.from] == move.value, "a peça que andou não estava ali")
          cells[move.to] = cells[move.to] + move.value
          pieces = pieces + 1
        end
        for _, merge in ipairs(motion.merges) do assert(cells[merge.at] == merge.value, "juntou errado") end
        for cell = 1, 16 do pieces = pieces - (game.cells[cell] > 0 and 1 or 0) end
        assert(pieces == 0, "ficou peça sem movimento")
        assert(cells[motion.born.at] == 0, "nasceu em cima de outra")
        cells[motion.born.at] = motion.born.value
        same(cells, after.cells)
        local before = help.text(game)
        rules.slide(game, direction)
        rules.undo(after)
        same(help.text(game), before)
      end)
    end
  end},
  {"desfazer devolve tudo de antes, e refazer o lance sorteia a mesma peça", function()
    for number = 1, 40 do
      play(number, function(game, direction, after)
        local back = assert(rules.undo(after))
        same({back.cells, back.score, back.best, back.won, back.seed}, {game.cells, game.score, game.best, game.won, game.seed})
        local again = rules.slide(back, direction)
        same({again.cells, again.score, again.best, again.won, again.seed}, {after.cells, after.score, after.best, after.won, after.seed})
      end)
    end
  end},
  {"a partida gravada no meio continua igual, com o recorde", function()
    for number = 1, 20 do
      local game, seed = rules.new_game(number, 300), -number
      local loaded = game
      while not rules.is_over(game) do
        local direction
        direction, seed = choose(game, seed, number)
        loaded = load("return " .. help.text(loaded), "gravada", "t", {})()
        game, loaded = rules.slide(game, direction), rules.slide(loaded, direction)
        same(loaded, game)
      end
      same(loaded.best, math.max(300, game.score))
    end
  end},
  {"a mesma semente dá a mesma partida, aqui e em toda máquina", function()
    same(play(2048), play(2048))
    local game = play(2048)
    same({game.cells, game.score, game.seed}, {{2, 8, 4, 2, 32, 16, 8, 4, 2, 32, 16, 8, 8, 128, 32, 16}, 1296, 3402259283883810})
  end},
})
