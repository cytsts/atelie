-- SPDX-License-Identifier: MIT
-- A câmera: não sai da sala, não sobe a cada pulo e não dá tranco. E o mapa: as salas vistas, com as passagens certas.
local camera = incluir("regras/camera.lua")
local chart = incluir("regras/chart.lua")
local world = incluir("testes/apoio/world.lua")
local DT = 1 / 60

teste("fica dentro da sala, e numa sala baixa não sobe nem desce", function()
  local r = world.rooms.b2
  local c = camera.new(r.left + 10, r.top + 140, 1, r)
  for i = 0, 600 do
    local x, y = camera.step(c, r.left + i, r.top + 140 - i % 60, 1, i % 60 == 0, r, DT)
    assert(x >= r.left + 160 and x <= r.right - 160 and y == r.top + 88)
  end
end)

teste("não acompanha um pulo, e acompanha quem sobe ou cai", function()
  local r = world.rooms.c2
  local c = camera.new(r.left + 100, r.top + 250, 1, r)
  local _, before = camera.step(c, r.left + 100, r.top + 250, 1, true, r, DT)
  for i = 1, 40 do camera.step(c, r.left + 100, r.top + 250 - i, 1, false, r, DT) end
  assert(math.abs(c.y - before) < 1, "subiu com o pulo")
  for _ = 1, 120 do camera.step(c, r.left + 100, r.top + 160, 1, true, r, DT) end
  assert(c.y < before - 60, "não foi atrás de quem subiu")
end)

teste("virar de lado não dá tranco", function()
  local r = world.rooms.c1
  local c = camera.new(r.left + 300, r.top + 140, 1, r)
  for _ = 1, 60 do camera.step(c, r.left + 300, r.top + 140, 1, true, r, DT) end
  for _ = 1, 60 do
    local before = c.x
    camera.step(c, r.left + 300, r.top + 140, -1, true, r, DT)
    assert(math.abs(c.x - before) < 1.5)
  end
end)

teste("o mapa mostra só o que se viu, e diz onde se está", function()
  local r = world.rooms.b1
  local cells = chart.cells(world, {b1 = true}, r.left + 50, r.top + 100)
  assert(#cells == 1 and cells[1].here and cells[1].save and cells[1].area == 1)
  assert(cells[1].house == 8 and cells[1].piece == 0 * 27 + 1 * 9 + 0 * 3 + 0, "b1 só abre para a direita: " .. cells[1].piece)
  local two = chart.cells(world, {b1 = true, b2 = true}, r.left + 50, r.top + 100)
  assert(#two == 3 and two[2].piece == 0 * 27 + 2 * 9 + 1 * 3 + 1 and two[3].piece == 1 * 27 + 1 * 9 + 0 * 3 + 2)
end)

teste("todo tamanho de sala tem o mapa que limita a câmera", function()
  for _, id in ipairs(world.order) do
    local r = world.rooms[id]
    local map = ler_texto(("mapas/limite-%dx%d.mapa.toml"):format(r.w, r.h))
    assert(map:find(("y%d.x%d ="):format(r.lines - 1, (r.cols - 1) // 16 * 16), 1, true), id .. ": o mapa não vai até o canto da sala")
  end
end)

teste("duas salas não caem na mesma casa do mapa, e todas cabem", function()
  local seen, houses = {}, {}
  for _, id in ipairs(world.order) do seen[id] = true end
  for _, c in ipairs(chart.cells(world, seen, 0, 0)) do
    assert(not houses[c.house] and c.house >= 1 and c.house <= chart.cols * chart.lines)
    houses[c.house] = true
  end
end)
