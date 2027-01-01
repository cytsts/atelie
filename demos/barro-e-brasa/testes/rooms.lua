-- SPDX-License-Identifier: MIT
-- As salas: o desenho em texto é lido, conferido e recusado quando está errado.
local rooms = incluir("regras/rooms.lua")
local state = incluir("regras/state.lua")
local world = incluir("testes/apoio/world.lua")

local function room_of(...)
  local rows = {...}
  while #rows < 11 do rows[#rows + 1] = ("#"):rep(20) end
  return rooms.load("s 0 0 1 1 barreiro", function() return table.concat(rows, "\n") end).rooms.s
end

teste("o mundo inteiro se lê, em três áreas, com de doze a dezesseis salas", function()
  local areas = {}
  for _, id in ipairs(world.order) do areas[world.rooms[id].area] = true end
  assert(#world.order >= 12 and #world.order <= 16)
  assert(state.count(areas) == 3)
  rooms.passages(world)                                      -- recusa beira aberta para o nada, e passagem tapada do outro lado
end)

teste("duas salas não ficam no mesmo lugar", function()
  local taken = {}
  for _, id in ipairs(world.order) do
    local r = world.rooms[id]
    for x = r.x, r.x + r.w - 1 do
      for y = r.y, r.y + r.h - 1 do
        local k = x .. "," .. y
        assert(not taken[k], id .. " está em cima de " .. tostring(taken[k]))
        taken[k] = id
      end
    end
  end
end)

teste("desenho errado é recusado, e diz onde", function()
  local function wrong(rows, words)
    local ok, why = pcall(rooms.load, "s 0 0 1 1 barreiro", function() return table.concat(rows, "\n") end)
    assert(not ok and why:find(words, 1, true), tostring(why))
  end
  local rows = {}
  for i = 1, 11 do rows[i] = ("#"):rep(20) end
  rows[3] = ("#"):rep(19)
  wrong(rows, "a linha 3 tem 19 letras")
  rows[3] = ("#"):rep(19) .. "?"
  wrong(rows, "a linha 3 tem ?")
  rows[3] = nil
  wrong({rows[1]}, "tem 1 linhas, e pede 11")
end)

teste("porta e chão rachado seguram até se abrirem", function()
  local r, game = room_of("#a%" .. ("."):rep(17)), state.new()
  assert(rooms.solid(r, game, 20, 8) and rooms.solid(r, game, 40, 8) and not rooms.solid(r, game, 56, 8))
  game.doors.a, game.cracked.s = true, true
  assert(rooms.solid(r, game, 8, 8) and not rooms.solid(r, game, 20, 8) and not rooms.solid(r, game, 40, 8))
end)

teste("a porta do chefe só fecha na luta", function()
  local r, game = room_of("x" .. ("."):rep(19)), state.new()
  assert(not rooms.solid(r, game, 8, 8) and rooms.solid(r, game, 8, 8, true))
end)

teste("o perigo fica na metade de baixo da casa", function()
  local r = room_of("^~" .. ("."):rep(18))
  assert(rooms.hazard(r, 8, 12) == "spikes" and rooms.hazard(r, 20, 12) == "embers" and not rooms.hazard(r, 8, 4) and not rooms.hazard(r, 40, 12))
end)

teste("os retângulos cobrem toda parede, e só ela, sem passar por cima um do outro", function()
  for _, id in ipairs(world.order) do
    local r, count = world.rooms[id], {}
    for _, b in ipairs(rooms.boxes(r, function(c) return c == "#" end, 2)) do
      for y = b.y, b.y + b.h - 1, 16 do
        for x = b.x, b.x + b.w - 1, 16 do
          local col, row = rooms.cell_at(r, x, y)
          assert(rooms.letter(r, col, row) == "#", id .. ": um retângulo passa por cima do vazio")
          count[row * 1000 + col] = (count[row * 1000 + col] or 0) + 1
        end
      end
    end
    for row = -2, r.lines + 1 do
      for col = -2, r.cols + 1 do
        assert((count[row * 1000 + col] or 0) == (rooms.letter(r, col, row) == "#" and 1 or 0), id .. ": a casa " .. col .. ", " .. row)
      end
    end
    coroutine.yield()
  end
end)

teste("cada sala com chefe ou habilidade tem um forninho nela ou ao lado", function()
  local saves, near = {}, {}
  for _, id in ipairs(world.order) do
    for _, t in ipairs(rooms.things(world.rooms[id])) do if t.kind == "save" then saves[id] = true end end
  end
  for _, p in ipairs(rooms.passages(world)) do if saves[p.to] then near[p.from] = true end end
  for _, id in ipairs(world.order) do
    for _, t in ipairs(rooms.things(world.rooms[id])) do
      if t.kind == "boss" or t.kind == "skill" and t.letter ~= "3" then assert(saves[id] or near[id], id .. ": longe de um forninho") end
    end
  end
  assert(state.count(saves) >= 5)
end)

teste("o que fica no chão tem chão embaixo", function()
  for _, id in ipairs(world.order) do
    local room = world.rooms[id]
    for _, t in ipairs(rooms.things(room)) do
      local below = rooms.letter(room, t.col, t.row + 1)
      assert(t.letter == "p" or t.letter == "M" or below:match("[#=%%]"), ("%s: %s boia na coluna %d, fileira %d"):format(id, t.letter, t.col, t.row))
    end
  end
end)
