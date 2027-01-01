-- SPDX-License-Identifier: MIT
-- A máquina: não espia, joga dentro da regra e do teto de contas, e cada nível ganha do de baixo.
local help = dofile("demos/domino/testes/apoio.lua")
local rules, machine, same = help.rules, help.machine, help.same

-- Troca entre os outros três as pedras que o jogador da vez não vê. Devolve se alguma mão mudou de verdade.
local function swap_hidden(state, draw)
  local all, old = {}, {}
  for player, hand in ipairs(state.hands) do
    if player ~= state.turn then
      table.sort(hand)
      old[player] = help.text(hand)
      table.move(hand, 1, #hand, #all + 1, all)
    end
  end
  for i = #all, 2, -1 do
    local j = draw(i)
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

-- Mão escondida: a mesma semente, outras mãos do lado de lá, e a decisão é a mesma nos três níveis.
local compared = 0
for seed = 1, 30 do
  local shuffle = help.draw(1000 + seed)
  help.match(seed % 2 == 0 and "pairs" or "single", {2, 1, 2, 1}, help.draw(seed), function(state)
    if shuffle(3) > 1 or #rules.moves(state.hands[state.turn], state.line, state.round) < 2 then return end
    local other = load("return " .. help.text(state))()
    if not swap_hidden(other, shuffle) then return end
    for level = 1, machine.LEVELS do
      local one = machine.decide(rules.view(state, state.turn), level, help.draw(seed))
      local two = machine.decide(rules.view(other, other.turn), level, help.draw(seed))
      same(two, one, "nível " .. level .. ": a máquina espiou a mão dos outros")
    end
    compared = compared + 1
  end)
end
assert(compared > 300, "poucas decisões comparadas: " .. compared)
print("  mão escondida: " .. compared .. " posições, nos três níveis")

-- Cada decisão cabe no teto de um milhão de instruções que o Ateliê dá a um script.
local most = 0
for seed = 1, 20 do
  help.match(seed % 2 == 0 and "pairs" or "single", {1, 1, 1, 1}, help.draw(seed), function(state)
    most = math.max(most, count_steps(machine.decide, rules.view(state, state.turn), 3, help.draw(seed)))
  end)
end
assert(most > 1000 and most < 1000000, "a decisão mais cara gasta " .. most .. " instruções")
print("  decisão mais cara: " .. most .. " instruções")

-- Cem partidas em dupla, trocando de lado: pelo menos 60 para o nível de cima.
for level = 2, machine.LEVELS do
  local wins = 0
  for seed = 1, 100 do
    local side = seed % 2 + 1
    local levels = side == 1 and {level, level - 1, level, level - 1} or {level - 1, level, level - 1, level}
    if help.match("pairs", levels, help.draw(seed)).winner == side then wins = wins + 1 end
  end
  print("  nível " .. level .. " contra o " .. level - 1 .. ": " .. wins .. " de 100")
  assert(wins >= 60, "o nível " .. level .. " devia ganhar pelo menos 60")
end
