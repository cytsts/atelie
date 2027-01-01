-- SPDX-License-Identifier: MIT
-- A máquina das damas dentro do teto de instruções que o jogo tem por chamada: pensa aos poucos, um tanto em cada passo, e não mexe em nada de fora.
local before = {}
for name in pairs(_G) do before[name] = true end
local draughts = load(arquivo("regras/damas.lua"), "=damas.lua")()
local machine = load(arquivo("regras/maquina.lua"), "=maquina.lua")()(draughts)
for name in pairs(_G) do if not before[name] then error("as regras criaram o nome global " .. name) end end

local function dice(seed)                                   -- o sorteio vem de fora: aqui, uma conta simples que se repete
  return function(n)
    seed = (seed * 1103515245 + 12345) % 2147483648
    return seed // 65536 % n + 1
  end
end

local STRONG, SLICE = machine.LEVELS[#machine.LEVELS], 500
local game, steps = draughts.new("W:Wa1,c1,Ke1:Bb6,f8,h8,Kg7"), 0
local board = table.concat(game.board, " ")
local think = machine.thinking(game, STRONG, dice(7))
local plies = 0
function passo()
  if think then
    steps = steps + 1
    local move = think(SLICE)
    if table.concat(game.board, " ") ~= board then error("pensar mexeu na partida") end
    if not move then return end
    if steps < 3 then error("o nível mais forte acabou em " .. steps .. " passos: não pensou aos poucos") end
    draughts.play(game, move)
    think, game = nil, draughts.new()
    return
  end
  if plies < 30 and not draughts.outcome(game) then         -- um lance por passo: de uma vez e aos poucos, tem de ser o mesmo
    plies = plies + 1
    local whole = machine.choose(game, 300, dice(plies))
    local again, move = machine.thinking(game, 300, dice(plies)), nil
    while not move do move = again(37) end
    if draughts.text(move) ~= draughts.text(whole) then error("aos poucos deu " .. draughts.text(move) .. ", e de uma vez, " .. draughts.text(whole)) end
    draughts.play(game, move)
    return
  end
  if machine.choose(draughts.new("W:Wg3,f2:Bh4"), 40, dice(1)) == nil then error("sem lance, e havia") end
  if machine.choose(draughts.new("B:Wg3,f2:Bh4"), 40, dice(1)) ~= nil then error("inventou lance para quem está trancado") end
  dizer("máquina: " .. steps .. " passos de " .. SLICE .. " contas no teto do jogo, e o mesmo lance de uma vez ou aos poucos em " .. plies .. " posições")
  fim()
end
