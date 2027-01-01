-- SPDX-License-Identifier: MIT
-- Cem partidas entre cada nível e o de baixo: cinquenta começos sorteados, cada um jogado dos dois lados. Pede 60 pontos.
local number = 20270101
local function opening()                                    -- seis lances ao acaso, para as partidas não serem todas iguais
  local s = Chess.read_position()
  for _ = 1, 6 do
    local moves = Chess.moves(s)
    number = (number * 16807) % 2147483647
    Chess.make(s, moves[number % #moves + 1])
  end
  return Chess.status(s) == "playing" and s or opening()
end

for level = 2, #Machine.Levels do
  test(("nível %d contra o %d"):format(level, level - 1), function()
    local wins, draws, losses, moves = 0, 0, 0, 0
    for _ = 1, 50 do
      local start = opening()
      for side = -1, 1, 2 do                                -- o lado do nível de cima
        local s = Chess.copy(start)
        while Chess.status(s) == "playing" do
          Chess.make(s, Machine.think(s, Machine.Levels[s.turn == side and level or level - 1]))
        end
        moves = moves + s.count
        if Chess.status(s) ~= "mate" then draws = draws + 1 elseif s.turn == side then losses = losses + 1 else wins = wins + 1 end
      end
    end
    local points = wins + draws / 2
    print(("  %.1f pontos: %d vitórias, %d empates, %d derrotas; %d meios lances por partida"):format(points, wins, draws, losses, moves // 100))
    equal(points >= 60, true, "pelo menos 60 pontos")
  end)
end
finish()
