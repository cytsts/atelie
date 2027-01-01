-- SPDX-License-Identifier: MIT
-- O que os testes dividem: abrir as regras sem nada do mundo de fora, o sorteio com semente e comparar tabelas.
local help = {}

-- As regras abrem só com isto. Sorteio do Lua, arquivo, hora ou variável global nova param o teste com erro.
local allowed = {ipairs = ipairs, table = table, math = {max = math.max}}
local closed = setmetatable({}, {
  __index = function(_, name) return allowed[name] or error("as regras usaram '" .. name .. "', que não é delas", 2) end,
  __newindex = function(_, name) error("as regras criaram a variável global '" .. name .. "'", 2) end,
})
help.rules = assert(loadfile("demos/2048/regras/rules.lua", "t", closed))()

-- draw(seed, n): um inteiro de 1 a n e a semente seguinte. Só conta com inteiros, igual em toda máquina.
function help.draw(seed, n)
  seed = seed + 0x9E3779B97F4A7C15
  local mixed = (seed ~ (seed >> 30)) * 0xBF58476D1CE4E5B9
  mixed = (mixed ~ (mixed >> 27)) * 0x94D049BB133111EB
  return ((mixed ~ (mixed >> 31)) >> 1) % n + 1, seed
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

-- Uma partida com a mesa dada, para os testes de um lance.
function help.at(cells, score, best)
  return {cells = cells, score = score or 0, best = best or 0, won = false, seed = 1, past = {}}
end

-- Roda os testes de uma lista {nome, função} e para com erro se algum falhou.
function help.run(tests)
  local failed = 0
  for _, test in ipairs(tests) do
    local ok, why = pcall(test[2])
    print((ok and "ok      " or "FALHOU  ") .. test[1] .. (ok and "" or ": " .. tostring(why)))
    if not ok then failed = failed + 1 end
  end
  if failed > 0 then error(failed .. " de " .. #tests .. " testes falharam", 0) end
end

return help
