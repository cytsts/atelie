-- SPDX-License-Identifier: MIT
-- O mapa: de cada sala vista, um quadro por tela, com as paredes e as passagens. Não conhece a tela em que aparece.
local rooms = incluir("regras/rooms.lua")
local chart = {cols = 7, lines = 4, areas = {"barreiro", "cisterna", "fornalha"}}

-- De um lado de uma tela da sala: 0 é parede, 1 é passagem e 2 é a mesma sala.
local function side(room, cx, cy, dx, dy)
  local nx, ny = cx + dx, cy + dy
  if nx >= 0 and nx < room.w and ny >= 0 and ny < room.h then return 2 end
  local W, H = rooms.wide, rooms.high
  for i = 0, (dx ~= 0 and H or W) - 1 do
    local col = dx > 0 and (cx + 1) * W - 1 or dx < 0 and cx * W or cx * W + i
    local row = dy > 0 and (cy + 1) * H - 1 or dy < 0 and cy * H or cy * H + i
    if rooms.legend[rooms.letter(room, col, row)] ~= "wall" then return 1 end
  end
  return 0
end

-- {casa, número do pedaço, fileira da área, se está aqui, se tem forninho}. A casa conta do um, da esquerda para a direita e de cima para baixo.
function chart.cells(world, seen, here_x, here_y)
  local list = {}
  for _, id in ipairs(world.order) do
    if seen[id] then
      local room, area, save = world.rooms[id], 1, nil
      for i, name in ipairs(chart.areas) do if name == room.area then area = i end end
      for _, t in ipairs(rooms.things(room)) do if t.kind == "save" then save = t end end
      for cy = 0, room.h - 1 do
        for cx = 0, room.w - 1 do
          local left, top = room.left + cx * rooms.wide * rooms.tile, room.top + cy * rooms.high * rooms.tile
          local function within(x, y) return x >= left and x < left + rooms.wide * rooms.tile and y > top and y <= top + rooms.high * rooms.tile end
          list[#list + 1] = {
            house = (room.y + cy) * chart.cols + room.x + cx + 1,
            piece = side(room, cx, cy, 0, -1) * 27 + side(room, cx, cy, 1, 0) * 9 + side(room, cx, cy, 0, 1) * 3 + side(room, cx, cy, -1, 0),
            area = area, here = within(here_x, here_y), save = save ~= nil and within(save.x, save.y),
          }
        end
      end
    end
  end
  return list
end

return chart
