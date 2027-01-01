-- SPDX-License-Identifier: MIT
-- O mundo de verdade, lido dos mesmos textos que o jogo lê.
local rooms = incluir("regras/rooms.lua")
return rooms.load(ler_texto("salas/mundo.txt"), function(id) return ler_texto("salas/" .. id .. ".txt") end)
