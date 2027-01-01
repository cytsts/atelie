-- SPDX-License-Identifier: MIT
local games = incluir("testes/apoio/partidas.lua")

teste("em mil partidas, a soma e os pontos são sempre os devidos", function() games.check_sums(1000) end)

teste("o movimento, refeito à mão em quarenta partidas, dá a mesma mesa; e a partida de antes não muda", function() games.check_motion(40) end)

teste("a partida gravada no meio continua igual em vinte, com o recorde", function() games.check_saved(20) end)
