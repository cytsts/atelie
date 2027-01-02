-- SPDX-License-Identifier: MIT
-- O que os testes dividem: abrir as regras sem nada do mundo de fora, gravar como texto e partida jogada pela máquina.
local help = {}

-- As regras abrem só com isto. Sorteio do Lua, função do motor ou variável global nova param o teste com erro.
local function closed()
  local allowed = {assert = assert, error = error, ipairs = ipairs, pairs = pairs, type = type, table = table, math = {huge = math.huge, max = math.max, type = math.type}}
  return setmetatable({}, {
    __index = function(_, name) return allowed[name] or error("as regras usaram '" .. tostring(name) .. "', que não é delas", 2) end,
    __newindex = function(_, name) error("as regras criaram a variável global '" .. tostring(name) .. "'", 2) end,
  })
end

local function open(name) return incluir("regras/" .. name, closed()) end

help.MODES = {"pairs", "single", "draw", "duel"}
help.rules = open("rules.lua")
help.machine = open("machine.lua")(help.rules)

-- A tabela como texto, sempre na mesma ordem. Recusa o que não se grava. load("return " .. texto) a traz de volta.
function help.text(value)
  local kind = math.type(value) or type(value)
  if kind == "string" then return string.format("%q", value) end
  if kind == "integer" then assert(math.tointeger(value + 0.0) == value and math.abs(value) < 1 << 53, "não cabe no double em que o Ateliê grava: " .. value) end
  if kind == "integer" or kind == "boolean" then return tostring(value) end
  assert(kind == "table", "não se grava: " .. kind)
  local parts, names = {}, {}
  for name in pairs(value) do names[#names + 1] = name end
  table.sort(names, function(a, b) return tostring(a) < tostring(b) end)
  for _, name in ipairs(names) do parts[#parts + 1] = "[" .. help.text(name) .. "]=" .. help.text(value[name]) end
  return "{" .. table.concat(parts, ",") .. "}"
end

function help.same(got, wanted, what)
  local a, b = help.text(got), help.text(wanted)
  if a ~= b then error((what or "diferente") .. "\n  veio:     " .. a .. "\n  esperado: " .. b, 2) end
end

-- A vez de quem joga, como o jogo faz: a visão, a decisão e a jogada.
function help.turn(state, level)
  local move
  move, state.machine_seed = help.machine.decide(help.rules.view(state, state.turn), level, state.machine_seed)
  assert(help.rules.play(state, move))
  return move
end

-- Joga daqui até o fim. levels diz o nível de cada jogador; before e after, se houver, olham cada jogada. Não guarda nada fora da partida.
function help.finish(state, levels, before, after)
  while state.phase ~= "match_over" do
    if state.phase == "round_over" then assert(help.rules.next_round(state)) end
    local kept = before and before(state)
    local move = help.turn(state, levels[state.turn])
    if after then after(state, move, kept) end
    coroutine.yield()                                       -- o teto de instruções é por vez, como no jogo
  end
  return state
end

function help.new(mode, seed) return help.rules.new(mode, seed, -seed) end
function help.match(mode, levels, seed, before, after) return help.finish(help.new(mode, seed), levels, before, after) end

-- Quantas instruções uma chamada gasta, de mil em mil. Ela tem o teto inteiro.
function help.spent(run, ...)
  coroutine.yield()
  local before = restam()
  run(...)
  return before - restam()
end

return help
