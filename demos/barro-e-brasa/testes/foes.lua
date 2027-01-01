-- SPDX-License-Identifier: MIT
-- Os bichos, sem cena: um chão reto, com uma parede e um buraco.
local foes = incluir("regras/foes.lua")
local DT = 1 / 60

local function card(kind)
  return setmetatable({}, {__index = function(_, field) return ficha("bicho", kind, field) end})
end
-- Chão em y = 160, de 0 a 320; parede de 320 em diante e antes de 0.
local world = {solid = function(x, y) return y >= 160 or x < 0 or x >= 320 end}
local function run(foe, hero, seconds, each)
  local shots = {}
  for i = 1, math.floor(seconds / DT) do
    local shot = foes.step(foe, card(foe.kind), world, hero, DT)
    if shot then shots[#shots + 1] = shot end
    if each then each(i, shot) end
  end
  return shots
end
local far = {x = 5000, y = 160}

teste("o caco anda de uma parede à outra, e não cai no buraco", function()
  local foe, least, most = foes.new("caco", card("caco"), 160, 160), 999, 0
  run(foe, far, 30, function() least, most = math.min(least, foe.x), math.max(most, foe.x) end)
  assert(least > 5 and least < 16 and most < 315 and most > 300, least .. " a " .. most)
  local hole = {solid = function(x, y) return y >= 160 and not (x > 100 and x < 140) end}
  foe = foes.new("caco", card("caco"), 180, 160)
  for _ = 1, 600 do foes.step(foe, card("caco"), hole, far, DT); assert(foe.x > 140) end
end)

teste("o pingo persegue quem chega perto, e volta para casa", function()
  local foe = foes.new("pingo", card("pingo"), 160, 80)
  run(foe, {x = 200, y = 110}, 3)
  assert(math.abs(foe.x - 200) < 4 and math.abs(foe.y - 108) < 4, foe.x .. " " .. foe.y)
  run(foe, far, 6)
  assert(math.abs(foe.x - 160) < 4 and math.abs(foe.y - 80) < 4)
end)

teste("a bolota agacha antes de saltar, e cai no chão", function()
  local foe, warned, flew = foes.new("bolota", card("bolota"), 100, 160), nil, nil
  run(foe, {x = 180, y = 160}, 4, function(i)
    if foe.mode == "warn" and not warned then warned = i end
    if foe.mode == "air" and not flew then flew = i end
    assert(foe.y <= 160)
  end)
  assert(warned and flew and (flew - warned) * DT >= card("bolota").aviso - DT, "saltou sem avisar")
  assert(foe.x > 130, "não foi para o lado dela")
end)

teste("a fuligem avisa, e cospe para onde a Moringa estava", function()
  local foe, warned = foes.new("fuligem", card("fuligem"), 100, 160), nil
  local hero, when = {x = 200, y = 160}, nil
  local shots = run(foe, hero, 3, function(i, shot)
    if foe.mode == "warn" and not warned then warned, hero.x = i, 20 end   -- ela foge assim que vê o aviso
    when = when or shot and i
  end)
  assert(#shots == 1 and (when - warned) * DT >= card("fuligem").aviso - DT)
  assert(shots[1].vx > 0, "mirou em quem já tinha saído")
  assert(#run(foes.new("fuligem", card("fuligem"), 100, 160), far, 5) == 0, "cuspiu em quem está longe")
end)

teste("o tiro acaba na parede e com o tempo", function()
  local shot, n = {x = 300, y = 100, vx = 100, vy = 0, life = 4}, 0
  while foes.fly(shot, world, DT) do n = n + 1 end
  assert(n > 5 and n < 15)
end)

teste("cada bicho aguenta o que a ficha diz, e leva o tranco para longe", function()
  for _, kind in ipairs(fichas("bicho")) do
    local foe = foes.new(kind, card(kind), 160, 160)
    for i = 1, card(kind).vida do assert(foes.hit(foe, 1, 100) == (i == card(kind).vida), kind) end
    local x = foe.x
    foes.step(foe, card(kind), world, far, DT)
    assert(kind == "fuligem" and foe.x == x or foe.x > x, kind)
  end
end)

teste("todo bicho do desenho tem ficha, tamanho e quadros, e o contrário", function()
  local rooms = incluir("regras/rooms.lua")
  local drawn, sheet = {}, ler_texto("arte/bichos.quadros.toml")
  for _, kind in pairs(rooms.foes) do drawn[kind] = true; assert(ficha("bicho", kind, "vida") and foes.size[kind] and sheet:find("\n[" .. kind .. "]\n", 1, true), kind .. ": falta a ficha, o tamanho ou os quadros") end
  for _, kind in ipairs(fichas("bicho")) do assert(drawn[kind], kind .. " não tem letra no desenho") end
end)
