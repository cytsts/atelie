-- SPDX-License-Identifier: MIT
-- A máquina: acha o que tem de achar, gasta só o que lhe dão, não mexe na partida e pensa em fatias.
local check = incluir("testes/apoio/comum.lua")
local Chess, Machine = incluir("regras/notation.lua"), incluir("regras/machine.lua")
local equal, position, play = check.equal, check.position, check.play

local function best(fen, budget)
  local s = position(fen)
  return Chess.write_move(s, check.move(s, budget))
end

teste("acha o mate e a peça de graça", function()
  for level, budget in ipairs(Machine.Levels) do
    equal(best("6k1/5ppp/8/8/8/8/8/R6K w - - 0 1", budget), "Ra8#", "mate em um, nível " .. level)
    equal(best("7k/8/8/3q4/4P3/8/8/K7 w - - 0 1", budget), "exd5", "dama de graça, nível " .. level)
  end
  local thinking = Machine.start(position("7k/8/8/8/8/8/R7/1R5K w - - 0 1"), 6000)
  check.think(thinking)
  equal(thinking.score, 30000 - 3, "mate em dois: três meios lances")
  equal(best("k7/8/8/3p4/4p3/8/8/K2Q4 w - - 0 1", 600), "Qxd5+", "toma o peão que o outro não defende")
end)

teste("dá mate em vez de afogar", function()
  equal(best("7k/8/5KQ1/8/8/8/8/8 w - - 0 1", 600):find("#", 1, true) ~= nil, true, "com a dama")
end)

teste("as duas cores valem o mesmo", function()
  local mirrored = {
    {"4k3/8/8/3p4/8/2N5/8/4K3 w - - 0 1", "4k3/8/2n5/8/3P4/8/8/4K3 b - - 0 1"},
    {"r3k3/pp6/8/8/8/8/PPP5/2KR4 b - - 0 1", "2kr4/ppp5/8/8/8/8/PP6/R3K3 w - - 0 1"},
  }
  for _, two in ipairs(mirrored) do equal(Machine.value(position(two[1])), Machine.value(position(two[2])), two[1]) end
  equal(Machine.value(Chess.read_position()), 0, "no começo ninguém está na frente")
end)

teste("gasta só as contas que recebe, e repete o lance", function()
  local s = position(check.known[2][1])
  for _, budget in ipairs{1, 60, 600, 6000} do
    local first, second = Machine.start(s, budget), Machine.start(s, budget)
    local move = check.think(first)
    equal(first.nodes <= budget + 1, true, "gastou " .. first.nodes .. " de " .. budget)
    local again
    repeat
      coroutine.yield()
      again = Machine.continue(second, 7)
      if s.count > 0 then equal(s.count, 0, "mexeu na partida no meio da conta") break end
    until again ~= nil
    equal(again, move, "em fatias de sete, o mesmo lance")
    equal(second.nodes, first.nodes, "e as mesmas contas")
  end
  equal(Chess.write_position(s), check.known[2][1], "a partida ficou como estava")
  equal(s.count, 0, "sem lance a mais")
end)

teste("partida acabada não tem lance", function()
  equal(Machine.think(position("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1"), 60), false, "afogado")
  equal(Machine.think(position("R5k1/5ppp/8/8/8/8/8/K7 b - - 0 1"), 60), false, "mate")
  equal(Machine.think(position("7k/8/8/8/8/8/8/KB6 w - - 0 1"), 60), false, "falta de peças")
  equal(Machine.think(position("7k/8/8/8/8/8/8/KR6 w - - 100 80"), 60), false, "cinquenta lances")
  equal(Machine.think(position("7k/8/8/8/8/8/8/KR6 w - - 99 80"), 60) ~= false, true, "um meio lance antes dos cinquenta, ainda joga")
  local s = play(Chess.read_position(), "Nf3 Nf6 Ng1 Ng8 Nf3 Nf6 Ng1")
  equal(Machine.think(s, 60) ~= false, true, "antes da terceira vez, ainda joga")
  equal(Machine.think(play(s, "Ng8"), 60), false, "repetição")
  local thinking = Machine.start(position("7k/8/8/8/8/8/r7/1q5K w - - 0 1"), 6000)
  Machine.continue(thinking, math.huge)
  equal(thinking.nodes, 0, "sem escolha, não pensa")
end)

teste("gravar no meio, abrir, e a máquina dá o mesmo lance", function()
  -- Um campo da cena guarda número como double: o inteiro tem de ir e voltar sem perder algarismo.
  local function through_double(saved)
    local moves = {}
    for i, move in ipairs(saved.moves) do
      equal(math.type(move), "integer", "lance guardado " .. i)
      equal(move < 1 << 53 and math.tointeger(move + 0.0), move, "lance guardado " .. i .. ", como double")
      moves[i] = move + 0.0
    end
    return {start = saved.start, moves = moves}
  end
  local function same(s, what)
    for level, budget in ipairs(Machine.Levels) do
      local thinking = Machine.start(s, budget)
      Machine.continue(thinking, 7)                         -- grava com a máquina no meio da conta
      local again = assert(Chess.load(through_double(Chess.save(s))))
      local move, other = check.think(thinking), Machine.start(again, budget)
      local got = check.think(other, 30)
      equal(got, move, what .. ", nível " .. level .. ", em fatias")
      equal(other.nodes, thinking.nodes, what .. ", nível " .. level .. ", as mesmas contas")
      if level == 1 then equal(Machine.think(again, budget), move, what .. ", de uma vez") end  -- as contas dos outros não cabem numa chamada
      equal(math.type(again.moves[1]), "integer", "o lance aberto volta a ser inteiro")
    end
  end
  -- Aqui o lance depende do que já passou: só com a posição, sem os lances, a máquina repetiria Nc3.
  local s = play(Chess.read_position(), "Nc3 Nf6 Nb1 Ng8")
  equal(check.move(s, 600) ~= check.move(position(Chess.write_position(s)), 600), true, "a história pesa nesta posição")
  same(s, "depois de voltar ao começo")
  s = Chess.read_position()
  for _ = 1, 40 do Chess.make(s, check.move(s, 60)) end
  same(s, "no meio de uma partida")
  same(play(position("7k/P7/8/8/8/8/8/K7 w - - 0 1"), "a8=R+ Kg7"), "depois de uma promoção")
end)

teste("uma fatia cabe no teto de instruções de um script, e a memória também", function()
  local most, slices, taken = 0, 0, {}
  for i = 1, 6 do taken[i] = ("x"):rep(8 << 20) end         -- 48 MB ocupados: a máquina cabe no que sobra dos 64, com as regras e este teste
  for _, one in ipairs(check.known) do
    check.think(Machine.start(position(one[1]), 6000), 50, function(spent) most, slices = math.max(most, spent), slices + 1 end)
  end
  dizer(("fatia de 50 contas: até %d mil instruções, em %d fatias"):format(most // 1000, slices))
  equal(most < 500000, true, "metade do teto de um milhão")
  equal(#taken, 6, "a memória ocupada")
end)
