-- SPDX-License-Identifier: MIT
-- Roda os mesmos testes num Lua 5.4 qualquer, sem compilar o Ateliê. Na pasta do projeto:
--   lua demos/empurra-caixas/testes/apoio/plain.lua
-- Faz o papel do comando `testar`: dá `teste` e `incluir`, e carrega o arquivo de novo para cada teste. Conta as instruções de cada chamada se o
-- Lua tem a biblioteca `debug`, e para na que passa do teto. Não faz o de `repetir`, e as partidas não vão ao disco.
local FOLDER, FILES, MOST = "demos/empurra-caixas/", {"testes/rules.lua", "testes/reader.lua", "testes/levels.lua"}, 800000

-- Um mundo por teste: cada arquivo roda uma vez por ambiente.
local function world()
  local found, done = {}, {}
  local env = setmetatable({}, {__index = _G})
  function env.teste(name, run) found[#found + 1] = {name = name, run = run} end
  function env.incluir(file, inside)
    inside = inside or env
    done[inside] = done[inside] or {}
    if done[inside][file] == nil then done[inside][file] = assert(loadfile(FOLDER .. file, "t", inside))() end
    return done[inside][file]
  end
  return env, found
end

-- Roda em pedaços: cada `coroutine.yield()` é uma chamada nova, e a conta recomeça.
local function in_slices(run)
  local thread = coroutine.create(run)
  while coroutine.status(thread) ~= "dead" do
    if debug then debug.sethook(thread, function() error("passou de " .. MOST .. " instruções numa chamada", 2) end, "", MOST) end
    local ok, why = coroutine.resume(thread)
    if not ok then return false, why end
  end
  return true
end

local ran, fell = 0, 0
for _, file in ipairs(FILES) do
  print(file)
  local number, there = 1, true
  while there do
    local env, found = world()
    local ok, why = in_slices(function() assert(loadfile(FOLDER .. file, "t", env))() end)
    there = not ok or found[number] ~= nil
    if there then
      if ok then ok, why = in_slices(found[number].run) end
      print((ok and "  ok    " or "  CAIU  ") .. (found[number] and found[number].name or "não carregou") .. (ok and "" or "\n        " .. tostring(why)))
      ran, fell, there = ran + 1, fell + (ok and 0 or 1), found[number] ~= nil
      number = number + 1
    end
  end
end
print(ran .. " testes, " .. fell .. (fell == 1 and " caiu" or " caíram"))
if fell > 0 then error("algum teste caiu", 0) end
