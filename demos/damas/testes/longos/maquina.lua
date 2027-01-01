-- SPDX-License-Identifier: MIT
-- Os testes demorados das damas: a contagem publicada com os caminhos repetidos, feita pelo segundo gerador, e as partidas entre cada dois níveis.
local help = incluir("testes/apoio/comum.lua")
local draughts, machine = help.rules, help.machine
local checker = incluir("testes/apoio/conferidor.lua")

local DUPLICATES = {7, 49, 302, 1469, 7473, 37628, 187302, 907836}  -- da mesma fonte de contagem.lua: seis tomadas têm dois caminhos
teste("o segundo gerador bate com a contagem publicada com caminhos repetidos", function()
  for depth, wanted in ipairs(DUPLICATES) do
    local got = checker.count(checker.grid(draughts.new().board), "w", depth)
    if got ~= wanted then error("segundo gerador, profundidade " .. depth .. ": " .. got .. ", e a publicada é " .. wanted, 0) end
  end
  dizer("segundo gerador: igual à publicada, com caminhos repetidos, até a profundidade " .. #DUPLICATES)
end)

local GAMES = 40                                            -- cabem em um minuto. Com 100, são as do README, em dois minutos e meio: rode assim ao mexer na máquina
-- Trocando de lado. Vitória vale um ponto e empate, meio (docs/demos.md).
teste("cada nível faz pelo menos 60 pontos em cem contra o de baixo", function()
  for level = 2, #machine.LEVELS do
    local wins, draws = 0, 0
    for round = 1, GAMES do
      local game, strong = draughts.new(nil, round), round % 2 == 1 and 1 or -1
      local winner, move
      repeat
        move, game.machine_seed = help.think(game, machine.LEVELS[game.turn == strong and level or level - 1])
        assert(draughts.play(game, move))
        winner = draughts.outcome(game)
      until winner
      if winner == strong then wins = wins + 1 elseif winner == 0 then draws = draws + 1 end
    end
    local points = (wins + draws / 2) * 100 / GAMES
    dizer("nível " .. level .. " contra o " .. level - 1 .. ": " .. points .. " pontos em cem, com " .. wins .. " vitórias, " .. draws .. " empates e " .. GAMES - wins - draws .. " derrotas")
    if points < 60 then error("o nível " .. level .. " fez menos de 60 pontos", 0) end
  end
end)
