-- SPDX-License-Identifier: MIT
-- Cada regra, com a mesa montada à mão.
local help = incluir("testes/apoio/comum.lua")
local rules, same = help.rules, help.same

-- Uma rodada pela metade: a mesa, as quatro mãos e quem joga.
local function table_with(mode, line, hands, turn)
  return {mode = mode, target = 6, round = 2, score = mode == "pairs" and {0, 0} or {0, 0, 0, 0}, starter = 1, turn = turn or 1, hands = hands, line = line, passed = {{}, {}, {}, {}}, passes = 0, phase = "playing", seed = 1, machine_seed = 2}
end

teste("dar: 28 pedras, sete para cada um, e o duplo seis sai na primeira rodada", function()
  same(#rules.tiles(), 28)
  local state = help.new("pairs", 1)
  for player = 1, 4 do same(#state.hands[player], 7) end
  same(rules.moves(state.hands[state.turn], state.line, state.round), {{tile = 66, side = "right"}}, "a primeira pedra é o duplo seis")
  assert(rules.play(state, {tile = 66, side = "right"}))
  same(state.line, {66})
  same(#rules.moves({10, 21}, {}, 2), 2, "nas outras rodadas sai qualquer pedra")
end)

teste("encaixar: a pedra vira sozinha, e a que não serve é recusada sem mudar nada", function()
  local state = table_with("single", {36}, {{31, 64, 20}, {51, 0}, {52, 11}, {22, 41}})
  same(rules.moves(state.hands[1], state.line, 2), {{tile = 31, side = "left"}, {tile = 64, side = "right"}})
  local before = help.text(state)
  for _, move in ipairs{{tile = 20, side = "left"}, {tile = 31, side = "right"}, {tile = 51, side = "left"}, {pass = true}, {}} do
    local done, why = rules.play(state, move)
    assert(done == false and type(why) == "string", "jogada errada passou: " .. help.text(move))
  end
  for _, move in ipairs{
    false, 31, "31", true, error, {31, "left"},
    {tile = "31", side = "left"}, {tile = 31}, {side = "left"}, {tile = 31, side = "left", pass = true}, {pass = 1},
  } do
    local done, why = rules.play(state, move)
    assert(done == false and type(why) == "string", "jogada malfeita passou")
  end
  local done, why = rules.play(state, nil)
  assert(done == false and type(why) == "string", "jogada nenhuma passou")
  same(help.text(state), before, "jogada recusada mudou o estado")
  assert(rules.play(state, {tile = 31, side = "left"}))
  same(state.line, {13, 36})
  same(state.turn, 2)
  assert(rules.play(state, {tile = 51, side = "left"}))
  same(state.line, {51, 13, 36})
  local float = table_with("single", {36}, {{64, 0}, {0}, {11}, {22}})
  assert(rules.play(float, {tile = 64.0, side = "right"}))
  same(float.line, {36, 64}, "vai para a mesa a pedra da mão, e não o número que veio de fora")
end)

teste("passar: fica anotado em que números, sem repetir", function()
  local state = table_with("single", {36}, {{0}, {63, 10}, {11, 22}, {44, 55}})
  assert(rules.play(state, {pass = true}))
  same(state.passed, {{3, 6}, {}, {}, {}})
  same(state.passes, 1)
  assert(rules.play(state, {tile = 63, side = "left"}))
  same(state.passes, 0, "quem joga zera a conta de passes seguidos")
  for _ = 1, 3 do assert(rules.play(state, {pass = true})) end
  same(state.passed, {{3, 6}, {}, {6}, {6}})
end)

teste("as quatro batidas, e o ponto de cada uma", function()
  for _, case in ipairs{
    {{36}, 31, "left", "simple", 1}, {{36}, 33, "left", "double", 2}, {{36}, 63, "right", "both", 3}, {{36, 63}, 33, "left", "cross", 4},
    {{36, 63}, 31, "right", "both", 3},
  } do
    local line, tile, side, kind, points = table.unpack(case)
    local state = table_with("pairs", line, {{11, 0}, {tile}, {55}, {44, 20}}, 2)
    assert(rules.play(state, {tile = tile, side = side}))
    same(state.result, {kind = kind, player = 2, side = 2, points = points, pips = {2, 0, 10, 10}}, "batida com " .. tile)
    same(state.score, {0, points})
    same(state.phase, "round_over")
    assert(rules.next_round(state))
    same({state.turn, state.round, state.phase}, {2, 3, "playing"}, "sai quem ganhou")
  end
end)

local function lock(mode, hands)
  local state = table_with(mode, {36, 63}, hands)
  for _ = 1, 4 do
    same(state.phase, "playing")
    assert(rules.play(state, {pass = true}))
  end
  return state
end

teste("trancar: ganha a menor soma, da mão ou da dupla; igual, ninguém", function()
  local hands = function() return {{10}, {20}, {55}, {21}} end
  same(lock("single", hands()).result, {kind = "blocked", player = 1, side = 1, points = 1, pips = {1, 2, 10, 3}})
  same(lock("pairs", hands()).result, {kind = "blocked", player = 2, side = 2, points = 1, pips = {1, 2, 10, 3}}, "na dupla vale a soma dos dois")
  local tied = lock("single", {{20}, {11}, {55}, {44}})
  same(tied.result, {kind = "tie", points = 0, pips = {2, 2, 10, 8}})
  same(tied.score, {0, 0, 0, 0})
  tied.starter = 3
  assert(rules.next_round(tied))
  same(tied.turn, 3, "no empate sai de novo quem tinha saído")
  same(lock("single", {{20}, {11}, {10}, {44}}).result.player, 3, "empate de quem não é o menor não conta")
  same(lock("pairs", {{20}, {55}, {11}, {44}}).result.player, 1, "na dupla, com mãos iguais, o primeiro na ordem da vez")
end)

teste("a partida acaba em seis pontos, e nada mais anda", function()
  local state = table_with("pairs", {36}, {{33}, {11}, {55}, {44}})
  state.score = {4, 5}
  assert(rules.play(state, {tile = 33, side = "left"}))
  same({state.phase, state.winner, state.score}, {"match_over", 1, {6, 5}})
  assert(not rules.next_round(state) and not rules.play(state, {pass = true}))
end)

teste("a visão é cópia e não traz a mão de ninguém mais", function()
  local state = help.new("pairs", 4)
  local before, view = help.text(state), rules.view(state, 2)
  same(view.hand, state.hands[2])
  same(view.counts, {7, 7, 7, 7})
  assert(view.hands == nil and view.seed == nil and view.machine_seed == nil)
  for _, seed in ipairs{state.seed, state.machine_seed} do
    assert(not help.text(view):find(tostring(seed), 1, true), "a visão traz uma semente")
  end
  view.hand[1], view.line[1], view.score[1], view.passed[1][1] = 99, 99, 99, 99
  same(help.text(state), before, "mexer na visão mexeu na partida")
end)

teste("as sementes: a das pedras decide só as pedras, e a da máquina não muda nenhuma; iguais ou que não são inteiros, são recusadas", function()
  local one, two, other = rules.new("pairs", 7, 100), rules.new("pairs", 7, 200), rules.new("pairs", 8, 100)
  same(one.hands, two.hands, "a semente da máquina mudou as pedras")
  same(one.seed, two.seed)
  same(one.machine_seed, other.machine_seed, "a semente das pedras mudou a da máquina")
  assert(help.text(one.hands) ~= help.text(other.hands), "outra semente, as mesmas pedras")
  for _, pair in ipairs{{7, 7}, {7, 7 + (1 << 52)}, {7}, {7.0, 8}, {"7", 8}} do
    assert(not pcall(rules.new, "pairs", pair[1], pair[2]), "semente ruim passou")
  end
  help.text(rules.new("pairs", math.maxinteger, math.mininteger))   -- a semente grande também se grava
  local seed, value, times = 1, nil, {}
  for _ = 1, 7000 do
    value, seed = rules.draw(seed, 7)
    times[value] = (times[value] or 0) + 1
  end
  same(#times, 7)
  for _, count in ipairs(times) do assert(count > 850 and count < 1150, "sorteio torto: " .. help.text(times)) end
end)

teste("um contra um: sete para cada um, e catorze no monte ou fora", function()
  for seed = 1, 40 do
    local state = help.new(seed % 2 == 0 and "duel" or "draw", seed)
    same({#state.hands, #state.hands[1], #state.hands[2], #state.stock, #state.score}, {2, 7, 7, 14, 2})
    same(rules.left_to_draw(state), state.mode == "draw" and 14 or 0)
    local double, most = -1, -1                             -- sai a maior carroça das duas mãos ou, sem nenhuma, a de mais pontos
    for _, hand in ipairs(state.hands) do
      for _, tile in ipairs(hand) do
        if tile // 10 == tile % 10 then double = math.max(double, tile) end
        most = math.max(most, tile // 10 + tile % 10)
      end
    end
    local moves = rules.moves(state.hands[state.turn], state.line, state.round)
    same(#moves, 1)
    local tile = moves[1].tile
    assert(double >= 0 and tile == double or double < 0 and tile // 10 + tile % 10 == most, "saiu com a pedra errada: " .. tile)
  end
end)

teste("comprar: só quem não tem pedra que sirva, uma por vez, até vir a que serve ou o monte acabar", function()
  local state = table_with("draw", {36}, {{20}, {51, 0}})
  state.score, state.stock = {0, 0}, {11, 64, 42}            -- sai do fim
  same(rules.moves(state.hands[1], state.line, 2, 3), {{draw = true}})
  assert(not rules.play(state, {pass = true}), "passou com pedra no monte")
  state.passed[1] = {4}
  assert(rules.play(state, {draw = true}))
  same({state.turn, state.hands[1], state.stock, state.passed[1]}, {1, {20, 42}, {11, 64}, {3, 6}}, "quem compra continua na vez")
  assert(rules.play(state, {draw = true}))
  assert(not rules.play(state, {draw = true}), "comprou com pedra que serve")
  assert(rules.play(state, {tile = 64, side = "right"}))
  same({state.turn, state.line, state.passes}, {2, {36, 64}, 0})
  assert(rules.play(state, {draw = true}))                   -- a última do monte, que não serve
  same(rules.moves(state.hands[2], state.line, 2, rules.left_to_draw(state)), {{pass = true}}, "sem monte, passa")
  assert(rules.play(state, {pass = true}))
  assert(rules.play(state, {tile = 42, side = "right"}))
  same(state.line, {36, 64, 42})
end)

teste("um contra um sem comprar: passa com pedra fora, e dois passes trancam", function()
  local state = table_with("duel", {36}, {{20}, {51, 0}})
  state.score, state.stock = {0, 0}, {64}
  assert(not rules.play(state, {draw = true}), "comprou num modo sem monte")
  assert(rules.play(state, {pass = true}))
  assert(rules.play(state, {pass = true}))
  same({state.phase, state.result.kind, state.result.side}, {"round_over", "blocked", 1})
end)
