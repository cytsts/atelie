-- SPDX-License-Identifier: MIT
-- Cada regra, em fase pequena escrita aqui.
local help = incluir("testes/apoio/common.lua")
local rules, same, play = help.rules, help.same, help.play

-- As casas da pequena: a pessoa na 9, a caixa na 11 e o lugar na 13.
local function small() return help.level("#######", "#@ $ .#", "#######") end

local function refused(why, game, motion)
  assert(game == nil, "devia ser recusado")
  same(motion, why)
end

teste("andar muda a pessoa, conta um passo e não muda a partida de antes", function()
  local level = small()
  local game = rules.new_game(level)
  local before = help.text(game)
  local after, motion = rules.move(level, game, "right")
  same(motion, {from = 9, to = 10, solved = false})
  same({after.player, after.boxes, after.moves, rules.steps(after), rules.pushes(after)}, {10, {11}, "r", 1, 0})
  rules.move(level, after, "right")
  same(help.text(game), before, "a partida de antes mudou")
  same(after.boxes, {11}, "a partida de antes mudou")
end)

teste("as quatro direções, andando e empurrando", function()
  local level = help.level("#######", "#  .  #", "#  $  #", "#.$@$.#", "#  $  #", "#  .  #", "#######")
  for direction, want in pairs({left = {24, 23, "L"}, right = {26, 27, "R"}, up = {18, 11, "U"}, down = {32, 39, "D"}}) do
    local game, motion = rules.move(level, rules.new_game(level), direction)
    same({game.player, motion.box.to, game.moves}, want, direction)
  end
  local open_level = help.level("#####", "#   #", "# @ #", "#   #", "#$. #", "#####")
  for direction, to in pairs({left = 12, right = 14, up = 8, down = 18}) do
    same(rules.move(open_level, rules.new_game(open_level), direction).player, to, direction)
  end
end)

teste("a distância até a casa do lado serve para o nome do lado e para a letra do passo", function()
  local level = help.level("#####", "#@$.#", "#####")
  for name, want in pairs({left = -1, right = 1, up = -5, down = 5, l = -1, R = 1, U = -5, d = 5}) do same(rules.distance(level, name), want, name) end
end)

