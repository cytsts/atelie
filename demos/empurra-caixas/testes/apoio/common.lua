-- SPDX-License-Identifier: MIT
-- O que os testes dividem: as regras, abertas sem nada do mundo de fora, e comparar, guardar e jogar.
local help = {}

-- As regras só veem isto. Sorteio, cena, hora ou variável global nova param o teste com erro.
local allowed = {ipairs = ipairs, pairs = pairs, type = type, string = string, table = table, math = {max = math.max, type = math.type}}
local closed = setmetatable({}, {
  __index = function(_, name) return allowed[name] or error("as regras usaram '" .. name .. "', que não é delas", 2) end,
  __newindex = function(_, name) error("as regras criaram a variável global '" .. name .. "'", 2) end,
})
allowed.incluir = function(file) return incluir(file, closed) end
help.rules, help.reader, help.levels = allowed.incluir("regras/rules.lua"), allowed.incluir("regras/reader.lua"), allowed.incluir("regras/levels.lua")

-- O valor como texto, sempre na mesma ordem. load("return " .. texto) o traz de volta.
function help.text(value)
  if type(value) ~= "table" then return string.format("%q", value) end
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

-- Guarda e abre de novo: com o arquivo de verdade no comando `testar`, e por texto num Lua puro, que não tem `guardar`.
function help.saved(value)
  if not guardar then return load("return " .. help.text(value))() end
  local why = guardar(value)
  assert(not why, why)
  return recuperar()
end

-- Uma fase escrita no teste: só o desenho.
function help.level(...)
  local level, why = help.reader.read("nome: Teste\n" .. table.concat({...}, "\n"))
  return level or error(why, 2)
end

local WAYS = {l = "left", r = "right", u = "up", d = "down"}

-- Dá os passos de um texto, como "rrU". `each`, se vier, recebe a partida depois de cada um, e o movimento.
function help.play(level, game, moves, each)
  for number = 1, #moves do
    local after, motion = help.rules.move(level, game, WAYS[moves:sub(number, number):lower()])
    if not after then error("passo " .. number .. ": " .. motion, 2) end
    game = after
    if each then each(game, motion) end
  end
  return game
end

return help
