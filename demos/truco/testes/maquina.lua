-- SPDX-License-Identifier: MIT
-- A máquina: não espia, blefa na medida, e cada nível ganha do de baixo. As contas são as de docs/demos.md.
local common = incluir("testes/apoio/comum.lua")
local rules, machine, equal = common.rules, common.machine, common.equal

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

teste("mão escondida: trocar as cartas que a máquina não vê não muda a decisão", function()
  local random, swaps, stages = common.random(99), 0, {}
  for _, variant in ipairs(common.variants) do
    for _, level in ipairs(machine.order) do
      for seed = 1, 25 do
        common.match(variant, seed, {level, level}, function(state, view)
          local other = load("return " .. common.text(state))()
          if not swap_hidden(variant, other, state.turn, random) then return end
          other.seed = random(1 << 52) - 1                  -- nem a semente das cartas pode pesar
          coroutine.yield()
          local first = {machine.choose(view, variant, level, swaps)}
          coroutine.yield()
          local second = {machine.choose(rules.view(variant, other, state.turn), variant, level, swaps)}
          equal(common.text(second), common.text(first), variant.name .. ", " .. level .. ", semente " .. seed)
          swaps = swaps + 1
          stages[state.blind and "blind" or state.stage] = true
        end)
      end
    end
  end
  assert(stages.play and stages.reply and stages.last and stages.blind, "faltou olhar um tipo de decisão")
  dizer(swaps .. " decisões comparadas")
end)

teste("a chance: 1 com as duas maiores cartas, perto de 0 com as menores, e a mesma com a mesma semente", function()
  local variant = common.variants[2]
  local state = common.new(variant, 1)
  local function chance(cards, seed)
    state.hands[state.turn] = cards
    return (common.chance(rules.view(variant, state, state.turn), variant, seed))
  end
  equal(chance({"4P", "7C", "4O"}, 3), 1, "zape e copas")
  local weak = chance({"4O", "4C", "5O"}, 3)
  assert(weak > 0.02 and weak < 1 / 3, "mão fraca: " .. weak)
  equal(chance({"4O", "4C", "5O"}, 3), weak, "a mesma semente")
  assert(chance({"3O", "3C", "3P"}, 3) > 0.5, "três de mão")
end)

-- Grava-se no meio da primeira mão e depois de dar a terceira: dali em diante ainda há cartas para dar e decisões para sortear.
teste("gravar no meio, abrir e jogar até o fim dá no mesmo, nos três níveis", function()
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
      dizer(string.format("%s, %s: %d partidas", variant.name, level, compared))
    end
  end
end)

-- A vez inteira, com a visão, a decisão e a jogada na mesma chamada. O teto do Ateliê é de um milhão, e sobra um quinto para a tela.
-- Mede-se em `after`, o último argumento de common.match: a jogada, ou a mão nova, já foi feita, e o teto ainda não recomeçou.
teste("a vez inteira gasta no máximo 800 mil instruções, nos três níveis", function()
  for _, level in ipairs(machine.order) do
    local most = 0
    for _, variant in ipairs(common.variants) do
      for seed = 1, 40 do
        coroutine.yield()
        local whole = restam()                              -- a partida recomeça o teto a cada vez: o que falta dele é o que a vez gastou
        common.match(variant, seed, {level, level}, nil, function()
          most = math.max(most, whole - restam())
        end)
      end
    end
    dizer(level .. ", a mais cara: " .. most)
    assert(most > 1000 and most < 800000, level .. ", instruções: " .. most)
  end
end)
