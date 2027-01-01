-- SPDX-License-Identifier: MIT
-- O jogo: a cada passo, lê o que a pessoa quer, pergunta às regras e mostra na cena. O que precisa de conta está em regras/; menu, pausa e fim, em comum/.
-- Nada aqui espera por efeito: com todos desligados nas Opções, a partida é a mesma.
local rooms = incluir("regras/rooms.lua")
local state = incluir("regras/state.lua")
local hero = incluir("regras/hero.lua")
local foes = incluir("regras/foes.lua")
local boss = incluir("regras/boss.lua")
local camera = incluir("regras/camera.lua")
local controls = incluir("scripts/controls.lua")
local view = incluir("scripts/view.lua")
local hud = incluir("scripts/hud.lua")

local T = rooms.tile
local NEAR = ler("camera", "camera.largura")                 -- quantos pontos têm de caber de lado, nas salas em que se anda
local world, game                                            -- o mundo desenhado, e o estado, de regras/state.lua
local match                                                  -- {jogo, acabou}: o que se guarda, como diz comum/menu.lua
local room, built, h, eye                                    -- a sala de agora, as peças dela, a Moringa e a câmera
local critters, shots, things, lift = {}, {}, {}, nil
local wait                                                   -- uma pausa do jogo, com o que fazer no fim: {time, act}
local safe_x, safe_y, struck = 0, 0, {}
local big, shut                                              -- o Fole, e a grade da sala dele
local ending                                                 -- o tempo desde que ele caiu, até o fim aparecer. Não é da sala: segue em qualquer uma
local look_now, swing_shown = "", false

local function card(kind, name)
  return setmetatable({}, {__index = function(_, field) return ficha(kind, name, field) end})
end
local HERO, FOLE, CARDS = card("moringa", "moringa"), card("chefe", "fole"), {}
for _, name in ipairs(fichas("bicho")) do CARDS[name] = card("bicho", name) end

local air = {solid = function(x, y) return x < room.left or x >= room.right or rooms.solid(room, game, x, y, shut ~= nil) end}

local function sound(name, x, y) tocar{arquivo = "som/" .. name .. ".wav", em = x and {x, y} or nil} end
local function pause_for(time, act) wait = {time = time, act = act} end
local function hero_at() local at = ler("heroi", "lugar.em"); return at[1], at[2] end
local function stored() return state.load((recuperar() or {}).jogo) or state.new() end

-- ---- as salas

local TIPS = {b1 = {"dica.andar", "esquerda", "direita", "pular"}, b2 = {"dica.golpe", "agir"}, b3 = {"dica.forninho"}, c2 = {"dica.alavanca", "agir"}, c4 = {"dica.mapa"}, f3 = {"dica.chamine"}}

-- Na sala do Fole a câmera mostra a sala inteira, para ele nunca ficar de fora: numa janela em pé a imagem diminui. Nas outras, e na janela deitada, tudo igual.
local function frame()
  local whole = false
  for _, t in ipairs(built.things) do whole = whole or t.kind == "boss" end
  mudar("camera", "camera.largura", whole and room.right - room.left or NEAR)
  mudar("camera", "camera.livre", whole)
end

