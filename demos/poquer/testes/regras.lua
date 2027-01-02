-- SPDX-License-Identifier: MIT
-- Cada regra da mesa, a conta das mãos e a mão escondida.
local help = incluir("testes/apoio/comum.lua")
local hands, draw, game, bot = help.rules()
local same = help.same

-- Uma mão já começada, com as cartas que o teste quer: `holes`, uma por lugar, e `board`, na ordem em que as cinco se abrem.
-- O botão fica em `button`. O baralho embaralhado é trocado por estas cartas, e as jogadas valem dali em diante.
local function deal(chips, button, holes, board)
  local t = game.new{players = #chips, chips = chips, small = 5, big = 10, seed = 1, machine_seed = -1}
  t.button = (button - 2) % #chips + 1
  game.start(t)
  same(t.button, button, "botão")
  for at, seat in ipairs(t.seats) do seat.hole = holes[at] and hands.read(holes[at]) or seat.hole end
  local five = hands.read(board)
  t.deck = {}
  for i = 1, 5 do t.deck[i] = five[6 - i] end
  return t
end

local function go(t, moves)                                 -- "call raise:40 fold"
  for word in moves:gmatch("%S+") do
    local move, amount = word:match("([%a_]+):?(%d*)")
    local done, why = game.act(t, move, math.tointeger(tonumber(amount)))
    if not done then error(word .. ": " .. why, 2) end
  end
end

local function chips(t)
  local list = {}
  for i, seat in ipairs(t.seats) do list[i] = seat.chips end
  return list
end

teste("as dez categorias, com a sequência que começa no ás", function()
  local list = {"Ae Ko 9c 7p 2e", "Ae Ao 9c 7p 2e", "Ae Ao 9c 9p 2e", "Ae Ao Ac 7p 2e", "Ae 2o 3c 4p 5e", "Ae Ke 9e 7e 2e", "Ae Ao Ac 7p 7e",
    "Ae Ao Ac Ap 2e", "Ae 2e 3e 4e 5e", "Ae Ke Qe Je 10e"}
  for category, text in ipairs(list) do same(hands.category(hands.score(hands.read(text))), category, text) end
  same(hands.category(hands.score(hands.read("Qe Ko Ac 2p 3e"))), 1, "a sequência não dá a volta no ás")
end)

teste("o desempate vai até a última carta que conta", function()
  local function order(high, low)
    assert(hands.score(hands.read(high)) > hands.score(hands.read(low)), high .. " ganha de " .. low)
  end
  order("2e 3e 4e 5e 6o", "Ae 2o 3c 4p 5e")
  order("Ae Ko 9c 7p 3e", "Ac Kp 9e 7o 2c")
  order("9e 9o Ac 7p 3e", "9c 9p Ae 7o 2c")
  order("9e 9o 3c 3p Ae", "9c 9p 3e 3o Kc")
  order("3e 3o 3c 2p 2e", "2c 2o 2p Ae Ao")
  order("Ae Je 9e 7e 3e", "Ac Jc 9c 7c 2c")
  same(hands.score(hands.read("Ae Ke 9o 7c 2p")), hands.score(hands.read("Ac Ko 9e 7p 2o")), "naipe não desempata")
end)

teste("a melhor de sete cartas", function()
  local function seven(text, wanted)
    local cards = hands.read(text)
    local five, score = hands.best(cards)
    same(hands.score(cards), score, text)
    same(hands.score(hands.read(wanted)), score, text)
    same(#five, 5, "cartas escolhidas")
  end
  seven("Ae Ao Ac Kp Ko Kc 2e", "Ae Ao Ac Kp Ko")           -- duas trincas: a menor serve de par
  seven("Ae Ao Kc Kp Qo Qc Je", "Ae Ao Kc Kp Qo")           -- três pares: o terceiro só serve de carta alta
  seven("Ae Ao Kc Kp 3o 3c Qe", "Ae Ao Kc Kp Qe")
  seven("2e 3e 4e 5e 6e Ae 7o", "2e 3e 4e 5e 6e")           -- a sequência do naipe vale mais que o naipe com o ás
  seven("9e 10e Je Qe Ko Ac 2e", "Qe Je 10e 9e 2e")         -- naipe ganha de sequência
  seven("2e 3o 4c 5p 6e 7o 8c", "4c 5p 6e 7o 8c")
  seven("9e 9o 9c 9p Ko Kc Ae", "9e 9o 9c 9p Ae")
  local random = help.dice(3)
  for i = 1, 500 do
    if i % 50 == 0 then coroutine.yield() end
    local cards, used = {}, {}
    while #cards < 7 do
      local card = random(52) - 1
      if not used[card] then used[card], cards[#cards + 1] = true, card end
    end
    local _, score = hands.best(cards)
    same(hands.score(cards), score, help.write(cards))
  end
end)

teste("as cegas e a vez, com três e com dois", function()
  local t = deal({100, 100, 100}, 1, {}, "2e 3e 4e 5e 7o")
  same({t.seats[1].bet, t.seats[2].bet, t.seats[3].bet, t.turn}, {0, 5, 10, 1}, "três")
  go(t, "call call")
  same(t.turn, 3, "a cega grande ainda fala")
  same(game.moves(t).check, true, "e pode passar")
  go(t, "check")
  same({t.street, t.turn, #t.board}, {"flop", 2, 3}, "na mesa, fala primeiro quem está à esquerda do botão")
  t = deal({100, 100}, 1, {}, "2e 3e 4e 5e 7o")
  same({t.seats[1].bet, t.seats[2].bet, t.turn}, {5, 10, 1}, "de dois, o botão é a cega pequena e fala primeiro")
  go(t, "call check")
  same(t.turn, 2, "e por último na mesa")
  go(t, "check check check check")
  same({t.street, #t.board, t.turn}, {"river", 5, 2}, "até o rio")
end)

teste("o botão anda, pula quem saiu, e ninguém paga a cega grande duas vezes seguidas", function()
  local t = game.new{players = 4, chips = 100, small = 5, big = 10, seed = 4, machine_seed = -4}
  local function hand()
    game.start(t)
    local big = t.big_seat
    while t.turn > 0 do go(t, game.moves(t).check and "check" or "fold") end
    return {t.button, big}
  end
  same(hand(), {1, 3}, "primeira")
  same(hand(), {2, 4}, "segunda")
  t.seats[3].chips = 0
  same(hand(), {4, 2}, "o 3 saiu")
  t.seats[4].chips = 0
  same(hand(), {2, 1}, "sobraram dois: seria de novo a vez do 2 na cega grande")
  same(hand(), {1, 2}, "depois, alternam")
end)

teste("o que pode e o que não pode em cada vez", function()
  local t = deal({100, 100, 100}, 1, {}, "2e 3e 4e 5e 7o")
  local before = help.write(t)
  for _, move in ipairs{"check", "raise:19", "raise:101", "raise", "pular"} do
    local name, amount = move:match("(%a+):?(%d*)")
    local done, why = game.act(t, name, math.tointeger(tonumber(amount)))
    assert(not done and why, move .. " devia ser recusada")
    same(help.write(t), before, "a mesa depois de recusar " .. move)
  end
  same(game.act(t, "raise", 20.5), nil, "ficha quebrada")
  same(game.moves(t), {fold = true, check = false, call = 10, raise = {from = 20, to = 100}}, "na vez")
  go(t, "raise:30")
  same(game.moves(t).raise, {from = 50, to = 100}, "o aumento seguinte é pelo menos igual ao de antes")
  go(t, "fold fold")
  same(t.street, "over", "todos desistiram")
  same(t.result.shown, false, "ninguém mostra as cartas")
  same(chips(t), {115, 95, 90}, "fichas")
  same(game.act(t, "check"), nil, "depois do fim não há jogada")
end)

teste("apostar tudo por menos que um aumento inteiro não deixa aumentar de novo", function()
  local t = deal({130, 500, 500, 500}, 4, {}, "2e 3e 4e 5e 7o")
  go(t, "raise:100 call all_in fold")                       -- o 1 só chega a 130: faltava ir a 190
  same({t.turn, t.price}, {3, 130}, "volta a quem apostou")
  same(game.moves(t), {fold = true, check = false, call = 30}, "que só paga ou desiste")
  same(game.act(t, "all_in"), nil, "nem com tudo")
  t = deal({130, 195, 500, 500}, 4, {}, "2e 3e 4e 5e 7o")
  go(t, "raise:100 fold all_in all_in")                     -- 130 e depois 195: juntos passam de um aumento inteiro de 90
  same(game.moves(t).raise, nil, "sem rival com fichas não há o que aumentar")
  t = deal({130, 195, 500, 500}, 4, {}, "2e 3e 4e 5e 7o")
  go(t, "raise:100 call all_in all_in")
  same(game.moves(t).raise, {from = 285, to = 500}, "a soma dos dois reabre")
end)

teste("o pote dividido, com a ficha que sobra", function()
  -- A mesa é a melhor mão de todos: os três que ficaram dividem.
  local t = deal({100, 100, 100, 100}, 1, {"2e 3o", "2c 3p", "2o 3c", "2p 3e"}, "Ae Ko Qc Jp 10e")
  go(t, "call call fold check")                             -- 10 de três e 5 da cega pequena: 35
  go(t, "check check check check check check check check check")
  same(t.result.pots, {{chips = 35, seats = {1, 3, 4}, winners = {3, 4, 1}, category = 5}}, "pote")
  same(chips(t), {101, 95, 102, 102}, "as duas que sobram vão aos primeiros à esquerda do botão")
  t = deal({100, 100, 100}, 1, {"Ae 4o", "Ac 4p", "Ko Qc"}, "Ap 9o 9c 5p 2e")
  go(t, "call call check check check check check check check check check check")
  same(t.result.pots[1].winners, {2, 1}, "dois empatam, e o terceiro perde")
  same(chips(t), {105, 105, 90}, "meio a meio")
end)

teste("os potes laterais, e o que ninguém cobriu volta", function()
  local t = deal({50, 200, 120, 300}, 4, {"Ae Ao", "Qe Qo", "Ke Ko", "2c 7p"}, "3e 4o 9c Jp 6e")
  go(t, "all_in all_in all_in all_in")                      -- o 3 fala primeiro: 120, 300, 50, 200
  same(t.result.back, {seat = 4, chips = 100}, "volta")
  local pots = t.result.pots
  same({pots[1].chips, pots[2].chips, pots[3].chips, #pots}, {200, 210, 160, 3}, "potes")
  same({pots[1].winners, pots[2].winners, pots[3].winners}, {{1}, {3}, {2}}, "quem leva")
  same(pots[2].seats, {2, 3, 4}, "quem disputa o segundo")
  same(chips(t), {200, 160, 210, 100}, "fichas")
  same(#t.board, 5, "a mesa se abre até o fim")
end)

teste("quem desiste deixa as fichas no pote e não leva nada", function()
  local t = deal({50, 200, 200}, 1, {"Ae Ao", "Ke Ko", "Qe Qo"}, "3e 4o 9c Jp 6e")
  go(t, "all_in call call raise:60 raise:120 fold")
  same(t.result.back, {seat = 3, chips = 60}, "a parte que o 2 não cobriu")
  same({t.result.pots[1].chips, t.result.pots[2].chips}, {150, 120}, "potes")
  same(chips(t), {150, 90, 210}, "fichas")
end)

teste("a cega que não cabe nas fichas", function()
  local t = deal({100, 3}, 1, {}, "3e 4o 9c Jp 6e")
  same({t.street, t.result.back, t.result.pots[1].chips}, {"over", {seat = 1, chips = 2}, 6}, "já está coberta: não há o que falar")
  t = deal({100, 100, 3}, 1, {"Ae Ao", "Ke Ko", "2c 7p"}, "3e 4o 9c Jp 6e")
  same(game.moves(t).call, 10, "com mais gente, o preço é a cega inteira")
end)

teste("em 30 partidas, as fichas somam sempre o mesmo", function()
  local random = help.dice(30)
  for _ = 1, 30 do
    local players = 1 + random(9)
    local t = game.new{players = players, chips = 200, small = 5, big = 10, seed = random(1 << 40), machine_seed = random(1 << 40)}
    help.play(game, t, function() return help.any_move(game.moves(t), random) end, function()
      same(game.sum(t), 200 * players, "soma")
    end)
  end
end)

-- Os geradores não podem guardar nada fora da mesa. Por isso a partida parada joga fora as regras e o sorteio, e abre tudo de novo.
teste("gravada em qualquer ponto e aberta do zero, a partida segue igual até haver vencedor", function()
  local function run(seed, stops)                           -- stops(n): grava e fecha antes da jogada n?
    local hands, draw, game, bot, t, n
    local function open(saved)
      hands, draw, game, bot = help.rules()
      t = saved and help.read(saved)
    end
    open()
    t, n = game.new{players = 3, chips = 300, small = 10, big = 20, seed = seed, machine_seed = -seed}, 0
    local story, used = {}, {}
    while not game.winner(t) do
      if stops(n) then open(help.write(t)) end              -- também entre uma mão e outra
      game.start(t)
      while t.turn > 0 do
        n = n + 1
        if stops(n) then open(help.write(t)) end
        used[t.turn] = true
        assert(game.act(t, help.bot_move(game, bot, t, t.turn)))  -- o lugar diz o nível: os três jogam
        story[#story + 1] = help.write(t)
        coroutine.yield()
      end
    end
    same(used, {true, true, true}, "níveis que jogaram")
    return story
  end
  for seed = 1, 4 do
    local whole = run(seed, function() return false end)
    assert(#whole > 20, "partida curta demais: " .. #whole)
    for name, stops in pairs{["uma vez"] = function(n) return n == 7 end, sempre = function() return true end} do
      local stopped = run(seed, stops)
      for i = 1, math.max(#whole, #stopped) do
        if whole[i] ~= stopped[i] then error(("parada %s, com a semente %d, difere na jogada %d de %d"):format(name, seed, i, #whole)) end
      end
    end
  end
end)

teste("a mesma semente dá as mesmas cartas, faça a máquina o que fizer", function()
  local function decks(change)
    local t, list = game.new{players = 3, chips = 1000, small = 5, big = 10, seed = 12, machine_seed = -12}, {}
    if change then t.machine_seed = t.machine_seed + 1 end
    for hand = 1, 10 do
      game.start(t)
      list[hand] = help.write{t.deck, t.seats[1].hole, t.seats[2].hole, t.seats[3].hole}
      if change then help.bot_move(game, bot, t, 3) end     -- pensa, e a mesa não usa
      coroutine.yield()
      while t.turn > 0 do go(t, "fold") end
    end
    return list
  end
  local list = decks(false)
  same(decks(true), list, "cartas de dez mãos")
  assert(list[1] ~= list[2], "duas mãos com as mesmas cartas")
end)

teste("uma semente não sai da outra, e as duas vêm de fora", function()
  local seen = {}
  for seed = 1, 500 do                                      -- com a mesma semente da máquina, qualquer baralho
    if seed % 20 == 0 then coroutine.yield() end
    local t = game.new{players = 2, chips = 100, small = 5, big = 10, seed = seed, machine_seed = 77777}
    game.start(t)
    same(t.machine_seed, 77777, "a da máquina, depois de dar as cartas")
    local deck = help.write{t.deck, t.seats[1].hole, t.seats[2].hole}
    assert(not seen[deck], "duas sementes, o mesmo baralho")
    seen[deck] = true
  end
  for _, wrong in ipairs{{1}, {1, 1}, {1, 1 + (1 << 52)}, {1, 2.5}, {"1", 2}} do
    local good = pcall(game.new, {players = 2, chips = 100, small = 5, big = 10, seed = wrong[1], machine_seed = wrong[2]})
    assert(not good, "sementes que deviam ser recusadas: " .. tostring(wrong[1]) .. " e " .. tostring(wrong[2]))
  end
end)

teste("o sorteio responde sempre igual, e vai de 1 a n por igual", function()
  local seed, got, count = 2027, {}, {0, 0, 0, 0, 0, 0}
  for i = 1, 3 do got[i], seed = draw(seed, 1000000) end
  same({got, seed}, {{735357, 679770, 663499}, 1808887718050858}, "respostas do mesmo sorteio no dominó")
  for i = 1, 60000 do
    if i % 5000 == 0 then coroutine.yield() end
    local side
    side, seed = draw(seed, 6)
    count[side] = count[side] + 1
  end
  for side = 1, 6 do assert(math.abs(count[side] - 10000) < 400, "o " .. side .. " saiu " .. count[side]) end
end)

teste("a visão não traz carta escondida, e mexer nela não muda a mesa", function()
  local t = deal({100, 100, 100}, 1, {"Ae Ao", "Ke Ko", "2c 7p"}, "3e 4o 9c Jp 6e")
  local view = game.view(t, 1)
  same(view.seats[1].hole, hands.read("Ae Ao"), "as dele")
  same({view.seats[2].hole, view.seats[3].hole, view.deck == nil}, {{}, {}, true}, "as dos outros e o baralho")
  same({view.seed == nil, view.machine_seed == nil}, {true, true}, "os dois sorteios")
  same(game.view(t, 2).moves, nil, "só quem está na vez recebe as jogadas")
  local before = help.write(t)
  view.seats[1].chips, view.seats[1].hole[1], view.moves.raise.to = 9999, 0, 9999
  view.board[1] = 5
  same(help.write(t), before, "a mesa")
  go(t, "fold call check check check check check check check")
  view = game.view(t, 1)
  same({view.seats[1].hole, view.seats[2].hole, view.seats[3].hole}, {hands.read("Ae Ao"), hands.read("Ke Ko"), hands.read("2c 7p")},
    "no fim, quem ficou mostra")
  same(game.view(t, 2).seats[1].hole, {}, "quem desistiu não mostra")
end)

-- A prova da mão escondida: as mesmas apostas e a mesma semente, com todas as cartas que a máquina não vê trocadas de lugar.
teste("trocar as cartas que a máquina não vê não muda a decisão dela", function()
  local random, looked, swapped = help.dice(11), 0, 0
  for match = 1, 12 do
    local t = game.new{players = 2 + match % 3, chips = 400, small = 5, big = 10, seed = match, machine_seed = -match}
    for _ = 1, 4 do
      if game.winner(t) then break end
      game.start(t)
      while t.turn > 0 do
        local me, other, hidden = t.turn, help.read(help.write(t)), {}
        for at, seat in ipairs(other.seats) do
          if at ~= me then for i, card in ipairs(seat.hole) do hidden[#hidden + 1] = {seat.hole, i, card} end end
        end
        for i, card in ipairs(other.deck) do hidden[#hidden + 1] = {other.deck, i, card} end
        for i = #hidden, 2, -1 do
          local j = random(i)
          hidden[i][3], hidden[j][3] = hidden[j][3], hidden[i][3]
        end
        for _, one in ipairs(hidden) do one[1][one[2]] = one[3] end
        if help.write(other) ~= help.write(t) then swapped = swapped + 1 end
        local seed = random(1 << 30)
        for level = 1, 3 do
          coroutine.yield()
          local move, amount, after = bot.decide(game.view(t, me), level, seed, 30)
          local other_move, other_amount, other_after = bot.decide(game.view(other, me), level, seed, 30)
          same({other_move, other_amount or 0, other_after}, {move, amount or 0, after}, "decisão do nível " .. level)
        end
        looked = looked + 1
        game.act(t, help.any_move(game.moves(t), random))
      end
    end
  end
  assert(looked > 100 and swapped == looked, "poucas decisões olhadas: " .. looked)
end)

teste("a chance estimada chega perto da conhecida", function()
  local t = deal({1000, 1000}, 1, {"Ae Ao", "2c 7p"}, "3e 4o 9c Jp 6e")
  local chance, seed = 0, 5
  for _ = 1, 20 do                                          -- quatro mil contas, em partes que cabem numa chamada
    local part, rivals
    part, rivals, seed = bot.chance(game.view(t, 1), 200, seed)
    chance = chance + part / 20
    coroutine.yield()
  end
  assert(math.abs(chance - 0.852) < 0.02, "par de ases contra uma mão qualquer ganha 85,2%, e deu " .. chance)
  t = deal({1000, 1000}, 1, {"Ae Ke", "2c 7p"}, "Qe Je 10e 2o 3c")
  go(t, "call check")
  same(bot.chance(game.view(t, 1), 50, 5), 1.0, "sequência real na mesa não perde")
  go(t, "raise:50 fold")
  same({bot.chance(game.view(t, 2), 50, 5)}, {1, 0, 5}, "sem rival na mão, o pote já é dele")
end)

-- O motor dá um milhão de instruções por chamada. Aqui ver, decidir e jogar são uma chamada só, e sobram duzentas mil para o resto.
teste("a vez mais cara do nível 3 cabe no teto de um script, em toda rodada de aposta", function()
  local most, all = {preflop = 0, flop = 0, turn = 0, river = 0}, 0
  for _, players in ipairs{2, 3, 4, 6, 10} do
    for seed = 1, 8 do
      local t, street = game.new{players = players, chips = 100000, small = 5, big = 10, seed = seed, machine_seed = -seed}, ""
      local feared = false
      game.start(t)
      while t.turn > 0 do                                   -- o primeiro de cada rodada aposta duas vezes o pote, ou cinco cegas, e os outros pagam
        local moves, pot, now = game.moves(t), 0, t.street
        for _, seat in ipairs(t.seats) do pot = pot + seat.total end
        local move, amount = moves.check and "check" or "call", nil
        if now ~= street then move, amount, street = "raise", math.min(math.max(t.price + 2 * pot, 5 * t.big), moves.raise.to), now end
        if now == "preflop" and t.price > 4 * t.big then feared = true end  -- aí a máquina sorteia quatro mãos para quem apostou
        most[now] = math.max(most[now], help.spent(function()
          help.bot_move(game, bot, t, 3)                    -- o que ela decidiu não importa: a jogada é a do teste
          assert(game.act(t, move, amount))
        end))
      end
      same(t.street, "over", "até onde foi")
      assert(feared, "ninguém apostou mais de quatro cegas antes da mesa")
    end
  end
  for _, street in ipairs{"preflop", "flop", "turn", "river"} do
    dizer(("%-8s %d"):format(street, most[street]))
    assert(most[street] > 1000, "não mediu " .. street)
    all = math.max(all, most[street])
  end
  assert(all < 800000, "gastou " .. all .. " de um milhão")
end)
