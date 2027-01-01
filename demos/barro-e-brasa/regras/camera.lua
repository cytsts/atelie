-- SPDX-License-Identifier: MIT
-- A câmera: segue devagar, olha um pouco para a frente e só sobe quando a Moringa pisa em outro chão. É o que evita o enjoo.
local camera = {wide = 320, high = 180, ahead = 26, floor_gap = 34, free = 68}

local function clamp(at, from, to, size)                     -- a sala menor que a tela fica no meio
  if to - from <= size then return (from + to) / 2 end
  return math.max(from + size / 2, math.min(to - size / 2, at))
end

function camera.place(c, room)
  return clamp(c.x, room.left, room.right, camera.wide), clamp(c.y, room.top, room.bottom, camera.high)
end

function camera.new(x, y, way, room)
  local c = {x = x + way * camera.ahead, y = y - camera.floor_gap, look = way * camera.ahead, floor = y}
  c.x, c.y = camera.place(c, room)
  return c
end

function camera.step(c, x, y, way, ground, room, dt)
  c.look = c.look + (way * camera.ahead - c.look) * math.min(1, dt * 1.8)
  if ground or y > c.floor then c.floor = y elseif y < c.floor - camera.free then c.floor = y + camera.free end
  c.x = c.x + (x + c.look - c.x) * math.min(1, dt * 7)
  c.y = c.y + (c.floor - camera.floor_gap - c.y) * math.min(1, dt * 5)
  c.x, c.y = camera.place(c, room)
  return c.x, c.y
end

return camera
