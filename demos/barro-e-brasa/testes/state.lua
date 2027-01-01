-- SPDX-License-Identifier: MIT
-- A partida: guardar e recuperar devolve tudo, e apagar-se não perde o que o forninho tem.
local state = incluir("regras/state.lua")

local function same(a, b, where)
  if type(a) ~= "table" then return assert(a == b, where .. ": " .. tostring(a) .. " e " .. tostring(b)) end
  for k, v in pairs(a) do same(v, b[k], where .. "." .. k) end
  for k in pairs(b) do assert(a[k] ~= nil, where .. "." .. k .. " a mais") end
end

teste("guardar e recuperar devolve lugar, habilidades e portas", function()
  local game = state.new()
  state.mark(game.skills, "duplo")
  state.mark(game.doors, "a")
  state.mark(game.cracked, "b2")
  state.jug(game, "b1")
  state.rest(game, "c4", 2000.5, 320)
  assert(not guardar(game, 1))
  local back = recuperar(1)
  same(game, back, "partida")
  assert(back.room == "c4" and back.x == 2000.5 and back.y == 320 and back.skills.duplo and back.doors.a and back.cracked.b2 and back.jugs.b1 and back.life == 5)
end)

teste("o cântaro aumenta a brasa uma vez só", function()
  local game = state.new()
  state.hurt(game, 2)
  assert(state.jug(game, "b1") and game.top == 5 and game.life == 5)
  assert(not state.jug(game, "b1") and game.top == 5)
end)

teste("a brasa não passa do que cabe nem de zero", function()
  local game = state.new()
  assert(not state.heal(game, 1) and game.life == game.top)
  assert(not state.hurt(game, 3) and game.life == 1)
  assert(state.heal(game, 1) and game.life == 2)
  assert(state.hurt(game, 9) and game.life == 0)
end)

teste("apagar-se volta ao forninho, e só o tempo e as quedas seguem", function()
  local game = state.new()
  guardar(game, 1)
  game.skills.garra, game.time, game.falls = true, 90, 2
  local after = state.back(game, recuperar(1))
  assert(not after.skills.garra and after.time == 90 and after.falls == 3 and after.room == "b1")
end)

teste("partida da versão 1 abre convertida, e quem tinha vencido ainda vê o fim", function()
  local old = state.new()
  old.version, old.ended, old.heard, old.boss, old.skills.duplo = 1, nil, {}, true, true
  guardar(old, 1)
  local game = state.load(recuperar(1))
  assert(game.version == state.version and game.ended == false and game.boss and game.skills.duplo and game.heard == nil)
  same(state.new(), state.load(state.new()), "a de hoje")
end)

teste("partida mais nova, ou sem versão, não abre, e diz por quê", function()
  for _, version in ipairs{state.version + 1, 0, "dois"} do
    local game, why = state.load({version = version})
    assert(game == nil and why == "versão", tostring(version))
  end
  local game, why = state.load(nil)
  assert(game == nil and why == "vazia")
end)

teste("os cântaros das salas são os da conta, e o placar tem uma brasa para cada", function()
  local world, rooms, jugs, lights = incluir("testes/apoio/world.lua"), incluir("regras/rooms.lua"), 0, 0
  for _, id in ipairs(world.order) do
    for _, t in ipairs(rooms.things(world.rooms[id])) do if t.kind == "jug" then jugs = jugs + 1 end end
  end
  for _ in ler_texto("telas/placar.tela.toml"):gmatch("%[brasa%d+%]") do lights = lights + 1 end
  assert(jugs == state.most_jugs and lights == state.start_life + jugs, jugs .. " cântaros, e " .. lights .. " brasas")
end)
