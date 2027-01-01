-- SPDX-License-Identifier: MIT
-- A máquina: não espia, blefa na medida, e cada nível ganha do de baixo. As contas são as de docs/demos.md.
local common = dofile("demos/truco/testes/comum.lua")
local rules, machine, equal = common.rules, common.machine, common.equal
local tests = {}

-- Troca entre si, ao acaso, só as cartas que `player` não vê: as dos outros e as que sobraram no baralho.
local function swap_hidden(variant, state, player, random)
  local seen, pool = {}, {}
  if state.vira then seen[state.vira] = true end
  for _, trick in ipairs(state.tricks) do for _, play in ipairs(trick.plays) do seen[play.card] = true end end
  local function visible(other)
    if state.blind then return false end
    return other == player or state.shown == rules.team(player) and rules.team(other) == state.shown
  end
  for other = 1, 4 do
    if visible(other) then for _, card in ipairs(state.hands[other]) do seen[card] = true end end
  end
  for _, card in ipairs(rules.deck(variant)) do if not seen[card] then pool[#pool + 1] = card end end
  local changed = false
  for other = 1, 4 do
    if not visible(other) then
      for i, before in ipairs(state.hands[other]) do
        state.hands[other][i] = table.remove(pool, random(#pool))
        changed = changed or state.hands[other][i] ~= before
      end
    end
  end
  return changed
end

tests["mão escondida: trocar as cartas que a máquina não vê não muda a decisão"] = function()
  local random, swaps, stages = common.random(99), 0, {}
  for _, variant in ipairs(common.variants) do
    for _, level in ipairs(machine.order) do
      for seed = 1, 25 do
        common.match(variant, seed, {level, level}, function(state, view)
          local other = load("return " .. common.text(state))()
          if not swap_hidden(variant, other, state.turn, random) then return end
          other.seed = random(1 << 52) - 1                  -- nem a semente das cartas pode pesar
          local first = {machine.choose(view, variant, level, swaps)}
          local second = {machine.choose(rules.view(variant, other, state.turn), variant, level, swaps)}
          equal(common.text(second), common.text(first), variant.name .. ", " .. level .. ", semente " .. seed)
          swaps = swaps + 1
          stages[state.blind and "blind" or state.stage] = true
        end)
      end
    end
  end
  assert(stages.play and stages.reply and stages.last and stages.blind, "faltou olhar um tipo de decisão")
  print("        " .. swaps .. " decisões comparadas")
end

tests["a chance: 1 com as duas maiores cartas, perto de 0 com as menores, e a mesma com a mesma semente"] = function()
  local variant = common.variants[2]
  local state = common.new(variant, 1)
  local function chance(cards, seed)
    state.hands[state.turn] = cards
    return (machine.chance(rules.view(variant, state, state.turn), variant, 1000, seed))
  end
  equal(chance({"4P", "7C", "4O"}, 3), 1, "zape e copas")
  local weak = chance({"4O", "4C", "5O"}, 3)
  assert(weak > 0.02 and weak < 1 / 3, "mão fraca: " .. weak)
  equal(chance({"4O", "4C", "5O"}, 3), weak, "a mesma semente")
  assert(chance({"3O", "3C", "3P"}, 3) > 0.5, "três de mão")
end

-- Grava-se no meio da primeira mão e depois de dar a terceira: dali em diante ainda há cartas para dar e decisões para sortear.
tests["gravar no meio, abrir e jogar até o fim dá no mesmo, nos três níveis"] = function()
  for _, variant in ipairs(common.variants) do
    for _, level in ipairs(machine.order) do
      local compared = 0
      for seed = 1, 25 do
        local middle, later, hands = nil, nil, 1
        local ended = common.match(variant, seed, {level, level}, nil, function(state)
          if state.stage == "play" and #state.tricks[1].plays == 2 then middle = middle or common.text(state) end
          if state.stage == "scored" then hands = hands + 1 elseif hands == 3 then later = later or common.text(state) end
        end)
        for _, saved in pairs({middle = middle, later = later}) do
          local state = load("return " .. saved)()
          equal(common.text(common.finish(variant, state, {level, level})), common.text(ended), variant.name .. ", " .. level .. ", semente " .. seed)
          compared = compared + 1
        end
      end
      assert(compared >= 40, "poucas partidas gravadas: " .. compared)
      print(string.format("        %s, %s: %d partidas", variant.name, level, compared))
    end
  end
end

tests["cada nível faz pelo menos 60 pontos em cem contra o de baixo, trocando de lado"] = function()
  local weak = {}
  for _, variant in ipairs(common.variants) do
    for i = 2, #machine.order do
      local high, low, points = machine.order[i], machine.order[i - 1], 0
      for seed = 1, 1000 do
        local side = seed % 2 + 1
        local levels = {low, low}
        levels[side] = high
        if common.match(variant, seed, levels).score[side] == variant.goal then points = points + 1 end
      end
      print(string.format("        %s, %s contra %s: %.1f em cem", variant.name, high, low, points / 10))
      if points < 600 then weak[#weak + 1] = variant.name .. " " .. high end
    end
  end
  equal(table.concat(weak, ", "), "", "níveis fracos")
end

-- Olhar um pedido custa mil sorteios. De costume olha um em cada oito; com WHOLE = true num arquivo dado antes, olha todos.
tests["em mil partidas, de 5% a 30% dos pedidos são blefe"] = function()
  local wrong = {}
  for _, variant in ipairs(common.variants) do
    for _, level in ipairs(machine.order) do
      local asks, looked, bluffs, mind = 0, 0, 0, 7
      for seed = 1, 1000 do
        common.match(variant, seed, {level, level}, function(_, view, action)
          if action.kind ~= "raise" then return end
          asks = asks + 1
          if not WHOLE and asks % 8 ~= 0 then return end
          looked = looked + 1
          local chance
          chance, mind = machine.chance(view, variant, 1000, mind)
          if chance < 1 / 3 then bluffs = bluffs + 1 end
        end)
      end
      local share = 100 * bluffs / looked
      print(string.format("        %s, %s: %d pedidos, %d olhados, %.1f%% de blefe", variant.name, level, asks, looked, share))
      if share < 5 or share > 30 then wrong[#wrong + 1] = variant.name .. " " .. level end
    end
  end
  equal(table.concat(wrong, ", "), "", "fora da medida")
end

-- A vez inteira, com a visão, a decisão e a jogada na mesma chamada. O teto do Ateliê é de um milhão, e sobra um quinto para a tela.
tests["a vez inteira gasta no máximo 800 mil instruções, nos três níveis"] = function()
  for _, level in ipairs(machine.order) do
    local most = 0
    for _, variant in ipairs(common.variants) do
      for seed = 1, 40 do
        local before = instructions()
        common.match(variant, seed, {level, level}, nil, function()
          most = math.max(most, instructions() - before)
          before = instructions()
        end)
      end
    end
    print("        " .. level .. ", a mais cara: " .. most)
    assert(most > 1000 and most < 800000, level .. ", instruções: " .. most)
  end
end

return tests