local function enter(id, x, y)
  room = world.rooms[id]
  local first = state.mark(game.seen, id)
  critters, shots, things, lift, big, shut, struck = {}, {}, {}, nil, nil, nil, {}
  built = view.build(room, game)
  for _, t in ipairs(built.things) do
    if t.kind == "foe" then
      local kind = rooms.foes[t.letter]
      local foe = foes.new(kind, CARDS[kind], t.x, t.y)
      foe.piece = view.put(kind, t.x, t.y, 20, kind, "arte/bichos.quadros.toml")
      critters[#critters + 1] = foe
    elseif t.kind == "jar" then t.piece = view.put("jarro", t.x, t.y, 15); things[#things + 1] = t
    elseif t.kind == "save" then t.piece = view.put("forninho-apagado", t.x, t.y, 14); things[#things + 1] = t
    elseif t.kind == "lever" then
      t.open = game.doors[t.letter:lower()] == true
      t.piece = view.put(t.open and "alavanca-aberta" or "alavanca", t.x, t.y, 15)
      things[#things + 1] = t
    elseif t.kind == "skill" and not game.skills[rooms.skills[t.letter]] then t.piece = view.put(rooms.skills[t.letter], t.x, t.y, 16); things[#things + 1] = t
    elseif t.kind == "jug" and not game.jugs[id] then t.piece = view.put("cantaro", t.x, t.y, 16); things[#things + 1] = t
    elseif t.kind == "boss" then
      t.kiln = view.put(game.boss and "forno-aceso" or "forno-apagado", (room.left + room.right) / 2, t.y, 1)
      if not game.boss then t.piece = view.put("para", t.x, t.y, 22, "Fole", "arte/fole.quadros.toml"); mudar(t.piece, "imagem.espelhada", true) end
      things[#things + 1] = t
    elseif t.kind == "lift" then                             -- vai e vem por cima do perigo que há embaixo dela
      local from, to = t.col, t.col
      while rooms.legend[rooms.letter(room, from - 1, t.row + 1)] == "embers" do from = from - 1 end
      while rooms.legend[rooms.letter(room, to + 1, t.row + 1)] == "embers" do to = to + 1 end
      lift = {from = room.left + from * T + 24, to = room.left + (to + 1) * T - 24, y = t.y - T, clock = 0}
      lift.piece = criar{nome = "Tábua que anda", pai = "sala", em = {lift.from, lift.y}}
      for field, value in pairs{["imagem.arquivo"] = "arte/balsa.png", ["imagem.ordem"] = 21, ["imagem.apoio"] = {0.5, 0}, ["corpo.medida"] = {48, 6}, ["corpo.um_lado"] = true} do mudar(lift.piece, field, value) end
      mudar(lift.piece, "corpo.tipo", "levado")
    end
  end
  frame()
  eye = camera.new(x, y, h.way)
  mover("olho", {eye.x, eye.y})
  safe_x, safe_y = x, y
  musica("musicas/" .. room.area .. ".wav", 1.5)
  hud.boss(nil)
  if first and TIPS[id] then hud.tip(table.unpack(TIPS[id])) end
end

local function place_hero(x, y)
  mover("heroi", {x, y})
  lancar("heroi", {0, 0})
end

-- Começa de onde a partida guardada diz: o último forninho, ou o nicho do começo.
local function wake()
  h = hero.new(1)
  mudar("heroi", "personagem.pulos", game.skills.duplo and 2 or 1)
  if game.x == 0 then
    for _, t in ipairs(rooms.things(world.rooms[game.room])) do
      if t.kind == "start" then state.rest(game, game.room, t.x, t.y) end
    end
  end
  if game.boss and not game.ended then ending = ending or 0 end   -- venceu, e o jogo fechou antes do fim
  enter(game.room, game.x, game.y)
  place_hero(game.x, game.y)
  hud.life(game)
end

local function fade(time)
  escurecer(1, time)
end
local function clear() escurecer(0, 0.3) end

-- Saiu da sala: escurece, monta a vizinha e a Moringa continua com a velocidade que tinha.
local function cross(to, x, y)
  local v = velocidade("heroi")
  fade(0.22)
  pause_for(0.24, function()
    if x < room.left then x = to.right - 9 elseif x >= room.right then x = to.left + 9 end
    local up = y - 9 < room.top
    enter(to.id, x, y)
    mover("heroi", {x, y})
    lancar("heroi", {v[1], up and math.min(v[2], -250) or v[2]})
    clear()
  end)
end

-- ---- o que acontece à Moringa

local function fall_asleep()                                 -- a brasa se apagou: volta ao último forninho
  sound("apaga")
  musica("", 0.5)
  mudar("heroi", "imagem.visivel", false)
  local x, y = hero_at()
  poeira({x, y - 9}, 24, {0.5, 0.45, 0.5})
  pause_for(0.7, function()
    fade(0.4)
    pause_for(0.5, function()
      game = state.back(game, stored())
      wake()
      clear()
    end)
  end)
end

local function wound(much, from_x)
  local x, y = hero_at()
  local push = hero.hurt_by(h, x, from_x)
  if not push then return end
  sound("fere")
  tremer(3)
  poeira({x, y - 9}, 10, {1, 0.6, 0.2})
  local over = state.hurt(game, much)
  hud.life(game)
  if over then return fall_asleep() end
  lancar("heroi", push)
end

-- Caiu no espinho, na água ou na brasa: perde uma e volta ao último chão firme.
local function sink(x, y)
  sound("fere")
  tremer(3)
  poeira({x, y - 6}, 14, room.area == "cisterna" and {0.7, 0.95, 1} or {1, 0.6, 0.2})
  h.hurt, h.heavy = 0.3, false
  local over = state.hurt(game, 1)
  hud.life(game)
  if over then return fall_asleep() end
  fade(0.25)
  pause_for(0.3, function()
    place_hero(safe_x, safe_y)
    h.safe, h.hurt, h.lock = hero.safe_time, 0, 0
    clear()
  end)
end

local function store()                                       -- devolve o motivo, se não deu
  match.jogo, match.acabou = game, game.ended
  local why = guardar(match)
  if why then dizer("não guardou: " .. why); hud.unsaved() end
  return why
end

local function save_here(t)
  t.lit = true
  state.rest(game, room.id, t.x, t.y)
  hud.life(game)
  sound("salva")
  poeira({t.x, t.y - 20}, 16, {1, 0.75, 0.3})
  for _, other in ipairs(things) do if other.kind == "save" then mudar(other.piece, "quadros.toca", "forninho-aceso") end end
  if not store() then hud.say("jogo.guardou") end
end

local function gain(t)
  sound("achado")
  poeira({t.x, t.y - 12}, 24, {1, 0.85, 0.4})
  apagar(t.piece)
  t.gone = true
  if t.kind == "jug" then
    state.jug(game, room.id)
    hud.life(game)
    return hud.found("cantaro")
  end
  local name = rooms.skills[t.letter]
  state.mark(game.skills, name)
  if name == "duplo" then mudar("heroi", "personagem.pulos", 2) end
  hud.found(name)
end

local function pull(t)
  local door = t.letter:lower()
  if not state.mark(game.doors, door) then return end
  t.open = true
  mudar(t.piece, "quadros.toca", "alavanca-aberta")
  sound("alavanca")
  tremer(2)
  if built.doors[door] then view.remove(built.doors[door]); built.doors[door] = nil end
  hud.say("jogo.porta_" .. door, 4)
end

local function slam(x, y)                                    -- o peso bateu no chão
  sound("queda")
  tremer(5)
  poeira({x, y}, 18)
  for _, foe in ipairs(critters) do
    if not foe.gone and math.abs(foe.x - x) < 34 and math.abs(foe.y - y) < 26 then foe.hurt_now = HERO.golpe_peso end
  end
  if big and foes.touch(x, y + 2, 20, 30, big.x, big.y, boss.half, boss.tall) then big.hurt_now = HERO.golpe_peso end
  if built.cracked and (rooms.letter(room, rooms.cell_at(room, x - 4, y + 4)) == "%" or rooms.letter(room, rooms.cell_at(room, x + 4, y + 4)) == "%") then
    state.mark(game.cracked, room.id)
    view.remove(built.cracked)
    built.cracked = nil
    sound("racha")
    for i = -1, 1 do poeira({x + i * 16, y + 8}, 14, {0.75, 0.55, 0.4}) end
  end
end

-- ---- os outros

local function kill(foe)
  foe.gone = true
  sound("quebra", foe.x, foe.y)
  poeira({foe.x, foe.y - 8}, 20, foe.kind == "pingo" and {0.5, 0.85, 1} or {0.85, 0.55, 0.35})
  apagar(foe.piece)
end

local function beat(foe, much, from_x)
  sound("acerta", foe.x, foe.y)
  poeira({foe.x, foe.y - 8}, 6, {1, 0.85, 0.4})
  if foes.hit(foe, much, from_x) then kill(foe) end
end

local function move_critters(x, y, dt)
  for _, foe in ipairs(critters) do
    if not foe.gone then
      if foe.hurt_now then local much = foe.hurt_now; foe.hurt_now = nil; beat(foe, much, x) end
    end
    if not foe.gone then
      local shot = foes.step(foe, CARDS[foe.kind], air, {x = x, y = y}, dt)
      if shot then
        shot.piece = view.put(shot.look, shot.x, shot.y + 6, 27)
        shots[#shots + 1] = shot
        sound("cospe", foe.x, foe.y)
      end
      mover(foe.piece, {foe.x, foe.y + foe.lift + 1})
      mudar(foe.piece, "quadros.toca", foe.look)
      mudar(foe.piece, "imagem.espelhada", foe.way < 0)
      mudar(foe.piece, "imagem.cor", foe.hurt > 0 and {1, 0.45, 0.35} or {1, 1, 1})
      local size = foes.size[foe.kind]
      if foes.touch(x, y, hero.half, hero.tall, foe.x, foe.y, size[1] - 2, size[2] - 2) then wound(CARDS[foe.kind].dano, foe.x) end
    end
  end
end

local function move_shots(x, y, dt)
  for i = #shots, 1, -1 do
    local s = shots[i]
    local goes = foes.fly(s, air, dt)
    if goes and foes.touch(x, y, hero.half - 1, hero.tall - 2, s.x, s.y + s.half, s.half, s.tall or s.half * 2) then
      wound(s.hurt, s.x - s.vx)
      goes = s.stays
    end
    if goes then mover(s.piece, {s.x, s.y + (s.foot or 6)})
    else
      poeira({s.x, s.y - 2}, 6, s.dust or {0.45, 0.4, 0.5})
      apagar(s.piece)
      table.remove(shots, i)
    end
  end
end

local function shoot(clip, x, y, vx, vy, more)
  local s = {x = x, y = y, vx = vx, vy = vy, half = 6, hurt = FOLE.dano, life = 6}
  for name, value in pairs(more) do s[name] = value end
  s.piece = view.put(clip, x, y + (s.foot or 6), 27)
  mudar(s.piece, "imagem.espelhada", vx < 0)
  shots[#shots + 1] = s
end

local function finish()
  game.boss = true
  ending = 0
  for _, s in ipairs(shots) do apagar(s.piece) end
  shots = {}
  musica("", 1)
  sound("tomba")
  tremer(8)
  poeira({big.x, big.y - 16}, 40, {0.9, 0.5, 0.4})
  hud.boss(nil)
  store()                                                    -- já: daqui ao fim ainda são quatro segundos
end

local function move_boss(x, y, dt)
  for _, t in ipairs(things) do
    if t.kind == "boss" and not game.boss and not big and x > room.left + 3.5 * T then
      big = boss.new(FOLE, t.x, t.y, room.left + T, room.right - T)
      big.piece, big.kiln = t.piece, t.kiln
      shut = view.shut(room)
      sound("alavanca")
      musica("musicas/chefe.wav", 0.6)
    end
  end
  if not big then return end
  if big.hurt_now then
    local said = boss.hit(big, big.hurt_now)
    big.hurt_now = nil
    sound("acerta", big.x, big.y)
    poeira({big.x, big.y - 16}, 8, {1, 0.85, 0.4})
    if said == "down" then finish() elseif said == "phase" then sound("tomba"); tremer(6) end
  end
  for _, e in ipairs(boss.step(big, FOLE, {x = x, y = y}, dt)) do
    if e.kind == "warn" then sound(e.what == "leap" and "alavanca" or "puxa")
    elseif e.kind == "gust" then sound("sopra"); shoot("rajada", e.x, e.y - 8, e.vx, 0, {half = 8, foot = 8, dust = {0.8, 0.9, 1}, stays = true})
    elseif e.kind == "wave" then shoot("onda", e.x, e.y - 7, e.vx, 0, {half = 6, foot = 8, dust = {0.7, 0.55, 0.45}, stays = true})
    elseif e.kind == "mark" then big.signs = big.signs or {}; big.signs[#big.signs + 1] = view.put("cuidado", e.x, room.top + 2.5 * T, 28)
    elseif e.kind == "rock" then
      shoot("fuligem-caindo", e.x, room.top + 2 * T, 0, FOLE.queda, {foot = 8})
      if big.signs then view.remove(big.signs); big.signs = nil end
    elseif e.kind == "jump" then sound("salta")
    elseif e.kind == "land" then sound("tomba"); tremer(6); poeira({e.x, e.y}, 24) end
  end
  if big.signs and big.mode ~= "rain" then view.remove(big.signs); big.signs = nil end
  mover(big.piece, {big.x, big.y + 1})
  mudar(big.piece, "quadros.toca", big.look)
  mudar(big.piece, "imagem.espelhada", big.way < 0)
  mudar(big.piece, "imagem.cor", big.hurt > 0 and {1, 0.6, 0.5} or {1, 1, 1})
  if not game.boss then
    hud.boss(big)
    if foes.touch(x, y, hero.half, hero.tall, big.x, big.y, boss.half - 4, boss.tall - 6) then wound(FOLE.dano, big.x) end
  end
end

local function end_step(dt)
  if not ending then return end
  local before = ending
  ending = ending + dt
  local function at(time) return before < time and ending >= time end
  if at(1.4) then
    if big then mudar(big.kiln, "quadros.toca", "forno-aceso") end
    sound("vence")
    tremer(4)
    escurecer{quanto = 0.35, segundos = 0.25, cor = {1, 0.8, 0.5}}
    if big then
      for i = -2, 2 do poeira({(room.left + room.right) / 2 + i * 16, big.floor - 20}, 20, {1, 0.75, 0.3}) end
    end
  elseif at(2) then clear()
  elseif at(4.2) then
    ending, game.ended = nil, true
    store()
    if shut then view.remove(shut); shut = nil end           -- só agora a saída se abre
    musica("musicas/barreiro.wav", 1)
    hud.finish(game, world)
  end
end

local function touch_things(x, y)
  for _, t in ipairs(things) do
    local near = not t.gone and math.abs(t.x - x) < 14 and math.abs(t.y - y) < 20
    if near and (t.kind == "skill" or t.kind == "jug") then return gain(t) end
    if t.kind == "save" then
      if near and not t.lit and no_chao("heroi") then save_here(t) elseif t.lit and math.abs(t.x - x) > 40 then t.lit = false end
    end
  end
end

local function strike_all(x, y)
  local rx, ry, half, tall = hero.reach(h, x, y)
  if not rx then return end
  local function new(thing, bx, by, bhalf, btall)
    if struck[thing] == h.swing or not foes.touch(rx, ry, half, tall, bx, by, bhalf, btall) then return false end
    struck[thing] = h.swing
    return true
  end
  for _, foe in ipairs(critters) do
    local size = foes.size[foe.kind]
    if not foe.gone and new(foe, foe.x, foe.y, size[1], size[2]) then beat(foe, HERO.golpe, x) end
  end
  for _, t in ipairs(things) do
    if not t.gone and not t.open and (t.kind == "jar" or t.kind == "lever") and new(t, t.x, t.y, 7, 14) then
      if t.kind == "lever" then pull(t)
      else
        t.gone = true
        mudar(t.piece, "quadros.toca", "jarro-quebrado")
        sound("quebra", t.x, t.y)
        poeira({t.x, t.y - 6}, 12, {1, 0.7, 0.35})
        if state.heal(game, 1) then hud.life(game) end
      end
    end
  end
  if big and not game.boss and new(big, big.x, big.y, boss.half, boss.tall) then big.hurt_now = HERO.golpe end
end

-- Há algo em que bater perto deste ponto, e perto da Moringa? É o que faz do toque um golpe.
local function near_target(x, y)
  local mx, my = hero_at()
  local function close(bx, by) return math.abs(bx - x) < 22 and math.abs(by - 8 - y) < 24 and math.abs(bx - mx) < 64 and math.abs(by - my) < 40 end
  for _, foe in ipairs(critters) do if not foe.gone and close(foe.x, foe.y) then return true end end
  for _, t in ipairs(things) do if not t.gone and not t.open and (t.kind == "jar" or t.kind == "lever") and close(t.x, t.y) then return true end end
  return big ~= nil and not game.boss and close(big.x, big.y)
end

local HEARD = {jump = "pulo", steam = "vapor", kick = "parede", heavy = "vapor", strike = "golpe"}

local function move_hero(want, dt)
  local x, y = hero_at()
  local v = velocidade("heroi")
  local is = {ground = no_chao("heroi"), wall = na_parede("heroi"), vx = v[1], vy = v[2]}
  local out = hero.step(h, want, is, game.skills, HERO, dt)
  andar("heroi", out.way)
  if out.drop then descer("heroi") end
  if out.jump then pular("heroi") elseif out.cut then pular("heroi", false) end
  if out.heavy then voar("heroi", {0, HERO.peso}) elseif out.launch then lancar("heroi", out.launch) end
  for _, name in ipairs(out.events) do
    if HEARD[name] then sound(HEARD[name]) end
    if name == "steam" then poeira({x, y}, 10, {0.9, 0.95, 1}) elseif name == "kick" then poeira({x + h.way * -6, y - 8}, 6) elseif name == "slam" then slam(x, y) end
  end

  local look = hero.look(h, is)
  if look ~= look_now then look_now = look; mudar("heroi", "quadros.toca", look) end
  mudar("heroi", "imagem.espelhada", h.way < 0)
  mudar("heroi", "imagem.visivel", h.safe == 0 or h.hurt > 0 or h.safe * 12 % 2 < 1.2)
  local swings = h.strike > 0
  if swings then mover("corte", {x + h.way * 17, y - 9}); mudar("corte", "imagem.espelhada", h.way < 0) end
  if swings ~= swing_shown then
    swing_shown = swings
    mudar("corte", "imagem.visivel", swings)
    mudar("corte", "quadros.toca", swings and "corte" or "cuspe")   -- trocar e voltar é o que faz o golpe recomeçar do primeiro quadro
  end

  if is.ground and v[2] >= 0 then                            -- o último chão firme: parede dos dois lados do pé
    local function firm(at) return rooms.letter(room, rooms.cell_at(room, at, y + 4)) == "#" and not rooms.hazard(room, at, y + 12) end
    if firm(x - 12) and firm(x + 12) and firm(x) then safe_x, safe_y = x, y end
  end
  return x, y, is
end

local function smooth(t) return t * t * (3 - 2 * t) end
local function move_lift(dt)
  if not lift then return end
  lift.clock = lift.clock + dt
  local period = (lift.to - lift.from) / 42
  local t = lift.clock / period % 2
  mover(lift.piece, {lift.from + (lift.to - lift.from) * smooth(t < 1 and t or 2 - t), lift.y})
end

-- ---- o que o motor chama

function comeco()                                            -- quem clareia a cena é comum/pausa.lua
  world = rooms.load(ler_texto("salas/mundo.txt"), function(id) return ler_texto("salas/" .. id .. ".txt") end)
  match = recuperar() or {}
  game = state.load(match.jogo) or state.new()
  mudar("heroi", "personagem.velocidade", HERO.velocidade)
  mudar("heroi", "personagem.pulo", HERO.pulo)
  hud.open()
  wake()
  if not match.jogo then store() end                         -- a partida nova já se pode continuar
end

function passo(dt)
  hud.step(dt)
  if wait then
    voar("heroi", {0, 0})                                    -- parada no ar, até a sala nova ou o chão firme
    wait.time = wait.time - dt
    if wait.time <= 0 then local act = wait.act; wait = nil; act() end
    return
  end
  local want = controls.read(near_target)
  game.time = game.time + dt
  move_lift(dt)
  local x, y, is = move_hero(want, dt)
  strike_all(x, y)
  move_critters(x, y, dt)
  if wait then return end
  move_boss(x, y, dt)
  move_shots(x, y, dt)
  end_step(dt)
  if wait then return end
  if rooms.hazard(room, x, y) and not no_chao("heroi") or rooms.hazard(room, x, y - 1) then return sink(x, y) end
  touch_things(x, y)
  local to = rooms.at(world, x, y - 9)
  if to and to ~= room then return cross(to, x, y) end
  mover("olho", {camera.step(eye, x, y, h.way, is.ground, dt)})
end

function pausa()                                             -- a tela quem abre é comum/pausa.lua, que ouve depois deste
  hud.map(game, world, hero_at())
end

function acionou(name, _, screen)
  if name == "pausar" then pausa()
  elseif name == "explorar" then sound("clique"); fechar_tela("fim")
  elseif name == "seguir" and screen == "achado" then sound("clique"); fechar_tela("achado")
  elseif name == "seguir" then hud.again() end               -- as Opções, abertas na pausa, podem ter mudado o idioma e as teclas
end
