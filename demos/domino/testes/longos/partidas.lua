-- SPDX-License-Identifier: MIT
local games = incluir("testes/apoio/partidas.lua")

teste("em mil partidas, cada pedra aparece uma vez, a mesa encaixa e os pontos são os devidos", function() games.check(1000) end)
