-- SPDX-License-Identifier: MIT
-- A máquina: não espia, joga dentro da regra e do teto de contas. Os níveis, um contra o outro, estão em longos/maquina.lua.
local help = incluir("testes/apoio/comum.lua")
local rules, machine, same = help.rules, help.machine, help.same

-- Troca entre os outros, e com o monte, as pedras que o jogador da vez não vê. Devolve se alguma mão mudou de verdade.
local function swap_hidden(state, shuffle)
  local all, old, stock = {}, {}, state.stock or {}
  for player, hand in ipairs(state.hands) do
    if player ~= state.turn then
      table.sort(hand)
      old[player] = help.text(hand)
      table.move(hand, 1, #hand, #all + 1, all)
    end
  end
  table.move(stock, 1, #stock, #all + 1, all)
  for i = #all, 2, -1 do
    local j = shuffle(i)
    all[i], all[j] = all[j], all[i]
  end
  local at, changed = 1, false
  for player, hand in ipairs(state.hands) do
    if player ~= state.turn then
      state.hands[player] = table.move(all, at, at + #hand - 1, 1, {})
      at = at + #hand
      table.sort(state.hands[player])
      changed = changed or help.text(state.hands[player]) ~= old[player]
    end
  end
  table.move(all, at, #all, 1, stock)
  return changed
end

-- Um sorteio só do teste, à parte das sementes da partida.
local function shuffler(seed)
  return function(n)
    local value
    value, seed = rules.draw(seed, n)
    return value
  end
end

-- Mão escondida: a mesma semente da máquina, outras mãos do lado de lá e outra semente das pedras, e a decisão é a mesma nos três níveis.
teste("mão escondida: trocar as pedras que a máquina não vê não muda a decisão", function()
  local compared = 0
  for seed = 1, 30 do
    local shuffle = shuffler(1000 + seed)
    help.match(help.MODES[seed % 4 + 1], {2, 1, 2, 1}, seed, function(state)
      if shuffle(3) > 1 or #rules.moves(state.hands[state.turn], state.line, state.round) < 2 then return end
      local other = load("return " .. help.text(state))()
      if not swap_hidden(other, shuffle) then return end
      other.seed = shuffle(1 << 52) - 1
      for level = 1, machine.LEVELS do
        local one, after_one = machine.decide(rules.view(state, state.turn), level, state.machine_seed)
        coroutine.yield()
        local two, after_two = machine.decide(rules.view(other, other.turn), level, state.machine_seed)
        same({two, after_two}, {one, after_one}, "nível " .. level .. ": a máquina espiou a mão dos outros")
        coroutine.yield()
      end
      compared = compared + 1
    end)
  end
  assert(compared > 300, "poucas decisões comparadas: " .. compared)
  dizer("mão escondida: " .. compared .. " posições, nos três níveis")
end)

-- A vez inteira da máquina, com a visão, a decisão e a jogada na mesma chamada, cabe no teto de um milhão de instruções que o Ateliê dá a um
-- script, e sobra um quinto para o resto da tela.
teste("a vez mais cara gasta no máximo 800 mil instruções", function()
  local most = 0
  for seed = 1, 20 do
    help.match(help.MODES[seed % 4 + 1], {1, 1, 1, 1}, seed, function(state)
      most = math.max(most, help.spent(help.turn, load("return " .. help.text(state))(), 3))
    end)
  end
  assert(most > 1000 and most < 800000, "a vez mais cara gasta " .. most .. " instruções")
  dizer("vez mais cara: " .. most .. " instruções")
end)
