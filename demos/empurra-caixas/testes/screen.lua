-- SPDX-License-Identifier: MIT
-- A tela sem janela: o jogador é de mentira, e o que anda chega no passo seguinte, ou em `world.takes` passos. Confere a grade, o toque, as teclas e o que se guarda.
local help = incluir("testes/apoio/common.lua")
local solutions = incluir("testes/apoio/solutions.lua")
local rules, levels, same = help.rules, help.levels, help.same
local KEY = {l = "esquerda", r = "direita", u = "cima", d = "baixo"}

-- O jogo aberto com o que está guardado. `world` tem o dedo, as teclas, os textos e as telas abertas.
local function open(saved, broken)
  local world = {open = {}, texts = {}, keys = {}, held = {}, done = {}, pieces = {}, sounds = {}, said = {}, count = 0, takes = 1}
  local nothing = function() end
  local env = {math = math, table = table, string = string, ipairs = ipairs, pairs = pairs, next = next, tostring = tostring, tonumber = tonumber, error = error, type = type, pcall = pcall}
  env._G = env
  env.incluir = function(file) return incluir(file, env) end
  env.criar = function(how) world.count = world.count + 1 world.pieces[world.count] = {at = how.em} return world.count end
  env.mudar = function(piece, field, value) assert(world.pieces[piece], "peça apagada")[field] = value end
  env.mover = function(piece, at) assert(world.pieces[piece], "peça apagada").at = at end
  env.apagar = function(piece)
    assert(world.pieces[piece], "peça apagada duas vezes")
    for _, one in ipairs(world.done) do assert(one.piece ~= piece, "peça apagada andando") end
    world.pieces[piece] = nil
  end
  env.girar, env.cancelar = nothing, nothing
  env.tocar = function(sound) world.sounds[#world.sounds + 1] = sound.arquivo or sound end
  env.dizer = function(text) world.said[#world.said + 1] = text end
  env.ler_texto = function(file) return file == broken and "nome: Estragada\n###\n" or ler_texto(file) end
  env.apressar_movimento = function()
    world.slow = false
    for _, one in ipairs(world.done) do one.left = 1 end
  end   -- com `slow`, o que anda só chega se for apressado
  env.deslizar = function(how) assert(world.pieces[how.peca]).at = how.em world.done[#world.done + 1] = {piece = how.peca, name = how.aviso, left = world.takes} end
  env.crescer = function(how) assert(world.pieces[how.peca]) world.done[#world.done + 1] = {piece = how.peca, name = how.aviso, left = world.takes} end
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
  local pause = setmetatable({escurecer = function() return 1 end, abrir = function(scene) world.left = scene end, abrir_opcoes = nothing}, {__index = env})
  incluir("comum/pausa.lua", pause)

  local function stopped()                                    -- com uma tela que prende aberta, o jogador não dá passo nem move nada
    for name in pairs(world.open) do
      if not ler_texto("telas/" .. name .. ".tela.toml"):find("\nprende = false\n", 1, true) then return true end
    end
  end
  function world.steps(count)
    for _ = 1, count do
      if stopped() then                                       -- e esquece o dedo e as teclas que estavam ali
        world.finger, world.lifted, world.keys, world.held = nil, false, {}, {}
        return
      end
      local done = world.slow and {} or world.done
      if not world.slow then world.done = {} end
      for _, one in ipairs(done) do
        one.left = one.left - 1
        if one.left > 0 then world.done[#world.done + 1] = one end
      end
      for _, one in ipairs(done) do
        if one.left <= 0 then env[one.name]() end
      end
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
  function world.drag(keys, ...)                              -- os pontos por onde o dedo passa; o jogador manda o arrasto também como as setas `keys`
    for _, point in ipairs({...}) do
      world.finger = point
      for _, name in ipairs(keys) do world.keys[name], world.held[name] = true, true end
      world.steps(1)
    end
    world.finger, world.lifted, world.held = nil, true, {}
    for _, name in ipairs(keys) do world.keys[name] = true end
    world.steps(1)
  end
  world.stopped = stopped
  function world.button(name, screen)                         -- um botão, como o jogador avisa: a todos os scripts
    if stopped() then world.steps(1) end                      -- a tela já estava ali, e o que havia no dedo e nas teclas se foi
    env.acionou(name, true, screen)
    pause.acionou(name, true, screen)
  end
  function world.press(name, screen) world.button(name, screen) world.steps(4) end
  function world.escape()                                     -- Esc ou Start, com nenhuma tela que prende
    env.pausa()
    pause.pausa()
  end
  function world.play(moves)
    for number = 1, #moves do world.key(KEY[moves:sub(number, number):lower()]) end
    world.steps(5)
  end
  -- Onde se veem a pessoa e as caixas, e com que imagem.
  function world.seen(level)
    local side = math.min(96, 630 // level.width, 630 // level.height)
    local boxes, player = {}, nil
    for _, piece in pairs(world.pieces) do
      piece.at = piece.at or {0, 0}                           -- os cantos do foco, escondidos
      local kind = (piece["imagem.arquivo"] or ""):match("arte/(.-)%.png")
      local x, y = piece.at[1] / side + (level.width - 1) / 2, piece.at[2] / side + (level.height - 1) / 2
      local cell = math.floor(y + 0.5) * level.width + math.floor(x + 0.5) + 1
      assert(piece["imagem.visivel"] == false or math.abs(piece.at[1]) + side / 2 <= 315.5 and math.abs(piece.at[2]) + side / 2 <= 315.5, "peça fora da tela")
      if kind:find("^caixa") then boxes[cell] = kind end
      if kind:find("^pessoa") then player = cell end
    end
    return player, boxes
  end
  function world.target()                                     -- quantos anéis se veem, de onde se tocou
    local count = 0
    for _, piece in pairs(world.pieces) do
      if piece["imagem.arquivo"] == "arte/alvo.png" and piece["imagem.visivel"] then count = count + 1 end
    end
    return count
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
  world.tap(-252, -189)                                       -- o primeiro cartão
  same({world.open, recuperar().jogo.fase}, {{placar = true}, 1})
  world.play(solutions[1].moves)
  same({world.open, recuperar().acabou, recuperar().sempre.melhores[1]}, {{fim = true}, true, 3})
  world.press("seguinte", "fim")
  same({world.open, recuperar().jogo.fase, recuperar().acabou}, {{placar = true}, 2, false})
  world.open.pausa = true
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
  local level = levels.open(1)                                -- #@ $ .#, com casas de 90 pontos
  local world = open({jogo = {fase = 1, partida = rules.new_game(level)}})
  local side = 90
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
  world.slow = true                                           -- três em três passos: nenhum se perde
  for _, name in ipairs({"esquerda", "esquerda", "direita"}) do world.slow = true world.key(name, 0) end
  world.steps(10)
  same(recuperar().jogo.partida.moves, "rRllr")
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

local function at(number) return {jogo = {fase = number, partida = rules.new_game(levels.open(number))}} end

-- Os botões de uma tela, na ordem do arquivo.
local function buttons(screen)
  local found = {}
  for name in ler_texto("telas/" .. screen .. ".tela.toml"):gmatch('\n%[([%w-]+)%]\ntipo = "botao"') do found[#found + 1] = name end
  return found
end

teste("na tela do fim, cada botão faz o que diz, e Esc e Start vão para o menu", function()
  assert(ler_texto("telas/fim.tela.toml"):find('\nvolta = "menu"\n', 1, true))
  same(buttons("fim"), {"seguinte", "recomecar", "desfazer", "escolher", "menu"})   -- o do menu é de comum/pausa.lua
  for name, want in pairs({seguinte = {"placar", 2, "", false}, recomecar = {"placar", 1, "", false}, desfazer = {"placar", 1, "rR", false}, escolher = {"fases", 1, "rRR", true}}) do
    local world = open(at(1))
    world.play("rrr")
    same(world.open, {fim = true}, name)
    world.press(name, "fim")
    local saved = recuperar()
    same({world.open, saved.jogo.fase, saved.jogo.partida.moves, saved.acabou, saved.sempre.melhores[1]}, {{[want[1]] = true}, want[2], want[3], want[4], 3}, name)
    if want[1] == "placar" then
      world.same_as(levels.open(want[2]), saved.jogo.partida, name)
      same({world.texts["placar.fase.texto"], world.texts["placar.passos.texto"]}, {"@jogo.fase|" .. want[2], "@jogo.passos|" .. #want[3]}, name)
      world.key("direita")
      assert(#recuperar().jogo.partida.moves == #want[3] + 1, name .. ": a partida não seguiu")
    end
  end
end)

teste("na pausa, recomeçar e escolher valem com as peças andando, também enquanto as caixas pulam", function()
  for name, screen in pairs({recomecar = "placar", escolher = "fases"}) do
    for steps = 0, 1 do                                       -- no último empurrão, e no pulo
      local world = open(at(1))
      world.play("rr")
      world.slow = true
      world.key("direita", 0)
      if steps > 0 then world.slow = false world.steps(steps) end
      world.slow = true
      assert(not world.open.fim)
      world.open.pausa = true
      world.press(name, "pausa")
      world.steps(6)
      same({world.open, recuperar().sempre.melhores[1]}, {{[screen] = true}, 3}, name .. ", " .. steps)
    end
  end
end)

teste("sair no meio do último empurrão não perde o lance nem o recorde", function()
  local world = open(at(1))
  world.play("rr")
  world.slow = true
  world.key("direita", 0)
  same({world.open, recuperar().acabou, recuperar().jogo.partida.moves, recuperar().sempre.melhores[1]}, {{placar = true}, true, "rRR", 3})
end)

teste("desfazer enquanto as caixas pulam volta ao jogo", function()
  local world = open(at(1))
  world.play("rr")
  world.slow = true
  world.key("direita", 0)
  world.key("voltar", 6)
  same({world.open, recuperar().acabou, recuperar().jogo.partida.moves}, {{placar = true}, false, "rR"})
end)

teste("o arrasto inclinado dá um passo só, para o lado em que andou mais", function()
  local world = open(at(4))
  local first = recuperar().jogo.partida
  local after = rules.move(levels.open(4), first, "right")
  world.drag({"direita", "baixo"}, {0, 0}, {15, 5}, {60, 20}, {120, 40}, {120, 200})
  world.steps(30)
  same(recuperar().jogo.partida, after)
end)

teste("gesto que já foi lance não vira toque, e o que não chegou a lance é só toque", function()
  local world = open(at(1))
  world.play("r")                                             -- a pessoa está em -90, e a caixa, em 0
  world.drag({"esquerda"}, {-90, 0}, {-111, 0}, {-90, 0})
  world.steps(30)
  same(recuperar().jogo.partida.moves, "rl")
  world.drag({"direita"}, {-95, 0}, {-84, 0})                 -- curto: o dedo só tocou a casa do lado
  world.steps(30)
  same(recuperar().jogo.partida.moves, "rlr")
end)

teste("tocar na própria pessoa não é erro, e na parede é", function()
  local world = open(at(1))
  world.tap(-180, 0)
  same({world.sounds, recuperar().jogo.partida.moves}, {{}, ""})
  world.tap(270, 0)
  same(world.sounds, {"som/erro.wav"})
end)

teste("fase com o arquivo errado avisa e fica na grade, do cartão, da fase de antes e da partida guardada", function()
  local function refused(world)
    same({world.open, world.texts["fases.estragada.visivel"], world.texts["fases.estragada.texto"], #world.said}, {{fases = true}, true, "@fases.estragada|2", 1})
  end
  local world = open(nil, "fases/02.txt")
  world.tap(-126, -189)
  refused(world)
  world.tap(-252, -189)                                       -- as outras continuam abrindo
  same(world.open, {placar = true})
  world.play("rrr")
  world.press("seguinte", "fim")
  same(world.said[2], world.said[1])
  same(world.open, {fases = true})
  refused(open(at(2), "fases/02.txt"))
end)

teste("o caminho até onde se tocou acaba com a fase, com o pedido seguinte e com a pausa", function()
  local world = open(at(1))
  world.play("rr")
  world.takes = 8
  world.key("direita", 0)
  world.tap(-180, 0)                                          -- longe, com o último empurrão andando
  world.steps(60)
  same(world.open, {fim = true})
  same(world.target(), 0, "o anel ficou atrás da tela")
  world.press("desfazer", "fim")
  world.steps(60)
  same(recuperar().jogo.partida.moves, "rR")
  world.tap(-180, 0)                                          -- duas casas; desfaz logo no primeiro passo
  world.key("voltar", 60)
  same(recuperar().jogo.partida.moves, "rR")
  world.tap(-180, 0)
  same(recuperar().jogo.partida.moves, "rRl")
  world.takes = 1
  world.steps(3)
  world.tap(0, 0)
  world.steps(10)
  world.takes = 8
  world.tap(-180, 0)
  world.escape()
  same(world.target(), 0, "o anel ficou atrás da pausa")
  local before = recuperar().jogo.partida.moves
  world.press("seguir", "pausa")
  world.steps(60)
  same(recuperar().jogo.partida.moves, before)
end)

teste("o dedo e a tecla que já estavam ali quando se recomeça não valem na fase nova", function()
  local level = levels.open(1)
  local world = open(at(1))
  world.play("r")
  world.finger = {-90, 0}                                     -- ao lado de onde ela recomeça
  world.steps(2)
  world.button("recomecar", "placar")
  world.steps(3)
  world.finger, world.lifted = nil, true
  world.steps(20)
  same(recuperar().jogo.partida, rules.new_game(level))
  world.tap(-90, 0)                                           -- e o toque seguinte vale
  same(recuperar().jogo.partida.moves, "r")
  world = open(at(2))
  world.held.baixo = true
  world.steps(60)
  assert(#recuperar().jogo.partida.moves > 1, "a tecla segurada não repetiu")
  world.button("recomecar", "placar")
  world.steps(8)                                              -- menos que a espera: a segurada conta de novo, do começo
  same(recuperar().jogo.partida, rules.new_game(levels.open(2)))
end)

-- Entradas ao acaso, em qualquer passo. Cada semente joga `turns` vezes, e a mesma joga sempre igual.
local function shuffle(seed, turns)
  local function pick(n) seed = seed * 1103515245 + 12345 & 0x7fffffff return (seed >> 12) % n + 1 end
  local first, world, seen = seed, open(at(1)), {}
  local way = {"esquerda", "direita", "cima", "baixo"}
  local where

  local function calm(what)                                   -- sem ninguém mexer: para, e o que se vê, o que se joga e o que se guardou são o mesmo
    if world.finger then world.finger, world.lifted = nil, true end
    world.held = {}
    world.steps(250)
    local saved = recuperar()
    world.steps(30)
    same(recuperar(), saved, what .. ": continuou a andar sozinha")
    if not saved.jogo then                                    -- ainda não se escolheu fase
      same(world.open, {fases = true}, what)
      return saved
    end
    local level = assert(levels.open(saved.jogo.fase))
    local game = assert(rules.restore(level, saved.jogo.partida))
    same(saved.acabou, rules.is_solved(level, game), what)
    if world.open.fases then
      same(world.open, {fases = true}, what)
    else
      same(world.open, {[saved.acabou and "fim" or "placar"] = true}, what)
      world.same_as(level, game, what)
      same(world.target(), 0, what .. ": o anel ficou")
      if not saved.acabou then same({world.texts["placar.passos.texto"], world.texts["placar.fase.texto"]}, {"@jogo.passos|" .. rules.steps(game), "@jogo.fase|" .. saved.jogo.fase}, what) end
    end
    return saved, level
  end

  -- O que tem de estar guardado, e em que tela, depois do botão, a partir do que estava guardado antes dele.
  local function after(name, saved)
    if not saved.jogo then return end
    local number, game = saved.jogo.fase, saved.jogo.partida
    local level = levels.open(number)
    if name == "recomecar" then return number, rules.new_game(level) end
    if name == "desfazer" then return number, (rules.undo(level, game)) end
    if name == "seguinte" then return number + 1, rules.new_game(levels.open(number + 1)) end
    return number, game
  end

  for turn = 1, turns do
    where = "semente " .. first .. ", vez " .. turn
    if world.stopped() then
      local screen = world.open.pausa and "pausa" or "fim"
      local names = screen == "fim" and {"seguinte", "recomecar", "desfazer", "escolher", "menu"} or world.open.fases and {"seguir", "menu"} or {"seguir", "recomecar", "escolher", "menu"}
      local name = names[pick(#names)]
      local saved = recuperar()
      local number, game = after(name, saved)
      where = where .. ", " .. screen .. ", " .. name
      seen[screen .. "." .. name] = true
      local grid = name == "escolher" or name == "seguir" and world.open.fases
      world.button(name, screen)
      same(world.target(), 0, where .. ": o anel ficou")
      if name == "menu" then
        assert(world.left == "cenas/menu.cena.toml", where)
        same(recuperar(), saved, where)
        local takes = world.takes
        world = open(saved.acabou and {sempre = saved.sempre} or nil)
        world.takes = takes
        if saved.acabou then same(world.open, {fases = true}, where) end
      else
        local now = calm(where)
        same({now.jogo or {}, world.open.fases or false, now.sempre}, {{fase = number, partida = game}, grid or false, saved.sempre}, where)
      end
    elseif world.open.fases then
      if pick(6) == 1 then
        world.escape()
      else
        local number, saved = pick(4), recuperar() or {}
        world.tap(126 * (number - 3), -189)
        local goes = saved.jogo and saved.jogo.fase == number and not saved.acabou
        local now = calm(where .. ", cartão " .. number)
        same({now.jogo.fase, now.jogo.partida}, {number, goes and saved.jogo.partida or rules.new_game(levels.open(number))}, where)
      end
    else
      local what = pick(21)
      if what <= 6 then                                       -- uma tecla, às vezes a da solução, batida ou segurada
        local saved = recuperar().jogo
        local moves, done = solutions[saved.fase].moves, saved.partida.moves
        local name = way[pick(4)]
        if pick(3) > 1 and moves:sub(1, #done) == done and #done < #moves then name = KEY[moves:sub(#done + 1, #done + 1):lower()] end
        world.keys[name], world.held[name] = true, pick(5) == 1 or nil
      elseif what == 7 then
        world.keys.voltar, world.held.voltar = true, pick(3) == 1 or nil
      elseif what == 8 then
        world.held = {}
      elseif what <= 12 then                                  -- o dedo encosta, anda ou solta, e o arrasto chega também como seta
        local level = levels.open(recuperar().jogo.fase)
        local half = math.min(96, 630 // level.width) * level.width // 2
        world.finger = {pick(2 * half) - half, pick(2 * half) - half}
        if pick(2) == 1 then world.keys[way[pick(4)]] = true end
      elseif what <= 15 and world.finger then
        world.finger, world.lifted = nil, true
        if pick(2) == 1 then world.keys[way[pick(4)]] = true end
      elseif what == 16 then
        local names = {"esquerda", "direita", "cima", "baixo", "desfazer"}
        world.button(names[pick(5)], "placar")
      elseif what == 17 and pick(3) == 1 then                 -- recomeçar, que só vale com passo dado
        if rules.steps(recuperar().jogo.partida) > 0 then
          local number = recuperar().jogo.fase
          world.button("recomecar", "placar")
          same(calm(where .. ", recomeçar").jogo, {fase = number, partida = rules.new_game(levels.open(number))}, where)
        end
      elseif what == 18 and pick(2) == 1 then
        if pick(2) == 1 then world.escape() else world.button("pausar", "placar") end
        same(world.target(), 0, where .. ", pausa: o anel ficou")
      elseif what == 19 and pick(3) == 1 then                 -- a partida anda: o lado que pode, com tudo parado, dá um passo
        local saved, level = calm(where)
        for _, one in ipairs({{"esquerda", "left"}, {"direita", "right"}, {"cima", "up"}, {"baixo", "down"}}) do
          local game = not saved.acabou and rules.move(level, saved.jogo.partida, one[2])
          if game then
            world.keys[one[1]] = true
            same(calm(where .. ", anda").jogo.partida, game, where)
            break
          end
        end
      elseif what == 20 then
        world.takes = pick(12)
      elseif what == 21 and pick(2) == 1 then                 -- no meio do caminho até onde se tocou, o botão acaba com ele
        local _, level = calm(where)
        if not world.stopped() then
          local half = level.width * math.min(96, 630 // level.width) // 2
          world.tap(pick(2 * half) - half, pick(2 * half) - half)
          world.steps(pick(20))
          local name, saved = pick(2) == 1 and "desfazer" or "recomecar", recuperar()
          if not saved.acabou and rules.steps(saved.jogo.partida) > 0 then
            local _, game = after(name, saved)
            world.button(name, "placar")
            same(calm(where .. ", " .. name .. " no caminho").jogo.partida, game, where)
          end
        end
      end
      world.steps(pick(6) - 1)
    end
    coroutine.yield()
  end
  return seen
end

teste("com entradas ao acaso, em qualquer passo, cada botão faz só o que pede, e o que se vê é o que se guardou", function()
  local seen = {}
  for seed = 1, 12 do
    for name in pairs(shuffle(seed, 700)) do seen[name] = true end
  end
  for _, name in ipairs({"fim.seguinte", "fim.recomecar", "fim.desfazer", "fim.escolher", "fim.menu", "pausa.seguir", "pausa.recomecar", "pausa.escolher", "pausa.menu"}) do
    assert(seen[name], "o sorteio nunca apertou " .. name)
  end
end)

teste("partida estragada recomeça a fase, e os textos dos nomes são os dos arquivos", function()
  open({jogo = {fase = 3, partida = {drawing = "outro"}}})
  same(recuperar().jogo.partida, rules.new_game(levels.open(3)))
  local text = ler_texto("idiomas/pt-BR.idioma.toml")
  for number = 1, levels.COUNT do
    assert(text:find(string.format('fases.nome_%d = "%s"\n', number, levels.open(number).name), 1, true), "idiomas/: falta o nome da fase " .. number)
  end
end)
