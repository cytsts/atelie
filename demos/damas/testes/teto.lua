-- SPDX-License-Identifier: MIT
-- A máquina das damas dentro do teto de instruções por chamada: pensa aos poucos, um tanto em cada passo, e não mexe em nada de fora. Quem
-- impõe o teto é o rodar.sh: o do Ateliê é de um milhão, e aqui são 800 mil, para sobrar o que a tela gasta.
local before = {}
for name in pairs(_G) do before[name] = true end
local draughts = load(arquivo("regras/rules.lua"), "=rules.lua")()
local machine = load(arquivo("regras/machine.lua"), "=machine.lua")()(draughts)
for name in pairs(_G) do if not before[name] then error("as regras criaram o nome global " .. name) end end

-- Posições para medir, e quantos lances jogar em cada uma. As de 12 damas de cada lado não acontecem num jogo: são as que mais gastam.
local CASES = {
  {nil, 60}, {"W:Wa1,c1,Ke1:Bb6,f8,h8,Kg7", 20}, {"W:WKb8,Kd8,a3:BKg1,Kh2,h6", 20},
  {"W:WKa3,Kh8,Kg5,Kg3,Kf8,Kd6,Kd4,Kc1,Kc7,Kb4,Kc3,Kh6:BKg1,Ka5,Ke5,Ke1,Kh2,Ke3,Ka7,Kf6,Kd8,Kb2,Ka1,Kb6", 6},
  {"W:WKb8,Kb6,Kf4,Kc1,Kg5,Ka3,Kg1,Ka7,Ke5,Kh4,Kc3,Ka5:BKd2,Kf2,Kh6,Kc5,Kb2,Kd8,Kc7,Ke3,Kf8,Ke7,Kh8,Kg7", 6},
}
local level, case, game, plies, think, board = 1, 1, nil, 0, nil, nil
local steps, most_steps, total = 0, 0, 0

-- Um passo do jogo: um tanto da conta e, quando o lance sai, a jogada, o fim da partida e os lances do outro, tudo na mesma chamada.
local function measure()
  if not game then game, plies = assert(draughts.new(CASES[case][1], 7)), 0 end
  if not think then
    think, board, steps = machine.thinking(game, machine.LEVELS[level], game.machine_seed), table.concat(game.board, " "), 0
  end
  steps, total = steps + 1, total + 1
  local move, after = think(machine.SLICE)
  if not after then
    if table.concat(game.board, " ") ~= board then error("pensar mexeu na partida") end
    return
  end
  most_steps = math.max(most_steps, steps)
  game.machine_seed, think = after, nil
  assert(draughts.play(game, move))
  plies = plies + 1
  if draughts.outcome(game) or #draughts.moves(game) == 0 or plies == CASES[case][2] then
    game, case = nil, case + 1
    if case > #CASES then level, case = level + 1, 1 end
  end
end

local compared = 0
function passo()
  if level <= #machine.LEVELS then return measure() end
  if most_steps < 3 then error("o nível mais forte acabou em " .. most_steps .. " passos: não pensou aos poucos") end
  game = game or draughts.new()
  if compared < 30 and not draughts.outcome(game) then      -- um lance por passo: de uma vez e aos poucos, tem de ser o mesmo
    compared = compared + 1
    local whole, wanted = machine.choose(game, 100, compared)
    local again, move, after = machine.thinking(game, 100, compared), nil, nil
    while not move do move, after = again(37) end
    if after ~= wanted then error("aos poucos, a semente seguinte foi outra") end
    if draughts.text(move) ~= draughts.text(whole) then error("aos poucos deu " .. draughts.text(move) .. ", e de uma vez, " .. draughts.text(whole)) end
    draughts.play(game, move)
    return
  end
  if machine.choose(draughts.new("W:Wg3,f2:Bh4"), 40, 1) == nil then error("sem lance, e havia") end
  if machine.choose(draughts.new("B:Wg3,f2:Bh4"), 40, 1) ~= nil then error("inventou lance para quem está trancado") end
  dizer("máquina: " .. total .. " passos de " .. machine.SLICE .. " contas dentro do teto, nos três níveis, e o mesmo lance de uma vez ou aos poucos em " .. compared .. " posições")
  fim()
end
