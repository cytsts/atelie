-- SPDX-License-Identifier: MIT
-- A máquina: acha o que tem de achar, gasta só o que lhe dão, não mexe na partida e pensa em fatias.
local function best(fen, budget)
  local s = position(fen)
  return Chess.write_move(s, Machine.think(s, budget))
end
test("acha o mate e a peça de graça", function()
  for level, budget in ipairs(Machine.Levels) do
    equal(best("6k1/5ppp/8/8/8/8/8/R6K w - - 0 1", budget), "Ra8#", "mate em um, nível " .. level)
    equal(best("7k/8/8/3q4/4P3/8/8/K7 w - - 0 1", budget), "exd5", "dama de graça, nível " .. level)
  end
  local thinking = Machine.start(position("7k/8/8/8/8/8/R7/1R5K w - - 0 1"), 6000)
  Machine.continue(thinking, math.huge)
  equal(thinking.score, 30000 - 3, "mate em dois: três meios lances")
  equal(best("k7/8/8/3p4/4p3/8/8/K2Q4 w - - 0 1", 600), "Qxd5+", "toma o peão que o outro não defende")
end)
test("dá mate em vez de afogar", function()
  equal(best("7k/8/5KQ1/8/8/8/8/8 w - - 0 1", 600):find("#", 1, true) ~= nil, true, "com a dama")
end)
test("as duas cores valem o mesmo", function()
  local mirrored = {
    {"4k3/8/8/3p4/8/2N5/8/4K3 w - - 0 1", "4k3/8/2n5/8/3P4/8/8/4K3 b - - 0 1"},
    {"r3k3/pp6/8/8/8/8/PPP5/2KR4 b - - 0 1", "2kr4/ppp5/8/8/8/8/PP6/R3K3 w - - 0 1"},
  }
  for _, two in ipairs(mirrored) do equal(Machine.value(position(two[1])), Machine.value(position(two[2])), two[1]) end
  equal(Machine.value(Chess.read_position()), 0, "no começo ninguém está na frente")
end)
test("gasta só as contas que recebe, e repete o lance", function()
  local s = position(Known[2][1])
  for _, budget in ipairs{1, 60, 600, 6000} do
    local first, second = Machine.start(s, budget), Machine.start(s, budget)
    local move = Machine.continue(first, math.huge)
    equal(first.nodes <= budget + 1, true, "gastou " .. first.nodes .. " de " .. budget)
    local again
    repeat
      again = Machine.continue(second, 7)
      if s.count > 0 then equal(s.count, 0, "mexeu na partida no meio da conta") break end
    until again ~= nil
    equal(again, move, "em fatias de sete, o mesmo lance")
    equal(second.nodes, first.nodes, "e as mesmas contas")
  end
  equal(Chess.write_position(s), Known[2][1], "a partida ficou como estava")
  equal(s.count, 0, "sem lance a mais")
end)
test("partida acabada não tem lance", function()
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
test("gravar no meio, abrir, e a máquina dá o mesmo lance", function()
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
      local move, other = Machine.continue(thinking, math.huge), Machine.start(again, budget)
      local got
      repeat got = Machine.continue(other, 50) until got ~= nil
      equal(got, move, what .. ", nível " .. level .. ", em fatias")
      equal(other.nodes, thinking.nodes, what .. ", nível " .. level .. ", as mesmas contas")
      equal(Machine.think(again, budget), move, what .. ", nível " .. level .. ", de uma vez")
      equal(math.type(again.moves[1]), "integer", "o lance aberto volta a ser inteiro")
    end
  end
  -- Aqui o lance depende do que já passou: só com a posição, sem os lances, a máquina repetiria Nc3.
  local s = play(Chess.read_position(), "Nc3 Nf6 Nb1 Ng8")
  equal(Machine.think(s, 600) ~= Machine.think(position(Chess.write_position(s)), 600), true, "a história pesa nesta posição")
  same(s, "depois de voltar ao começo")
  s = Chess.read_position()
  for _ = 1, 40 do Chess.make(s, Machine.think(s, 60)) end
  same(s, "no meio de uma partida")
  same(play(position("7k/P7/8/8/8/8/8/K7 w - - 0 1"), "a8=R+ Kg7"), "depois de uma promoção")
end)
test("uma fatia cabe no teto de instruções de um script, e a memória também", function()
  local most, slices, memory = 0, 0, 0
  for _, one in ipairs(Known) do
    local thinking, move = Machine.start(position(one[1]), 6000), nil
    repeat
      local before = instructions()
      move = Machine.continue(thinking, 50)
      most, slices = math.max(most, instructions() - before), slices + 1
      memory = math.max(memory, collectgarbage("count") / 1024)
    until move ~= nil
  end
  print(("  fatia de 50 contas: até %d mil instruções, em %d fatias; memória: até %.1f MB"):format(most // 1000, slices, memory))
  equal(most < 500000, true, "metade do teto de um milhão")
  equal(memory < 16, true, "um quarto do teto de 64 MB")
end)
finish()
