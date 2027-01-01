-- SPDX-License-Identifier: MIT
-- A Moringa, sem física: o que ela pede, com o que tem e com o que há em volta.
local hero = incluir("regras/hero.lua")
local DT = 1 / 60
local card = setmetatable({}, {__index = function(_, field) return ficha("moringa", "moringa", field) end})

local function want(t) return setmetatable(t or {}, {__index = {way = 0, jump = false, held = false, down = false, strike = false}}) end
local function is(t) return setmetatable(t or {}, {__index = {ground = false, wall = 0, vx = 0, vy = 0}}) end
local function has(out, name)
  for _, e in ipairs(out.events) do if e == name then return true end end
  return false
end
local floor = is{ground = true}

teste("pula do chão, e soltar a tecla corta a subida", function()
  local h = hero.new()
  local out = hero.step(h, want{jump = true, held = true}, floor, {}, card, DT)
  assert(out.jump and has(out, "jump") and not out.cut)
  out = hero.step(h, want{}, is{vy = -100}, {}, card, DT)
  assert(out.cut and not hero.step(h, want{held = true}, is{vy = -100}, {}, card, DT).cut)
end)

teste("quem acabou de sair da beira ainda pula, sem gastar o segundo", function()
  local h = hero.new()
  hero.step(h, want{}, floor, {duplo = true}, card, DT)
  for _ = 1, 3 do hero.step(h, want{}, is{vy = 20}, {duplo = true}, card, DT) end
  local out = hero.step(h, want{jump = true}, is{vy = 30}, {duplo = true}, card, DT)
  assert(out.jump and has(out, "jump") and not has(out, "steam"))
  assert(has(hero.step(h, want{jump = true}, is{vy = -30}, {duplo = true}, card, DT), "steam"))
end)

teste("o vapor sai uma vez no ar, e volta no chão", function()
  local h, air = hero.new(), is{vy = -30}
  h.air = 1
  assert(not has(hero.step(h, want{jump = true}, air, {}, card, DT), "steam"))
  assert(has(hero.step(h, want{jump = true}, air, {duplo = true}, card, DT), "steam"))
  assert(not has(hero.step(h, want{jump = true}, air, {duplo = true}, card, DT), "steam"))
  hero.step(h, want{}, floor, {duplo = true}, card, DT)
  h.air = 1
  assert(has(hero.step(h, want{jump = true}, air, {duplo = true}, card, DT), "steam"))
end)

teste("só com a garra se pula na parede, para longe dela e sem voltar na hora", function()
  local h, wall = hero.new(1), is{wall = 1, vy = 80}
  assert(not has(hero.step(h, want{way = 1, jump = true}, wall, {}, card, DT), "kick"))
  local out = hero.step(h, want{way = 1, jump = true}, wall, {garra = true}, card, DT)
  assert(has(out, "kick") and out.launch[1] < 0 and out.launch[2] < 0 and h.way == -1)
  assert(hero.step(h, want{way = 1}, is{vy = -200}, {garra = true}, card, DT).way == -1)
  for _ = 1, 20 do hero.step(h, want{way = 1}, is{vy = -100}, {garra = true}, card, DT) end
  assert(hero.step(h, want{way = 1}, is{vy = -50}, {garra = true}, card, DT).way == 1)
end)

teste("na parede ela escorrega devagar", function()
  local h = hero.new()
  local out = hero.step(h, want{way = 1}, is{wall = 1, vy = 200}, {garra = true}, card, DT)
  assert(out.launch and out.launch[2] == card.parede_desce and h.on_wall)
  assert(not hero.step(h, want{way = 1}, is{wall = 1, vy = 200}, {}, card, DT).launch)
end)

teste("o peso só com a habilidade, e acaba batendo no chão", function()
  local h = hero.new()
  assert(not hero.step(h, want{down = true}, is{vy = 10}, {}, card, DT).heavy)
  assert(hero.step(h, want{down = true}, is{vy = 10}, {peso = true}, card, DT).heavy)
  assert(hero.step(h, want{way = 1}, is{vy = 300}, {peso = true}, card, DT).way == 0)
  assert(has(hero.step(h, want{}, floor, {peso = true}, card, DT), "slam") and not h.heavy)
  assert(hero.step(h, want{down = true}, floor, {peso = true}, card, DT).drop)
end)

teste("o golpe alcança à frente, e tem de descansar", function()
  local h = hero.new(-1)
  assert(not hero.reach(h, 100, 100))
  assert(has(hero.step(h, want{strike = true}, floor, {}, card, DT), "strike"))
  assert(hero.reach(h, 100, 100) < 100)
  assert(not has(hero.step(h, want{strike = true}, floor, {}, card, DT), "strike"))
  for _ = 1, 20 do hero.step(h, want{}, floor, {}, card, DT) end
  assert(not hero.reach(h, 100, 100) and has(hero.step(h, want{strike = true}, floor, {}, card, DT), "strike"))
end)

teste("ferida, fica a salvo por um tempo, e o tranco é para longe", function()
  local h = hero.new()
  local push = hero.hurt_by(h, 100, 120)
  assert(push[1] < 0 and push[2] < 0 and not hero.hurt_by(h, 100, 120))
  for _ = 1, 60 * 1.3 do hero.step(h, want{}, floor, {}, card, DT) end
  assert(hero.hurt_by(h, 100, 80)[1] > 0)
end)
