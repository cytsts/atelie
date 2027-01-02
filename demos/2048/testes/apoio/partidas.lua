-- SPDX-License-Identifier: MIT
-- Partidas inteiras, com lances sorteados. As contas daqui não usam as das regras: o que foi sorteado se anota no próprio sorteio.
local help = incluir("testes/apoio/comum.lua")
local rules, draw, same = help.rules, help.rules.draw, help.same
local games = {}

-- Metade das partidas sorteia entre todos os lances; a outra prefere um canto, e vai bem mais longe.
function games.choose(game, seed, number)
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

function games.play(number, look)
  local game, seed = rules.new_game(number), -number
  while not rules.is_over(game) do
    local direction
    direction, seed = games.choose(game, seed, number)
    local after, motion = assert(rules.slide(game, direction))
    if look then look(game, direction, after, motion) end
    game = after
    coroutine.yield()                                        -- o teto de instruções é por lance, como no jogo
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

-- Joga as primeiras `many` partidas e confere, a cada lance, a soma da mesa e os pontos.
function games.check_sums(many)
  local moves, biggest = 0, 0
  for number = 1, many do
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
      direction, seed = games.choose(game, seed, number)
      game = assert(rules.slide(game, direction))
      moves = moves + 1
      check(game)
      coroutine.yield()
    end
  end
  rules.draw = draw
  dizer(moves .. " lances; a maior peça foi " .. biggest)
end

-- O movimento, refeito à mão, dá a mesma mesa; e a partida de antes não muda.
function games.check_motion(many)
  for number = 1, many do
    games.play(number, function(game, direction, after, motion)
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
end

-- A partida gravada e aberta a cada lance continua igual, com o recorde.
function games.check_saved(many)
  for number = 1, many do
    local game, seed = rules.new_game(number, 300), -number
    local loaded = game
    while not rules.is_over(game) do
      local direction
      direction, seed = games.choose(game, seed, number)
      loaded = load("return " .. help.text(loaded), "gravada", "t", {})()
      game, loaded = rules.slide(game, direction), rules.slide(loaded, direction)
      same(loaded, game)
      coroutine.yield()
    end
    same(loaded.best, math.max(300, game.score))
  end
end

return games
