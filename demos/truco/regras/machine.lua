-- SPDX-License-Identifier: MIT
-- O adversário. Recebe só a visão do jogador (rules.view), nunca a partida. Pensa por número de sorteios, e não por tempo: assim joga
-- igual em qualquer aparelho. O sorteio sai da semente dela, que vem à parte e volta com a decisão; a das cartas ela nunca recebe.
-- Cada decisão cabe no teto de um milhão de instruções dos scripts do Ateliê.
--
-- Este arquivo devolve uma função, que recebe as regras e devolve a máquina: as regras não abrem arquivo.
return function(rules)
  local machine = {}

  -- samples   quantos sorteios das cartas que faltam, a cada conta
  -- think     escolhe a carta pelos sorteios; sem ele, pela regra simples de `habit`
  -- blunder   de quantas em quantas cartas joga uma qualquer
  -- ask       pede com esta chance de ganhar, ou mais
  -- bluff     com menos de uma chance em três, de quantas em quantas vezes pede assim mesmo
  -- hold      aceita se a chance passa da que paga a conta por esta folga
  machine.levels = {
    easy = {samples = 20, blunder = 1, ask = 0.45, bluff = 2, hold = 0.35},
    normal = {samples = 30, blunder = 2, ask = 0.60, bluff = 2, hold = 0.22},
    hard = {samples = 60, think = true, ask = 0.62, bluff = 2, hold = 0.07},
  }
  machine.order = {"easy", "normal", "hard"}

  -- O jeito simples de jogar, usado dentro dos sorteios: abre com a maior; ganha com a menor que serve; se não serve, larga a menor.
  -- `hand` é uma lista de forças. Devolve o lugar da carta.
  local function habit(hand, best, owner, team, tie_serves)
    local low, serves, high = 1, nil, 1
    for i = 1, #hand do
      local value = hand[i]
      if value < hand[low] then low = i end
      if value > hand[high] then high = i end
      if (value > best or tie_serves and value == best) and (not serves or value < hand[serves]) then serves = i end
    end
    if best == 0 then return high end
    if owner == team then return low end
    return serves or low
  end

  -- Joga a mão até o fim a partir de `turn`, com as forças de cada jogador. `start` é a mesa de agora. `forced` é a carta que o primeiro
  -- joga, se vier. Devolve a dupla que ganhou, ou 0.
  local function rollout(variant, start, hands, turn, forced)
    local winners = {start.winners[1], start.winners[2]}
    local best, owner, first, leader, played = start.best, start.owner, start.first, start.leader, start.played
    local lead_team = rules.team(start.opener)
    while true do
      while played < 4 do
        local hand, team = hands[turn], (turn - 1) % 2 + 1
        local place = forced or habit(hand, best, owner, team, winners[1] == team)
        forced = nil
        local value = table.remove(hand, place)
        if value > best then best, owner, first = value, team, turn
        elseif value == best and owner ~= team then owner = 0 end
        played, turn = played + 1, turn % 4 + 1
      end
      winners[#winners + 1] = owner
      local team = rules.hand_winner(winners, lead_team, variant.all_tied)
      if team then return team end
      if owner ~= 0 or variant.tie_leads == "first_tied" then leader = first end
      turn, best, owner, played = leader, 0, nil, 0
    end
  end

  -- O que a visão diz da mesa, já em forças, e as cartas que ela não diz onde estão.
  local function read(view, variant)
    local strength, seen = rules.strengths(variant, view.vira), {}
    local start = {winners = {}, best = 0, played = 0, opener = view.first}
    if view.vira then seen[view.vira] = true end
    for _, trick in ipairs(view.tricks) do
      for _, play in ipairs(trick.plays) do seen[play.card] = true end
      if trick.winner then start.winners[#start.winners + 1] = trick.winner else
        start.leader = trick.leader
        for _, play in ipairs(trick.plays) do
          local value, team = strength[play.card], rules.team(play.player)
          if value > start.best then start.best, start.owner, start.first = value, team, play.player
          elseif value == start.best and start.owner ~= team then start.owner = 0 end
        end
        start.played = #trick.plays
      end
    end
    local known, partner = {}, (view.me + 1) % 4 + 1
    for player, cards in pairs({[view.me] = view.hand or false, [partner] = view.partner or false}) do
      if cards then
        known[player] = {}
        for i, card in ipairs(cards) do known[player][i], seen[card] = strength[card], true end
      end
    end
    local hidden = {}
    for _, card in ipairs(rules.deck(variant)) do
      if not seen[card] then hidden[#hidden + 1] = strength[card] end
    end
    return start, known, hidden
  end

  -- Em quantos dos `samples` sorteios das cartas que faltam a dupla de quem vê ganha a mão, de 0 a 1. Com `think`, devolve também a
  -- melhor carta para jogar agora, e a chance é a dela. Devolve a chance, a semente seguinte e o lugar da carta.
  function machine.chance(view, variant, samples, seed, think)
    local start, known, hidden = read(view, variant)
    local turn = view.stage == "play" and view.turn or view.resume or view.first
    local team, wins = rules.team(view.me), {}
    local options = think and #view.hand or 1
    for i = 1, options do wins[i] = 0 end
    for _ = 1, samples do
      local dealt, left = {}, #hidden
      for player = 1, 4 do
        dealt[player] = known[player]
        if not dealt[player] then
          local hand = {}
          for i = 1, view.counts[player] do
            local pick
            pick, seed = rules.draw(seed, left)
            hand[i] = hidden[pick]
            hidden[pick], hidden[left] = hidden[left], hidden[pick]
            left = left - 1
          end
          dealt[player] = hand
        end
      end
      for option = 1, options do
        local hands = {}
        for player = 1, 4 do hands[player] = table.move(dealt[player], 1, #dealt[player], 1, {}) end
        if rollout(variant, start, hands, turn, think and option or nil) == team then wins[option] = wins[option] + 1 end
      end
    end
    local best = 1
    for i = 2, options do
      local weaker = think and known[view.me][i] < known[view.me][best]
      if wins[i] > wins[best] or wins[i] == wins[best] and weaker then best = i end
    end
    return wins[best] / samples, seed, best
  end

  -- Quanto vale, de verdade, ganhar `points`: o que passa do fim da partida não conta.
  local function gain(view, variant, team, points) return math.min(points, variant.goal - view.score[team]) end

  local function can(view, kind)
    for _, action in ipairs(view.actions) do if action.kind == kind then return true end end
    return false
  end

  -- Pedir só presta se aumenta o que se ganha. Devolve se pede, e a semente seguinte.
  local function wants_raise(view, variant, level, chance, asked, seed)
    local team, worth, more = rules.team(view.me), variant.stakes[asked], variant.stakes[asked + 1]
    if not can(view, "raise") or gain(view, variant, team, more) == gain(view, variant, team, worth) then return false, seed end
    if chance >= level.ask + 0.06 * (asked - 1) then return true, seed end
    if asked > 1 or chance <= 0.12 or chance >= 1 / 3 then return false, seed end   -- blefe no aumento sai caro: só no truco
    local drawn
    drawn, seed = rules.draw(seed, level.bluff)
    return drawn == 1, seed
  end

  -- A chance que empata a conta: correr custa `cost` com certeza; ficar ganha ou perde `worth`.
  local function accepts(view, variant, level, chance, cost, worth)
    local team = rules.team(view.me)
    local win, lose = gain(view, variant, team, worth), gain(view, variant, 3 - team, worth)
    return chance >= (lose - gain(view, variant, 3 - team, cost)) / (win + lose) + level.hold
  end

  -- A decisão: uma das jogadas de `view.actions`, e a semente seguinte da máquina, que quem chama guarda na partida.
  function machine.choose(view, variant, level_name, seed)
    local level = assert(machine.levels[level_name], "nível que não existe")
    assert(view.turn == view.me, "não é a vez deste jogador")
    local drawn
    if view.blind then
      drawn, seed = rules.draw(seed, #view.actions)
      return view.actions[drawn], seed
    end
    local playing = view.stage == "play"
    local chance, place, raises
    chance, seed, place = machine.chance(view, variant, level.samples, seed, playing and level.think)
    if view.stage == "last" then
      return {kind = accepts(view, variant, level, chance, variant.last.run, variant.last.worth) and "accept" or "run"}, seed
    end
    raises, seed = wants_raise(view, variant, level, chance, playing and view.level or view.asked, seed)
    if raises then return {kind = "raise"}, seed end
    if not playing then return {kind = accepts(view, variant, level, chance, view.worth, variant.stakes[view.asked]) and "accept" or "run"}, seed end
    if not level.think then
      drawn, seed = rules.draw(seed, level.blunder)
      if drawn == 1 then
        drawn, seed = rules.draw(seed, #view.hand)
        return {kind = "play", card = view.hand[drawn]}, seed
      end
      local start, known = read(view, variant)
      local team = rules.team(view.me)
      place = habit(known[view.me], start.best, start.owner, team, start.winners[1] == team)
    end
    return {kind = "play", card = view.hand[place]}, seed
  end

  return machine
end
