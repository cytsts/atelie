-- SPDX-License-Identifier: MIT
-- A tela sem janela: o jogador é de mentira, e tudo o que anda chega no passo seguinte. Confere a grade, o toque, as teclas e o que se guarda.
local help = incluir("testes/apoio/common.lua")
local solutions = incluir("testes/apoio/solutions.lua")
local rules, levels, same = help.rules, help.levels, help.same
local KEY = {l = "esquerda", r = "direita", u = "cima", d = "baixo"}

-- O jogo aberto com o que está guardado. `world` tem o dedo, as teclas, os textos e as telas abertas.
local function open(saved)
  local world = {open = {}, texts = {}, keys = {}, held = {}, done = {}, pieces = {}, count = 0}
  local nothing = function() end
  local env = {math = math, table = table, string = string, ipairs = ipairs, pairs = pairs, next = next, tostring = tostring, tonumber = tonumber, error = error, type = type, pcall = pcall, ler_texto = ler_texto}
  env._G = env
  env.incluir = function(file) return incluir(file, env) end
  env.criar = function(how) world.count = world.count + 1 world.pieces[world.count] = {at = how.em} return world.count end
  env.mudar = function(piece, field, value) assert(world.pieces[piece], "peça apagada")[field] = value end
  env.mover = function(piece, at) assert(world.pieces[piece], "peça apagada").at = at end
  env.apagar = function(piece) assert(world.pieces[piece], "peça apagada duas vezes") world.pieces[piece] = nil end
  env.girar, env.tocar, env.cancelar, env.dizer = nothing, nothing, nothing, error
  env.apressar_movimento = function() world.slow = false end   -- com `slow`, o que anda só chega se for apressado
  env.deslizar = function(how) assert(world.pieces[how.peca]).at = how.em world.done[#world.done + 1] = how.aviso end
  env.crescer = function(how) assert(world.pieces[how.peca]) world.done[#world.done + 1] = how.aviso end
  env.abrir_tela = function(name) world.open[name] = true end
  env.fechar_tela = function(name) world.open[assert(name)] = nil end
  env.mudar_na_tela = function(name, field, value, screen) world.texts[screen .. "." .. name .. "." .. field] = value end
  env.acao = function(name) return world.held[name] and 1 or 0 end
  env.apertou = function(name) return world.keys[name] or false end
  env.dedo = function() return world.finger end
  env.soltou = function() return world.lifted or false end
  env.cursor, env.guardar, env.recuperar = nothing, guardar, recuperar
  if saved then assert(not guardar(saved)) end
  incluir("scripts/jogo.lua", env)
  env.comeco()

  function world.steps(count)
    for _ = 1, count do
      local done = world.slow and {} or world.done
      if not world.slow then world.done = {} end
      for _, name in ipairs(done) do env[name]() end
      env.passo(1 / 60)
      world.keys, world.lifted = {}, false
    end
  end
  function world.key(name, rest) world.keys[name] = true world.steps(1 + (rest or 3)) end
  function world.tap(x, y)
    world.finger = {x, y}
    world.steps(2)
    world.finger, world.lifted = nil, true
    world.steps(8)                                            -- os seis passos em que a mesa não ouve tecla depois do dedo
  end
  function world.press(name, screen) env.acionou(name, true, screen) world.steps(4) end
  function world.play(moves)
    for number = 1, #moves do world.key(KEY[moves:sub(number, number):lower()]) end
    world.steps(5)
  end
  -- Onde se veem a pessoa e as caixas, e com que imagem.
  function world.seen(level)
    local side = math.min(96, 660 // level.width, 660 // level.height)
    local boxes, player = {}, nil
    for _, piece in pairs(world.pieces) do
      piece.at = piece.at or {0, 0}                           -- os cantos do foco, escondidos
      local kind = (piece["imagem.arquivo"] or ""):match("arte/(.-)%.png")
      local x, y = piece.at[1] / side + (level.width - 1) / 2, piece.at[2] / side + (level.height - 1) / 2
      local cell = math.floor(y + 0.5) * level.width + math.floor(x + 0.5) + 1
      assert(math.abs(piece.at[1]) + side / 2 <= 330.5 and math.abs(piece.at[2]) + side / 2 <= 330.5, "peça fora da tela")
      if kind:find("^caixa") then boxes[cell] = kind end
      if kind:find("^pessoa") then player = cell end
    end
    return player, boxes
  end
  function world.same_as(level, game, what)
    local player, seen = world.seen(level)
    local count = 0
    for _, kind in pairs(seen) do count = count + 1 end
    same({player, count}, {game.player, #game.boxes}, what)
    for _, cell in ipairs(game.boxes) do
      same(seen[cell], level.goals[cell] and "caixa-no-lugar" or level.corners[cell] and "caixa-presa" or "caixa", what)
    end
  end
  return world
end

teste("o cartão abre a fase, e as setas a levam até o fim, com o recorde guardado", function()
  local world = open()
  same(world.open, {fases = true})
  world.tap(-264, -198)                                       -- o primeiro cartão
  same({world.open, recuperar().jogo.fase}, {{placar = true}, 1})
  world.play(solutions[1].moves)
  same({world.open, recuperar().acabou, recuperar().sempre.melhores[1]}, {{fim = true}, true, 3})
  world.press("seguinte", "fim")
  same({world.open, recuperar().jogo.fase, recuperar().acabou}, {{placar = true}, 2, false})
  world.press("escolher", "pausa")
  same({world.open, world.texts["fases.feitas.texto"]}, {{fases = true}, "@fases.feitas|1|20"})
end)

teste("toda fase cabe inteira, e a solução jogada na tela acaba com o que as regras dizem", function()
  for number = 1, levels.COUNT do
    local level = levels.open(number)
    local world = open({jogo = {fase = number, partida = rules.new_game(level)}})
    world.same_as(level, rules.new_game(level), "fase " .. number .. ", no começo")
    coroutine.yield()
    local moves = solutions[number].moves
    for first = 1, #moves, 20 do world.play(moves:sub(first, first + 19)) coroutine.yield() end
    local saved = recuperar()
    same({saved.acabou, saved.sempre.melhores[number], saved.jogo.partida.moves, world.open}, {true, #moves, moves, {fim = true}}, "fase " .. number)
    world.same_as(level, saved.jogo.partida, "fase " .. number .. ", no fim")
  end
end)

teste("o melhor só muda para menos", function()
  local world = open({jogo = {fase = 1, partida = rules.new_game(levels.open(1))}, sempre = {melhores = {3}}})
  world.play("lrlr")                                          -- a da esquerda é parede, e não conta
  world.play("lrrr")
  same({recuperar().acabou, recuperar().sempre.melhores[1]}, {true, 3})
  same(world.texts["fim.detalhe.texto"], "@fim.passos|" .. #recuperar().jogo.partida.moves .. "|3")
end)

teste("o toque no chão leva até lá, e na caixa ao lado, empurra", function()
  local level = levels.open(1)                                -- #@ $ .#, com casas de 94 pontos
  local world = open({jogo = {fase = 1, partida = rules.new_game(level)}})
  local side = 94
  world.tap(-side, 0)
  world.steps(20)
  same(recuperar().jogo.partida.moves, "r")
  world.tap(0, 0)
  same(recuperar().jogo.partida.moves, "rR")
  world.tap(-2 * side, 0)                                     -- duas casas para trás
  world.steps(20)
  same(recuperar().jogo.partida.moves, "rRll")
  world.tap(2 * side, 0)                                      -- a caixa tapa
  world.tap(-3 * side, 0)                                     -- parede
  world.steps(20)
  same(recuperar().jogo.partida.moves, "rRll")
  world.same_as(level, recuperar().jogo.partida)
end)

teste("desfazer até o começo devolve a fase inicial, com a tecla segurada, e recomeçar também", function()
  local level = levels.open(4)
  local world = open({jogo = {fase = 4, partida = rules.new_game(level)}})
  world.play("rRRur")
  world.held.voltar = true
  world.key("voltar")
  world.steps(60)
  world.held.voltar = nil
  same(recuperar().jogo.partida, rules.new_game(level))
  world.same_as(level, rules.new_game(level))
  world.play("rRR")
  world.press("recomecar", "placar")
  same({recuperar().jogo.partida, world.open}, {rules.new_game(level), {placar = true}})
  world.same_as(level, rules.new_game(level))
end)

teste("quem bate depressa não perde o passo", function()
  local world = open({jogo = {fase = 1, partida = rules.new_game(levels.open(1))}})
  world.slow = true
  world.key("direita", 0)
  world.key("direita", 6)
  same(recuperar().jogo.partida.moves, "rR")
end)

teste("a caixa presa muda de cara e avisa, e desfazer tira o aviso", function()
  local level = levels.open(2)
  local world = open({jogo = {fase = 2, partida = rules.new_game(level)}})
  local game, path = rules.new_game(level), nil
  local function search(from, moves)                          -- o começo mais curto que prende uma caixa
    local queue, head, seen = {{from, moves}}, 1, {}
    while queue[head] do
      local now, done = queue[head][1], queue[head][2]
      head = head + 1
      if #rules.stuck(level, now) > 0 then return done end
      for letter, way in pairs({l = "left", r = "right", u = "up", d = "down"}) do
        local after = rules.move(level, now, way)
        local name = after and after.player .. ":" .. table.concat(after.boxes, ",")
        if after and not seen[name] then seen[name] = true queue[#queue + 1] = {after, done .. letter} end
      end
      if head % 50 == 0 then coroutine.yield() end
    end
  end
  path = assert(search(game, ""), "esta fase não prende")
  world.play(path)
  assert(world.texts["placar.presa.visivel"], "não avisou")
  world.same_as(level, recuperar().jogo.partida)
  world.key("voltar")
  assert(not world.texts["placar.presa.visivel"], "o aviso ficou")
end)

teste("na tela do fim, Esc e Start pausam, e da pausa se escolhe outra fase", function()
  local text = ler_texto("telas/fim.tela.toml")
  assert(text:find('\nvolta = "pausar"\n', 1, true) and text:find("\n[pausar]\n", 1, true))
  local world = open({jogo = {fase = 1, partida = rules.new_game(levels.open(1))}})
  world.play("rrr")
  world.open.pausa = true                                     -- quem a abre é comum/pausa.lua, por cima do fim
  world.press("escolher", "pausa")
  same(world.open, {fases = true})
end)

teste("partida estragada recomeça a fase, e os textos dos nomes são os dos arquivos", function()
  open({jogo = {fase = 3, partida = {drawing = "outro"}}})
  same(recuperar().jogo.partida, rules.new_game(levels.open(3)))
  local text = ler_texto("idiomas/pt-BR.idioma.toml")
  for number = 1, levels.COUNT do
    assert(text:find(string.format('fases.nome_%d = "%s"\n', number, levels.open(number).name), 1, true), "idiomas/: falta o nome da fase " .. number)
  end
end)
