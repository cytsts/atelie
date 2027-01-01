-- SPDX-License-Identifier: MIT
-- Os testes que demoram: todas as mãos de cinco cartas, mil partidas e os três níveis da máquina um contra o outro.
local help = dofile("demos/poquer/testes/apoio.lua")
local hands = help.rules("hands")
local draw = help.rules("draw")
local game = help.rules("table", hands, draw)
local bot = help.rules("machine", hands, draw)
local tests = {}
local function test(name, work) tests[#tests + 1] = {name, work} end

test("as 2.598.960 mãos batem nas dez categorias", function()
  local count, seen, kinds, total = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, {}, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 0
  local five = {}
  for a = 0, 47 do five[1] = a for b = a + 1, 48 do five[2] = b for c = b + 1, 49 do five[3] = c
    for d = c + 1, 50 do five[4] = d for e = d + 1, 51 do
      five[5] = e
      local score = hands.score(five)
      local category = score >> 20
      count[category], total = count[category] + 1, total + 1
      if not seen[score] then seen[score], kinds[category] = true, kinds[category] + 1 end
    end end
  end end end
  help.same(total, 2598960, "mãos")
  help.same(count, {1302540, 1098240, 123552, 54912, 10200, 5108, 3744, 624, 36, 4}, "quantas de cada")
  -- Quantas mãos diferentes há em cada categoria, sem contar naipe: o desempate não junta nem separa demais.
  help.same(kinds, {1277, 2860, 858, 858, 10, 1277, 156, 156, 9, 1}, "valores diferentes de cada")
end)

test("em 50 mil sorteios de sete cartas, a conta direta é a melhor das 21 escolhas de cinco", function()
  local random = help.dice(7)
  for _ = 1, 50000 do
    local deck, seven = {}, {}
    for card = 0, 51 do deck[card + 1] = card end
    for i = 1, 7 do seven[i] = table.remove(deck, random(#deck)) end
    local _, best = hands.best(seven)
    if hands.score(seven) ~= best then error("difere em " .. help.write(seven)) end
  end
end)

test("em mil partidas até o fim, a soma das fichas nunca muda", function()
  local random, played = help.dice(2026), 0
  for _ = 1, 1000 do
    local players, chips, sum = 1 + random(9), {}, 0
    for i = 1, players do chips[i] = random(400); sum = sum + chips[i] end
    local t = game.new{players = players, chips = chips, small = 5, big = 10, seed = random(1 << 40), machine_seed = random(1 << 40)}
    local winner, hands_played = help.play(game, t, function() return help.any_move(game.moves(t), random) end, function()
      help.same(game.sum(t), sum, "soma")
      local pots, inside = 0, 0
      for _, pot in ipairs(game.pots(t)) do pots = pots + pot.chips end
      for _, seat in ipairs(t.seats) do
        inside = inside + seat.total
        assert(seat.chips >= 0 and seat.total >= 0, "ficha negativa")
      end
      help.same(pots, inside, "soma dos potes")
    end)
    help.same(t.seats[winner].chips, sum, "fichas de quem ganhou")
    played = played + hands_played
  end
  print("        " .. played .. " mãos")
end)

test("em cem partidas, cada nível faz pelo menos 60 pontos contra o de baixo", function()
  for level = 2, 3 do
    local points = 0
    for match = 1, 100 do
      local strong = match % 2 + 1
      local t = game.new{players = 2, chips = 1000, small = 10, big = 20, seed = 1000 * level + match, machine_seed = -(1000 * level + match)}
      local winner = help.play(game, t, function()
        return help.bot_move(game, bot, t, t.turn == strong and level or level - 1)
      end)
      if winner == strong then points = points + 1 end
    end
    print(("        nível %d contra o %d: %d pontos"):format(level, level - 1, points))
    assert(points >= 60, "poucos pontos")
  end
end)

help.run("longo", tests)
