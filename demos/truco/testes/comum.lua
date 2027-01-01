-- SPDX-License-Identifier: MIT
-- O que os testes dividem: o sorteio com semente, a conferência e a partida de máquina contra máquina.
local common = {folder = "demos/truco/"}
common.rules = dofile(common.folder .. "regras/truco.lua")
common.machine = dofile(common.folder .. "regras/maquina.lua")(common.rules)
common.variants = {dofile(common.folder .. "regras/paulista.lua"), dofile(common.folder .. "regras/mineiro.lua")}
local rules, machine = common.rules, common.machine

-- Um sorteio só nosso, para cada um ter a sua sequência: a das cartas não muda porque a máquina pensou mais.
function common.random(seed)
  local state = seed * 7919 % 2147483646 + 1
  return function(n)
    state = state * 48271 % 2147483647
    return state % n + 1
  end
end

function common.equal(got, wanted, what)
  if got ~= wanted then error(what .. ": veio " .. tostring(got) .. ", esperava " .. tostring(wanted), 2) end
end

-- A tabela em texto, com os nomes em ordem. Serve para comparar e para guardar; recusa o que não é dado.
function common.text(value)
  if type(value) == "table" then
    local keys, parts = {}, {}
    for k in pairs(value) do keys[#keys + 1] = k end
    table.sort(keys, function(a, b) return tostring(a) < tostring(b) end)
    for _, k in ipairs(keys) do parts[#parts + 1] = "[" .. common.text(k) .. "]=" .. common.text(value[k]) end
    return "{" .. table.concat(parts, ",") .. "}"
  end
  local kind = type(value)
  assert(kind == "number" or kind == "string" or kind == "boolean", "não é dado: " .. kind)
  return kind == "string" and string.format("%q", value) or tostring(value)
end

-- Uma partida inteira. `levels` é o nível de cada dupla; `watch(state, view, action)` olha cada decisão antes de ela valer.
function common.match(variant, seed, levels, watch)
  local cards, mind = common.random(seed), common.random(seed + 1000003)
  local state, moves = rules.new_game(variant, cards), 0
  while state.stage ~= "over" do
    if state.stage == "scored" then
      assert(rules.next_hand(variant, state, cards))
    else
      local view = rules.view(variant, state, state.turn)
      local action = machine.choose(view, variant, levels[rules.team(state.turn)], mind)
      if watch then watch(state, view, action) end
      assert(rules.apply(variant, state, action))
    end
    moves = moves + 1
    assert(moves < 5000, "a partida não acaba")
  end
  return state
end

return common
