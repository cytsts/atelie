-- SPDX-License-Identifier: MIT
-- Gravar no meio, abrir e jogar até o fim dá no mesmo que não parar, nos três níveis, também quando a máquina estava no meio da conta.
local help = incluir("testes/apoio/comum.lua")
local draughts, machine = help.rules, help.machine

-- A partida em texto, com as chaves em ordem. Recusa o que não se grava, e o inteiro que perderia o fim no double em que o Ateliê grava.
local function text(value)
  local kind = math.type(value) or type(value)
  if kind == "string" then return string.format("%q", value) end
  if kind == "integer" and (math.tointeger(value + 0.0) ~= value or math.abs(value) >= 1 << 53) then error("não cabe num double: " .. value) end
  if kind == "integer" or kind == "boolean" then return tostring(value) end
  if kind ~= "table" then error("não se grava: " .. kind) end
  local names, parts = {}, {}
  for name in pairs(value) do names[#names + 1] = name end
  table.sort(names, function(a, b) return tostring(a) < tostring(b) end)
  for i, name in ipairs(names) do parts[i] = "[" .. text(name) .. "]=" .. text(value[name]) end
  return "{" .. table.concat(parts, ",") .. "}"
end

-- Joga daqui até o fim, pensando de uma vez ou, com `slice`, aos poucos. `watch(game, thinking)` olha a partida no meio de cada conta e depois
-- de cada lance. Nada se guarda fora da partida.
local function finish(game, counts, slice, watch)
  while not draughts.outcome(game) do
    local move, after
    if slice then
      local think = machine.thinking(game, counts, game.machine_seed)
      repeat
        move, after = think(slice)
        if not after and watch then watch(game, true) end
        coroutine.yield()
      until after
    else
      move, after = machine.choose(game, counts, game.machine_seed)
    end
    game.machine_seed = after
    assert(draughts.play(game, move))
    coroutine.yield()
    if watch then watch(game, false) end
  end
  return text(game)
end

teste("gravar, abrir e jogar até o fim dá no mesmo que não parar, nos três níveis", function()
  for level, rounds in ipairs{20, 10, 2} do
    local counts, compared = machine.LEVELS[level], 0
    for seed = 1, rounds do
      local saved = {}
      local ended = finish(draughts.new(nil, seed), counts, math.min(counts // 3, machine.SLICE), function(game, thinking)
        local plies = #game.log
        if plies >= 9 and thinking and not saved[1] then saved[1] = text(game) end      -- no meio da conta
        if plies == 14 and not thinking then saved[2], saved[3] = text(game), text(draughts.record(game)) end
      end)
      for i = 1, 3 do
        local game = load("return " .. saved[i])()
        if i == 3 then game = assert(draughts.replay(game)) end
        if finish(game, counts, i == 2 and 250 or level == 3 and 150 or nil) ~= ended then  -- o do nível forte não cabe numa chamada
          error("nível " .. level .. ", semente " .. seed .. ", gravada " .. i .. ": a partida tomou outro rumo", 0)
        end
        compared = compared + 1
      end
    end
    dizer("gravar e abrir no nível " .. level .. ": " .. compared .. " partidas até o fim")
  end
end)
