-- SPDX-License-Identifier: MIT
-- A máquina: não espia, joga dentro da regra e do teto de contas, e cada nível ganha do de baixo.
local help = dofile("demos/domino/testes/apoio.lua")
local rules, machine, same = help.rules, help.machine, help.same

-- Troca entre os outros três as pedras que o jogador da vez não vê. Devolve se alguma mão mudou de verdade.
local function swap_hidden(state, shuffle)
  local all, old = {}, {}
  for player, hand in ipairs(state.hands) do
    if player ~= state.turn then
      table.sort(hand)
      old[player] = help.text(hand)
      table.move(hand, 1, #hand, #all + 1, all)
    end
  end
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
local compared = 0
for seed = 1, 30 do
  local shuffle = shuffler(1000 + seed)
  help.match(seed % 2 == 0 and "pairs" or "single", {2, 1, 2, 1}, seed, function(state)
    if shuffle(3) > 1 or #rules.moves(state.hands[state.turn], state.line, state.round) < 2 then return end
    local other = load("return " .. help.text(state))()
    if not swap_hidden(other, shuffle) then return end
    other.seed = shuffle(1 << 52) - 1
    for level = 1, machine.LEVELS do
      local one, after_one = machine.decide(rules.view(state, state.turn), level, state.machine_seed)
      local two, after_two = machine.decide(rules.view(other, other.turn), level, state.machine_seed)
      same({two, after_two}, {one, after_one}, "nível " .. level .. ": a máquina espiou a mão dos outros")
    end
    compared = compared + 1
  end)
end
assert(compared > 300, "poucas decisões comparadas: " .. compared)
print("  mão escondida: " .. compared .. " posições, nos três níveis")

-- A vez inteira da máquina, com a visão, a decisão e a jogada na mesma chamada, cabe no teto de um milhão de instruções que o Ateliê dá a um
-- script, e sobra um quinto para o resto da tela.
local most = 0
for seed = 1, 20 do
  help.match(seed % 2 == 0 and "pairs" or "single", {1, 1, 1, 1}, seed, function(state)
    most = math.max(most, count_steps(help.turn, load("return " .. help.text(state))(), 3))
  end)
end
assert(most > 1000 and most < 800000, "a vez mais cara gasta " .. most .. " instruções")
print("  vez mais cara: " .. most .. " instruções")

-- Cem partidas em dupla, trocando de lado: pelo menos 60 para o nível de cima.
for level = 2, machine.LEVELS do
  local wins = 0
  for seed = 1, 100 do
    local side = seed % 2 + 1
    local levels = side == 1 and {level, level - 1, level, level - 1} or {level - 1, level, level - 1, level}
    if help.match("pairs", levels, seed).winner == side then wins = wins + 1 end
  end
  print("  nível " .. level .. " contra o " .. level - 1 .. ": " .. wins .. " de 100")
  assert(wins >= 60, "o nível " .. level .. " devia ganhar pelo menos 60")
end
