-- SPDX-License-Identifier: MIT
-- O que os testes dividem: um sorteio só deles, a conferência e a partida de máquina contra máquina.
local common = {folder = "demos/truco/"}
common.rules = dofile(common.folder .. "regras/rules.lua")
common.machine = dofile(common.folder .. "regras/machine.lua")(common.rules)
common.variants = {dofile(common.folder .. "regras/paulista.lua"), dofile(common.folder .. "regras/mineiro.lua")}
local rules, machine = common.rules, common.machine

-- Um sorteio só do teste, à parte das sementes da partida.
function common.random(seed)
  return function(n)
    local value
    value, seed = rules.draw(seed, n)
    return value
  end
end

function common.equal(got, wanted, what)
  if got ~= wanted then error(what .. ": veio " .. tostring(got) .. ", esperava " .. tostring(wanted), 2) end
end

-- A tabela em texto, com os nomes em ordem. Serve para comparar e para guardar; recusa o que não é dado e o inteiro que perderia
-- o fim no double em que o Ateliê grava. load("return " .. texto) a traz de volta.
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
  if math.type(value) == "integer" then
    assert(math.tointeger(value + 0.0) == value and math.abs(value) < 1 << 53, "não cabe num double: " .. value)
  end
  return kind == "string" and string.format("%q", value) or tostring(value)
end

function common.new(variant, seed) return rules.new_game(variant, seed, -seed) end

-- A vez de quem joga, como o jogo faz: a visão, a decisão e a jogada. `watch(state, view, action)` olha a decisão antes de ela valer.
function common.turn(variant, state, level, watch)
  local view, action = rules.view(variant, state, state.turn), nil
  action, state.machine_seed = machine.choose(view, variant, level, state.machine_seed)
  if watch then watch(state, view, action) end
  assert(rules.apply(variant, state, action))
end

-- Joga daqui até o fim. `levels` é o nível de cada dupla; `after(state)` olha a partida depois de cada passo. Não guarda nada fora da partida.
function common.finish(variant, state, levels, watch, after)
  local moves = 0
  while state.stage ~= "over" do
    if state.stage == "scored" then assert(rules.next_hand(variant, state)) else
      common.turn(variant, state, levels[rules.team(state.turn)], watch)
    end
    if after then after(state) end
    moves = moves + 1
    assert(moves < 5000, "a partida não acaba")
  end
  return state
end

function common.match(variant, seed, levels, watch, after) return common.finish(variant, common.new(variant, seed), levels, watch, after) end

return common
