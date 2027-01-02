-- SPDX-License-Identifier: MIT
-- A máquina que joga dominó, em três níveis. Recebe só a visão de um jogador, feita por rules.view, e nunca o estado da partida.
-- O sorteio dela sai da semente dela, que vem à parte e volta com a jogada; a das pedras ela nunca recebe.
-- O arquivo devolve uma função que recebe as regras, de rules.lua, e devolve a máquina.
return function(rules)
  local machine = {LEVELS = 3, EFFORT = 800}                -- pensa por número de contas, e não por tempo: EFFORT é quantas pedras ela joga na imaginação

  local function pick(moves, seed)
    local at
    at, seed = rules.draw(seed, #moves)
    return moves[at], seed
  end

  -- Nível 2: solta as pedras pesadas e as carroças, e fica com números variados na mão.
  local function sensible(hand, moves)
    local best, most
    for _, move in ipairs(moves) do
      if not move.tile then return move end
      local worth = rules.pips(move.tile) + (rules.is_double(move.tile) and 5 or 0)
      local high, low = move.tile // 10, move.tile % 10
      for _, tile in ipairs(hand) do
        if tile ~= move.tile and (rules.has(tile, high) or rules.has(tile, low)) then worth = worth + 1 end
      end
      if not best or worth > most then best, most = move, worth end
    end
    return best
  end

  -- As pedras que este jogador não vê: nem na mão dele, nem na mesa.
  local function unseen(view)
    local seen, hidden = {}, {}
    for _, tile in ipairs(view.hand) do seen[tile] = true end
    for _, tile in ipairs(view.line) do seen[tile], seen[tile % 10 * 10 + tile // 10] = true, true end
    for _, tile in ipairs(rules.tiles()) do
      if not seen[tile] then hidden[#hidden + 1] = tile end
    end
    return hidden
  end

  local function may_hold(view, player, tile)
    for _, number in ipairs(view.passed[player]) do
      if rules.has(tile, number) then return false end
    end
    return true
  end

  -- Para cada pedra escondida, quem ainda pode tê-la, e o monte conta como o último dono; as que têm menos donos possíveis vêm primeiro.
  local function suspects(view)
    local list = {}
    for _, tile in ipairs(unseen(view)) do
      local owners = {}
      for player = 1, #view.counts do
        if player ~= view.player and may_hold(view, player, tile) then owners[#owners + 1] = player end
      end
      if view.stock > 0 then owners[#owners + 1] = #view.counts + 1 end
      list[#list + 1] = {tile = tile, owners = owners}
    end
    table.sort(list, function(a, b) return #a.owners < #b.owners or #a.owners == #b.owners and a.tile < b.tile end)
    return list
  end

  -- Uma divisão possível das pedras escondidas, que respeita quantas cada um tem e onde cada um passou. Nem todo sorteio fecha: aí devolve
  -- nil no lugar das mãos. Devolve também a semente seguinte.
  local function imagine(view, list, seed)
    local hands, room = {}, {}
    for player, count in ipairs(view.counts) do hands[player], room[player] = {}, count end
    hands[#hands + 1], room[#room + 1] = {}, view.stock
    hands[view.player] = table.move(view.hand, 1, #view.hand, 1, {})
    for _, one in ipairs(list) do
      local free = 0
      for _, player in ipairs(one.owners) do free = free + room[player] end
      if free == 0 then return nil, seed end
      local at
      at, seed = rules.draw(seed, free)                     -- quem tem mais lugar na mão tem mais chance
      for _, player in ipairs(one.owners) do
        at = at - room[player]
        if at <= 0 then
          table.insert(hands[player], one.tile)
          room[player] = room[player] - 1
          break
        end
      end
    end
    return hands, seed
  end

  -- Joga até o fim da rodada, todos no nível 2, e diz quantos pontos o lado deste jogador ganhou ou perdeu.
  local function playout(view, hands, move)
    local state = {
      mode = view.mode, target = math.huge, round = view.round, turn = view.player, phase = "playing", passes = view.passes, score = {0, 0, 0, 0}, stock = hands[#hands],
      hands = {}, line = table.move(view.line, 1, #view.line, 1, {}), passed = {{}, {}, {}, {}},
    }
    for player = 1, #view.counts do state.hands[player] = table.move(hands[player], 1, #hands[player], 1, {}) end
    state.stock = table.move(state.stock, 1, #state.stock, 1, {})
    rules.play(state, move)
    while state.phase == "playing" do
      local hand = state.hands[state.turn]
      rules.play(state, sensible(hand, rules.moves(hand, state.line, state.round, rules.left_to_draw(state))))
    end
    local result = state.result
    if not result.side then return 0 end
    return result.side == rules.side_of(view.mode, view.player) and result.points or -result.points
  end

  -- Nível 3: imagina as mãos que não vê, de muitos jeitos, e fica com a jogada que rende mais na média.
  local function thoughtful(view, moves, seed)
    local list, total = suspects(view), {}
    for i = 1, #moves do total[i] = 0 end
    local weight = view.mode == "draw" and 2 or 1            -- com o monte, a rodada imaginada vai mais longe, e cada compra também custa
    for _ = 1, math.max(1, machine.EFFORT // (#moves * (#list + #view.hand) * weight)) do
      local hands
      for _ = 1, 10 do
        if not hands then hands, seed = imagine(view, list, seed) end
      end
      if hands then
        for i, move in ipairs(moves) do total[i] = total[i] + playout(view, hands, move) end
      end
    end
    local best = {}
    for i, move in ipairs(moves) do
      if #best == 0 or total[i] > best.total then best = {move, total = total[i]} elseif total[i] == best.total then best[#best + 1] = move end
    end
    return sensible(view.hand, best), seed
  end

  -- A jogada da máquina para quem está na vez, e a semente seguinte dela. level vai de 1 a 3.
  function machine.decide(view, level, seed)
    assert(view.turn == view.player, "não é a vez deste jogador")
    local moves = rules.moves(view.hand, view.line, view.round, view.mode == "draw" and view.stock or 0)
    if #moves == 1 then return moves[1], seed end
    if level == 1 then return pick(moves, seed) end
    if level == 2 then return sensible(view.hand, moves), seed end
    return thoughtful(view, moves, seed)
  end

  return machine
end
