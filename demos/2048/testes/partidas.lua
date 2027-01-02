-- SPDX-License-Identifier: MIT
-- Partidas inteiras, com lances sorteados. As muitas estão em longos/partidas.lua.
local help = incluir("testes/apoio/comum.lua")
local games = incluir("testes/apoio/partidas.lua")
local rules, same = help.rules, help.same

teste("em cem partidas, a soma e os pontos são sempre os devidos", function() games.check_sums(100) end)

teste("o sorteio responde sempre igual, e como o das outras demos", function()
  local seed, got = 2027, {}
  for i = 1, 3 do got[i], seed = rules.draw(seed, 1000000) end
  same({got, seed}, {{735357, 679770, 663499}, 1808887718050858})
end)

teste("o movimento, refeito à mão, dá a mesma mesa; e a partida de antes não muda", function() games.check_motion(8) end)

teste("desfazer devolve tudo de antes, e refazer o lance sorteia a mesma peça", function()
  for number = 1, 40 do
    games.play(number, function(game, direction, after)
      local back = assert(rules.undo(after))
      same({back.cells, back.score, back.best, back.won, back.seed}, {game.cells, game.score, game.best, game.won, game.seed})
      local again = rules.slide(back, direction)
      same({again.cells, again.score, again.best, again.won, again.seed}, {after.cells, after.score, after.best, after.won, after.seed})
    end)
  end
end)

teste("a partida gravada no meio continua igual, com o recorde", function() games.check_saved(4) end)

teste("a mesma semente dá a mesma partida, aqui e em toda máquina", function()
  same(games.play(2048), games.play(2048))
  local game = games.play(2048)
  same({game.cells, game.score, game.seed}, {{2, 8, 4, 2, 32, 16, 8, 4, 2, 32, 16, 8, 8, 128, 32, 16}, 1296, 3402259283883810})
end)
