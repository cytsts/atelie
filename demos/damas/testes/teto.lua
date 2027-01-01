-- SPDX-License-Identifier: MIT
-- A máquina das damas dentro do teto de instruções por chamada: pensa aos poucos, um tanto em cada passo, e não mexe em nada de fora.
local before = {}
for name in pairs(_G) do before[name] = true end
local help = incluir("testes/apoio/comum.lua")
local draughts, machine = help.rules, help.machine

teste("as regras não criam nome global", function()
  for name in pairs(_G) do if not before[name] then error("as regras criaram o nome global " .. name) end end
end)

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

-- A partida mais comprida que se aceita, toda legal: as damas passeiam, e uma pedra só anda quando a conta de empate está para acabar. Um
-- meio-lance por passo; quando só resta tomar ou empatar, volta quarenta e tenta outro caminho.
local long, seed, saved, reading, longest = assert(draughts.new("W:Wa1,b2,a3,c1,d2,Ke1,Kg1:Bh8,g7,h6,f8,e7,Kd8,Kb8")), 1, nil, nil, nil
local tries = 0
local function stretch()
  tries = tries + 1
  if tries > 5000 then error("não achou uma partida de " .. draughts.LONGEST .. " meios-lances") end
  local best, most, luck
  for _, move in ipairs(draughts.moves(long)) do
    if not move.taken then
      local king = math.abs(long.board[move.from]) == 2
      assert(draughts.play(long, move))
      local _, why = draughts.outcome(long)
      local bad = why and why ~= "too_long" or draughts.moves(long).most > 0
      draughts.undo(long)
      luck, seed = draughts.draw(seed, 50)
      local worth = luck + (king == (long.kings_only < 28) and 100 or 0)
      if not bad and (not best or worth > most) then best, most = move, worth end
    end
  end
  if best then assert(draughts.play(long, best)) else for _ = 1, 40 do draughts.undo(long) end end
end

-- Gravar e refazer essa partida, cada coisa numa chamada, e recusar a que tem um meio-lance a mais.
local function keep()
  if not saved then
    saved = assert(draughts.record(long))
    local lent = table.move(saved, 1, #saved, 1, {})
    reading = draughts.replaying(lent)
    for i = 3, #lent do lent[i] = "a1-h8" end               -- quem emprestou a lista mexe nela, e a leitura não muda
    return
  end
  if not longest then
    local game, wrong = reading(draughts.SLICE)
    if game == nil then return end
    longest = assert(game, wrong)
    return
  end
  if table.concat(draughts.record(longest), " ") ~= table.concat(saved, " ") then error("a partida refeita é outra") end
  local next_move = draughts.moves(longest)[1]
  local winner, how = draughts.outcome(longest)
  if winner ~= 0 or how ~= "too_long" then error("no tamanho máximo a partida acaba empatada: " .. tostring(winner) .. ", " .. tostring(how)) end
  local last = longest.log[#longest.log].move
  draughts.undo(longest)
  if draughts.outcome(longest) then error("a partida acabou antes do tamanho máximo") end
  assert(draughts.play(longest, last))
  local function refused(what, done, why)
    if done ~= false or not tostring(why):find("tamanho máximo") then error(what .. " aceitou a partida comprida demais: " .. tostring(why)) end
  end
  refused("play", draughts.play(longest, next_move))
  saved[#saved + 1] = draughts.text(next_move)
  refused("replay", draughts.replaying(saved)(1))
  longest.log[#longest.log + 1] = longest.log[1]
  refused("record", draughts.record(longest))
  dizer("partida de " .. draughts.LONGEST .. " meios-lances: gravada numa chamada e refeita de " .. draughts.SLICE .. " em " .. draughts.SLICE .. ", dentro do teto")
  long = nil
end

teste("a máquina pensa dentro do teto, nos três níveis", function()
  help.steps(function()
    measure()
    return level > #machine.LEVELS
  end)
  if most_steps < 3 then error("o nível mais forte acabou em " .. most_steps .. " passos: não pensou aos poucos") end
  dizer("máquina: " .. total .. " passos de " .. machine.SLICE .. " contas dentro do teto")
end)

teste("a partida mais comprida se grava e se refaz dentro do teto, e uma maior é recusada", function()
  help.steps(function()
    stretch()
    return #long.log >= draughts.LONGEST
  end)
  help.steps(function()
    keep()
    return not long
  end)
end)

teste("de uma vez ou aos poucos, o lance é o mesmo", function()
  local game, compared = draughts.new(), 0
  help.steps(function()
    compared = compared + 1
    local whole, wanted = machine.choose(game, 100, compared)
    local again, move, after = machine.thinking(game, 100, compared), nil, nil
    while not move do move, after = again(37) end
    if after ~= wanted then error("aos poucos, a semente seguinte foi outra") end
    if draughts.text(move) ~= draughts.text(whole) then error("aos poucos deu " .. draughts.text(move) .. ", e de uma vez, " .. draughts.text(whole)) end
    assert(draughts.play(game, move))
    return compared == 30 or draughts.outcome(game)
  end)
  if compared < 20 then error("a partida acabou cedo: " .. compared .. " posições") end
end)

teste("só quem tem lance joga", function()
  if machine.choose(draughts.new("W:Wg3,f2:Bh4"), 40, 1) == nil then error("sem lance, e havia") end
  if machine.choose(draughts.new("B:Wg3,f2:Bh4"), 40, 1) ~= nil then error("inventou lance para quem está trancado") end
end)