teste("empurrar leva a caixa, conta passo e empurrão, e acaba a fase no lugar", function()
  local level = small()
  local seen = {}
  local game = play(level, rules.new_game(level), "rrr", function(_, motion) seen[#seen + 1] = motion end)
  same(seen[2], {from = 10, to = 11, box = {index = 1, from = 11, to = 12, stuck = false}, solved = false})
  same(seen[3], {from = 11, to = 12, box = {index = 1, from = 12, to = 13, stuck = false}, solved = true})
  same({game.moves, rules.steps(game), rules.pushes(game), rules.is_solved(level, game)}, {"rRR", 3, 2, true})
  refused("a fase já acabou", rules.move(level, game, "left"))
end)

teste("a fase só acaba com todas as caixas no lugar", function()
  local level = help.level("########", "#.$@ $.#", "########")
  local game = play(level, rules.new_game(level), "l")
  same(rules.is_solved(level, game), false)
  same(rules.is_solved(level, play(level, game, "rrr")), true)
end)

teste("caixa que sai do lugar volta a faltar", function()
  local level = help.level("########", "#@*  $.#", "#      #", "########")
  local game = play(level, rules.new_game(level), "r")
  same(rules.is_solved(level, game), false)
  game = play(level, game, "drrurdr")                         -- dá a volta e fica à direita das duas, sem empurrar
  same({rules.pushes(game), rules.is_solved(level, game)}, {2, false})
end)

teste("parede, caixa na parede e duas caixas seguidas não deixam passar", function()
  local level = help.level("########", "#@$$  .#", "#$    .#", "#     .#", "########")
  local game = rules.new_game(level)
  refused("há uma parede", rules.move(level, game, "left"))
  refused("há outra caixa atrás desta", rules.move(level, game, "right"))
  refused("essa direção não existe", rules.move(level, game, "l"))
  game = play(level, game, "d")
  refused("a caixa está encostada na parede", rules.move(level, game, "down"))
end)

teste("desfazer devolve cada partida por onde se passou, e a caixa certa", function()
  local level = help.level("#######", "#  .  #", "# $@$ #", "#  .  #", "#######")
  local game = rules.new_game(level)
  local all = {game}
  game = play(level, game, "ulDrurrdLdlUlldR", function(after) all[#all + 1] = after end)
  for index = #all - 1, 1, -1 do
    local motion
    local here = game.player
    game, motion = rules.undo(level, game)
    same(game, all[index], "não voltou ao passo " .. index - 1)
    same({motion.from, motion.to}, {here, game.player})
    if motion.box then
      same({all[index + 1].boxes[motion.box.index], all[index].boxes[motion.box.index]}, {motion.box.from, motion.box.to}, "a caixa que volta")
    end
  end
  refused("não há passo para desfazer", rules.undo(level, game))
end)

teste("desfazer vale depois do fim, e recomeçar é começar outra", function()
  local level = small()
  local solved = play(level, rules.new_game(level), "rrr")
  local before = rules.undo(level, solved)
  same({before.moves, before.boxes, rules.is_solved(level, before)}, {"rR", {12}, false})
  same(rules.new_game(level), {drawing = level.drawing, moves = "", player = 9, boxes = {11}})
  rules.new_game(level).boxes[1] = 1
  same(level.boxes, {11}, "a partida tem a lista de caixas dela, e não a da fase")
end)

teste("avisa da caixa presa num canto fora do lugar, e só dela", function()
  local level = help.level("######", "#    #", "# $$ #", "#@   #", "#.  .#", "######")
  local game = rules.new_game(level)
  same(rules.stuck(level, game), {})
  local last
  local function note(_, motion) last = motion end
  game = play(level, game, "rur", note)
  same({last.box, rules.stuck(level, game)}, {{index = 2, from = 16, to = 17, stuck = false}, {}}, "encostada numa parede só")
  game = play(level, game, "ul", note)
  same({last.box, rules.stuck(level, game)}, {{index = 1, from = 9, to = 8, stuck = true}, {1}})
  same(rules.stuck(level, rules.undo(level, game)), {}, "desfazer tira do canto")
end)

teste("cada um dos quatro cantos prende, e o canto que é lugar não", function()
  local corners = {lu = "left up", ld = "left down", ru = "right up", rd = "right down"}
  for letters in pairs(corners) do
    local level = help.level("#######", "#     #", "# $ $ #", "#  @  #", "# $ $ #", "# ....#", "#######")
    local game = rules.new_game(level)
    local side, ends = letters:sub(1, 1), letters:sub(2, 2)
    local away = ends == "u" and "d" or "u"
    game = play(level, game, (ends == "u" and "u" or "d") .. side)     -- empurra para o lado, até a parede
    assert(rules.pushes(game) == 1)
    game = play(level, game, away .. side .. ends)                     -- e dali para o canto
    local held = rules.stuck(level, game)
    if letters == "rd" then same(held, {}, "canto que é lugar") else same(#held, 1, letters) end
  end
end)

teste("a partida guardada volta igual e continua", function()
  local level = help.level("#######", "#  .  #", "# $@$ #", "#  .  #", "#######")
  local game = play(level, rules.new_game(level), "rulld")
  local back = assert(rules.restore(level, help.saved(game)))
  same(back, game)
  same(play(level, back, "l"), play(level, game, "l"))
  same(rules.restore(level, help.saved(rules.new_game(level))), rules.new_game(level))
end)

teste("partida guardada estragada é recusada, com o motivo", function()
  local level = help.level("#######", "#  .  #", "# $@$ #", "#  .  #", "#######")
  local game = play(level, rules.new_game(level), "rull")
  same(game.moves, "Rull")
  local function with(field, value)
    local saved = help.saved(game)
    saved[field] = value
    return rules.restore(level, saved)
  end
  refused("não é uma partida", rules.restore(level, nil))
  refused("a partida é de outra fase, ou o desenho desta mudou", with("drawing", small().drawing))
  refused("faltam os passos", with("moves", nil))
  refused("faltam os passos", with("moves", 12))
  refused("passo 3: não é uma direção", with("moves", "Ruxl"))
  refused("passo 1: empurra uma caixa, e não diz", with("moves", "rull"))
  refused("passo 2: diz que empurra, e não há caixa", with("moves", "RUll"))
  refused("passo 3: há uma parede", with("moves", "Ruul"))
  refused("a pessoa não está onde os passos levam", with("player", 11))
  refused("a pessoa não está onde os passos levam", with("player", "10"))
  refused("faltam as caixas", with("boxes", nil))
  refused("a caixa 2 não está onde os passos levam", with("boxes", {17}))
  refused("a caixa 2 não está onde os passos levam", with("boxes", {17, 19}))
  refused("a caixa 3 não está onde os passos levam", with("boxes", {17, 20, 24}))
  refused("são mais de 5000 passos", with("moves", ("l"):rep(5001)))
end)

teste("a partida mais comprida que se guarda abre numa chamada só, com 28 caixas", function()
  local wide, row = "#" .. ("$"):rep(28) .. "  #", "#" .. ("."):rep(28) .. "  #"
  local level = help.level(("#"):rep(32), wide:sub(1, 31) .. "#", row:sub(1, 31) .. "#", "#@" .. (" "):rep(29) .. "#", ("#"):rep(32))
  local game = rules.new_game(level)
  game.moves, game.player = ("rl"):rep(2500), level.player
  coroutine.yield()
  local back = assert(rules.restore(level, game))
  same(rules.steps(back), 5000)
  refused("a partida chegou a 5000 passos: desfaça ou recomece", rules.move(level, back, "right"))
  assert(rules.undo(level, back))
end)
