-- SPDX-License-Identifier: MIT
-- As regras, uma a uma, nas duas variantes, e partidas inteiras com jogadas sorteadas.
local common = incluir("testes/apoio/comum.lua")
local rules, equal = common.rules, common.equal
local paulista, mineiro = common.variants[1], common.variants[2]

-- Uma mão montada: o jogador 1 abre. `hands` são quatro textos, como "4P 7C AE".
local function table_with(variant, hands, vira, score)
  local state = common.new(variant, 1)
  state.dealer, state.score, state.stage = 3, score or {0, 0}, "scored"
  assert(rules.next_hand(variant, state))
  for player, text in ipairs(hands or {}) do
    state.hands[player] = {}
    for card in text:gmatch("%S+") do table.insert(state.hands[player], card) end
  end
  state.vira = vira
  return state
end
local function act(variant, state, kind, card, place)
  assert(rules.apply(variant, state, {kind = kind, card = card, place = place}))
end
local function play(variant, state, cards) for card in cards:gmatch("%S+") do act(variant, state, "play", card) end end
local function can(variant, state, kind)
  for _, action in ipairs(rules.actions(variant, state)) do if action.kind == kind then return true end end
  return false
end

teste("baralho de 40 cartas, três para cada um, e a virada só onde existe", function()
  for _, variant in ipairs(common.variants) do
    local state, seen, many = common.new(variant, 5), {}, 0
    for _, hand in ipairs(state.hands) do
      equal(#hand, 3, "cartas na mão")
      for _, card in ipairs(hand) do assert(not seen[card], "carta repetida"); seen[card] = true end
    end
    assert(not state.vira or not seen[state.vira], "a virada está na mão de alguém")
    for _ in ipairs(rules.deck(variant)) do many = many + 1 end
    equal(many, 40, "baralho")
    equal(state.vira ~= nil, variant == paulista, "há virada")
  end
end)

teste("manilha do paulista é a carta depois da virada, e a do mineiro é fixa", function()
  local s = rules.strengths(paulista, "KO")
  assert(s["AP"] > s["AC"] and s["AC"] > s["AE"] and s["AE"] > s["AO"] and s["AO"] > s["3P"], "ordem das manilhas")
  assert(s["3P"] > s["2P"] and s["2P"] > s["KP"] and s["KP"] > s["JP"] and s["JP"] > s["QP"] and s["QP"] > s["7P"], "ordem das outras")
  equal(s["3P"], s["3O"], "naipe não desempata carta comum")
  s = rules.strengths(paulista, "3O")
  assert(s["4O"] > s["2P"], "depois do 3 vem o 4")
  s = rules.strengths(mineiro)
  assert(s["4P"] > s["7C"] and s["7C"] > s["AE"] and s["AE"] > s["7O"] and s["7O"] > s["3P"], "manilhas do mineiro")
  assert(s["4O"] < s["5O"] and s["7P"] < s["QO"] and s["AP"] < s["2O"], "as outras do mesmo valor são comuns")
end)

teste("quem ganha a mão, com todos os empates", function()
  for _, case in ipairs({
    {{1}, nil}, {{0}, nil}, {{1, 1}, 1}, {{2, 2}, 2}, {{1, 2}, nil}, {{1, 2, 2}, 2}, {{1, 2, 1}, 1},
    {{0, 1}, 1}, {{0, 2}, 2}, {{1, 0}, 1}, {{2, 0}, 2}, {{1, 2, 0}, 1}, {{2, 1, 0}, 2}, {{0, 0}, nil}, {{0, 0, 2}, 2},
  }) do equal(rules.hand_winner(case[1], 1, "first"), case[2], "vazas " .. table.concat(case[1], " ")) end
  equal(rules.hand_winner({0, 0, 0}, 2, "first"), 2, "três empates no paulista")
  equal(rules.hand_winner({0, 0, 0}, 2, "none"), 0, "três empates no mineiro")
end)

teste("três vazas empatadas: no paulista ganha quem abriu; no mineiro ninguém marca", function()
  for _, case in ipairs({{paulista, "2O", 1, 1}, {mineiro, nil, 0, 0}}) do
    local state = table_with(case[1], {"KP QP 6P", "KC QC 6C", "4O 4E 4C", "5O 5E 5C"}, case[2])
    play(case[1], state, "KP KC 4O 5O QP QC 4E 5E 6P 6C 4C 5C")
    equal(state.result.team, case[3], case[1].name .. ": dupla")
    equal(state.score[1], case[4], case[1].name .. ": pontos")
    equal(state.stage, "scored", "fim da mão")
  end
end)

teste("quem abre depois do empate muda com a variante, e parceiros não empatam entre si", function()
  local hands = {"5P QP 6P", "KC QC 6C", "KO 4E 4C", "5O 5E 5C"}
  for _, case in ipairs({{paulista, "2O", 1}, {mineiro, nil, 2}}) do
    local state = table_with(case[1], hands, case[2])
    play(case[1], state, "5P KC KO 5O")
    equal(state.tricks[1].winner, 0, "empate")
    equal(state.tricks[1].best, 2, "a maior carta do empate, a primeira")
    equal(state.turn, case[3], case[1].name .. ": quem abre")
  end
  local state = table_with(paulista, {"KP QP 6P", "5O QC 6C", "KO 4E 4C", "5C 5E 7C"}, "2O")
  play(paulista, state, "KP 5O KO 5C")
  equal(state.tricks[1].winner, 1, "iguais na mesma dupla")
  equal(state.tricks[1].best, 1, "a maior carta, a primeira das iguais")
  equal(state.turn, 1, "abre quem jogou primeiro")
end)

teste("trick.best é quem jogou a maior carta da vaza, o primeiro se há iguais", function()
  for _, variant in ipairs({paulista, mineiro}) do
    for seed = 1, 60 do
      local state = common.new(variant, seed)
      local random = common.random(seed)
      while state.stage == "play" or state.stage == "last" do
        local trick = state.tricks[#state.tricks]
        local list = rules.actions(variant, state)
        assert(rules.apply(variant, state, state.stage == "last" and {kind = "accept"} or list[random(#state.hands[state.turn])]))
        if trick.winner then
          local strength, best = rules.strengths(variant, state.vira), nil
          for _, play in ipairs(trick.plays) do if not best or strength[play.card] > strength[best.card] then best = play end end
          equal(trick.best, best.player, "quem jogou a maior")
          if trick.winner > 0 then equal(trick.winner, rules.team(trick.best), "a dupla dele ganhou") end
        end
      end
      coroutine.yield()
    end
  end
end)

teste("pedido, aumento e fuga, com os valores de cada variante", function()
  for _, case in ipairs({{paulista, {1, 3, 6, 9, 12}}, {mineiro, {2, 4, 8, 10, 12}}}) do
    local variant, values = case[1], case[2]
    for asks = 1, 4 do
      for _, answer in ipairs({"accept", "run"}) do
        local state = table_with(variant)
        act(variant, state, "raise")
        for _ = 2, asks do act(variant, state, "raise") end
        local asker = asks % 2 == 1 and 1 or 2
        equal(state.turn, 3 - asker, "quem responde")
        equal(can(variant, state, "raise"), asks < 4, "dá para aumentar")
        act(variant, state, answer)
        if answer == "run" then
          equal(state.result.team, asker, "quem ganha com a fuga")
          equal(state.score[asker], values[asks], "pontos da fuga do pedido " .. asks)
        else
          equal(state.worth, values[asks + 1], "valor do pedido " .. asks)
          equal(state.turn, 1, "a vez volta a quem pediu primeiro")
          equal(can(variant, state, "raise"), asks < 4 and asker == 2, "quem pediu por último não pede de novo")
        end
      end
    end
  end
end)

teste("a mão ganha vale o que foi aceito, e a partida acaba em 12", function()
  local state = table_with(paulista, {"4P QP 6P", "5O QC 6C", "KO 4E 4C", "5C 5E 7C"}, "3O", {10, 0})
  act(paulista, state, "raise")
  act(paulista, state, "accept")
  play(paulista, state, "4P 5O KO 5C QP QC 4C 5E")
  equal(state.score[1], 12, "placar sem passar do fim")
  equal(state.stage, "over", "fim")
  equal(#rules.actions(paulista, state), 0, "jogadas depois do fim")
  assert(not rules.next_hand(paulista, state), "não há mão seguinte")
end)

teste("mão de onze no paulista e de dez no mineiro: vê o parceiro, joga ou corre, e ninguém pede", function()
  for _, case in ipairs({{paulista, 11, 3, 1}, {mineiro, 10, 4, 2}}) do
    local variant, near, worth, run = table.unpack(case)
    for team = 1, 2 do
      local score = {0, 0}
      score[team] = near
      local state = table_with(variant, nil, variant == paulista and "KO" or nil, score)
      equal(state.stage, "last", "espera a decisão")
      equal(state.turn, team, "quem decide é da dupla que está perto")
      equal(#rules.view(variant, state, team).partner, 3, "vê o parceiro")
      equal(rules.view(variant, state, 3 - team).partner, nil, "o adversário não vê")
      act(variant, state, "accept")
      equal(state.worth, worth, "valor")
      equal(state.turn, 1, "quem abre")
      assert(not rules.apply(variant, state, {kind = "raise"}), "não se pede nesta mão")
      state = table_with(variant, nil, variant == paulista and "KO" or nil, score)
      act(variant, state, "run")
      equal(state.score[3 - team], run, "pontos de quem não correu")
    end
  end
  equal(table_with(paulista, nil, "KO", {10, 0}).stage, "play", "dez não é especial no paulista")
end)

teste("mão de ferro: ninguém vê as cartas, não se pede, e quem ganha fecha a partida", function()
  for _, case in ipairs({{paulista, 11, "3O"}, {mineiro, 10}}) do
    local variant = case[1]
    local state = table_with(variant, {"4P QP 6P", "5O QC 6C", "KO 4E 4C", "5C 5E 7E"}, case[3], {case[2], case[2]})
    equal(state.stage, "play", "ninguém decide nada")
    equal(rules.view(variant, state, 1).hand, nil, "nem a própria mão")
    assert(not can(variant, state, "raise"), "não se pede")
    for _ = 1, 8 do act(variant, state, "play", nil, 1) end
    equal(state.stage, "over", "fim")
    equal(state.score[1], 12, "placar")
  end
end)

teste("as sementes: a das cartas decide só as cartas, a da máquina não muda nenhuma, e iguais são recusadas", function()
  for _, variant in ipairs(common.variants) do
    local one, two, other = rules.new_game(variant, 7, 100), rules.new_game(variant, 7, 200), rules.new_game(variant, 8, 100)
    equal(common.text(one.hands), common.text(two.hands), "mãos com outra semente da máquina")
    equal(one.seed, two.seed, "semente das cartas")
    equal(one.machine_seed, other.machine_seed, "semente da máquina")
    assert(common.text(one.hands) ~= common.text(other.hands), "outra semente, as mesmas cartas")
    for _, pair in ipairs({{7, 7}, {7, 7 + (1 << 52)}, {7}, {7.0, 8}, {"7", 8}}) do
      assert(not pcall(rules.new_game, variant, pair[1], pair[2]), "semente ruim passou")
    end
    common.text(rules.new_game(variant, math.maxinteger, math.mininteger))          -- a semente grande também se grava
    for player = 1, 4 do
      local view = rules.view(variant, one, player)
      assert(view.seed == nil and view.machine_seed == nil, "a visão traz uma semente")
      for _, seed in ipairs({one.seed, one.machine_seed}) do
        assert(not common.text(view):find("=" .. seed .. "[,}]"), "a visão traz uma semente")
      end
    end
  end
  local times, seed, value = {}, 1, nil
  for _ = 1, 7000 do
    value, seed = rules.draw(seed, 7)
    times[value] = (times[value] or 0) + 1
  end
  equal(#times, 7, "faces")
  for _, count in ipairs(times) do assert(count > 850 and count < 1150, "sorteio torto: " .. count) end
end)

teste("quem dá as cartas roda a cada mão, e abre o seguinte", function()
  for _, variant in ipairs(common.variants) do
    local state = common.new(variant, 3)
    local dealer = state.dealer
    for hand = 1, 5 do
      equal(state.dealer, dealer, variant.name .. ": quem dá a mão " .. hand)
      equal(state.first, dealer % 4 + 1, "quem abre")
      equal(state.turn, state.first, "a vez")
      act(variant, state, "raise")
      act(variant, state, "run")
      assert(rules.next_hand(variant, state))
      dealer = dealer % 4 + 1
    end
  end
end)

teste("pedido recusado diz por quê", function()
  local function refused(state, wanted)
    local before = common.text(state)
    local done, why = rules.apply(paulista, state, {kind = "raise"})
    assert(not done, "aceitou o pedido")
    equal(why, wanted, "o motivo")
    equal(common.text(state), before, "a partida")
  end
  local state = table_with(paulista)
  act(paulista, state, "raise")
  act(paulista, state, "accept")
  refused(state, "quem pediu por último não pede de novo")
  state = table_with(paulista)
  for _ = 1, 4 do act(paulista, state, "raise") end
  refused(state, "já se pediu o máximo")
  act(paulista, state, "accept")
  refused(state, "já se pediu o máximo")
  refused(table_with(paulista, nil, "KO", {11, 0}), "nesta mão ninguém pede")
  refused(table_with(paulista, nil, "KO", {11, 11}), "nesta mão ninguém pede")
  state = table_with(paulista)
  act(paulista, state, "raise")
  act(paulista, state, "run")
  refused(state, "a mão já acabou")
end)

teste("jogada que não pode é recusada e não muda nada", function()
  local state = table_with(paulista)
  local before = common.text(state)
  for _, action in ipairs({{kind = "accept"}, {kind = "run"}, {kind = "play", card = "9P"}, {kind = "play", card = state.hands[2][1]},
                           {kind = "play"}, {kind = "play", place = 1}, {}}) do
    local done, why = rules.apply(paulista, state, action)
    assert(not done and why, "aceitou " .. tostring(action.kind))
  end
  for _, action in ipairs({false, 7, "raise", true, error, {"raise"}, {kind = "raise", card = "4P"}, {kind = 1}, {kind = {}}, {card = state.hands[1][1]},
                           {kind = "play", card = {state.hands[1][1]}}, {kind = "play", card = state.hands[1][1], place = 1}}) do
    local done, why = rules.apply(paulista, state, action)
    assert(not done and type(why) == "string", "jogada malfeita passou")
  end
  local done, why = rules.apply(paulista, state, nil)
  assert(not done and type(why) == "string", "jogada nenhuma passou")
  assert(not rules.next_hand(paulista, state), "mão seguinte no meio desta")
  equal(common.text(state), before, "a partida")
end)

-- Jogadas sorteadas, com a partida gravada em texto e lida de volta a cada jogada: tem de dar no mesmo.
teste("duas mil partidas sorteadas acabam, e a gravada continua igual", function()
  for seed = 1, 1000 do
    for _, variant in ipairs(common.variants) do
      local last
      for saved = 0, seed <= 50 and 1 or 0 do
        local random = common.random(seed + 5000)
        local state, moves = common.new(variant, seed), 0
        while state.stage ~= "over" do
          if state.stage == "scored" then rules.next_hand(variant, state) else
            local actions = rules.actions(variant, state)
            assert(rules.apply(variant, state, actions[random(#actions)]))
          end
          if saved == 1 then state = load("return " .. common.text(state))() end
          moves = moves + 1
          coroutine.yield()
          assert(moves < 5000, "não acaba")
        end
        equal(math.max(state.score[1], state.score[2]), 12, "placar do fim")
        assert(state.score[1] ~= state.score[2], "os dois ganharam")
        if saved == 1 then equal(common.text(state), last, "a partida gravada") end
        last = common.text(state)
      end
    end
  end
end)
