-- SPDX-License-Identifier: MIT
-- O que os testes dividem: abrir as regras sem nada do mundo de fora, sorteio com semente e partida jogada pela máquina.
local help = {}

-- As regras abrem só com isto. Sorteio do Lua, arquivo, hora, print ou variável global nova param o teste com erro.
local function closed()
  local allowed = {assert = assert, error = error, ipairs = ipairs, pairs = pairs, type = type, table = table, math = {huge = math.huge, max = math.max, min = math.min}}
  return setmetatable({}, {
    __index = function(_, name) return allowed[name] or error("as regras usaram '" .. tostring(name) .. "', que não é delas", 2) end,
    __newindex = function(_, name) error("as regras criaram a variável global '" .. tostring(name) .. "'", 2) end,
  })
end

local function open(name) return assert(loadfile("demos/domino/regras/" .. name, "t", closed()))() end

help.rules = open("domino.lua")
help.machine = open("maquina.lua")(help.rules)

-- draw(n): inteiro de 1 a n, sempre igual para a mesma semente.
function help.draw(seed)
  local state = seed * 0x9E3779B97F4A7C15 + 1
  return function(n)
    state = state ~ (state << 13)
    state = state ~ (state >> 7)
    state = state ~ (state << 17)
    return (state >> 11) % n + 1
  end
end

-- A tabela como texto, sempre na mesma ordem. Recusa o que não se grava. load("return " .. texto) a traz de volta.
function help.text(value)
  local kind = math.type(value) or type(value)
  if kind == "string" then return string.format("%q", value) end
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

-- Joga até o fim. levels diz o nível de cada jogador; before e after, se houver, olham cada jogada.
function help.match(mode, levels, draw, before, after)
  local rules, machine = help.rules, help.machine
  local state = rules.new(mode, draw)
  while state.phase ~= "match_over" do
    if state.phase == "round_over" then assert(rules.next_round(state, draw)) end
    local move = machine.decide(rules.view(state, state.turn), levels[state.turn], draw)
    local kept = before and before(state, move)
    assert(rules.play(state, move))
    if after then after(state, move, kept) end
  end
  return state
end

return help
