-- SPDX-License-Identifier: MIT
-- O teste demorado das damas: a contagem publicada com os caminhos repetidos, feita pelo segundo gerador, e cem partidas entre cada dois níveis.
local draughts = load(arquivo("regras/rules.lua"), "=rules.lua")()
local machine = load(arquivo("regras/machine.lua"), "=machine.lua")()(draughts)
local checker = load(arquivo("testes/conferidor.lua"), "=conferidor.lua")()

local DUPLICATES = {7, 49, 302, 1469, 7473, 37628, 187302, 907836}  -- da mesma fonte de contagem.lua: seis tomadas têm dois caminhos
for depth, wanted in ipairs(DUPLICATES) do
  local got = checker.count(checker.grid(draughts.new().board), "w", depth)
  if got ~= wanted then error("segundo gerador, profundidade " .. depth .. ": " .. got .. ", e a publicada é " .. wanted, 0) end
end
dizer("segundo gerador: igual à publicada, com caminhos repetidos, até a profundidade " .. #DUPLICATES)

local function dice(seed)
  return function(n)
    seed = (seed * 1103515245 + 12345) % 2147483648
    return seed // 65536 % n + 1
  end
end
-- Cem partidas, trocando de lado. Vitória vale um ponto e empate, meio (docs/demos.md).
for level = 2, #machine.LEVELS do
  local wins, draws = 0, 0
  for round = 1, 100 do
    local game, random, strong = draughts.new(), dice(round * 7919), round % 2 == 1 and 1 or -1
    local winner
    repeat
      draughts.play(game, machine.choose(game, machine.LEVELS[game.turn == strong and level or level - 1], random))
      winner = draughts.outcome(game)
    until winner
    if winner == strong then wins = wins + 1 elseif winner == 0 then draws = draws + 1 end
  end
  local points = wins + draws / 2
  dizer("nível " .. level .. " contra o " .. level - 1 .. ": " .. points .. " pontos, com " .. wins .. " vitórias, " .. draws .. " empates e " .. 100 - wins - draws .. " derrotas")
  if points < 60 then error("o nível " .. level .. " fez menos de 60 pontos", 0) end
end
fim()
