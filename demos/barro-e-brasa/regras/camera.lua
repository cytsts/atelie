-- SPDX-License-Identifier: MIT
-- A câmera: segue devagar, olha um pouco para a frente e só sobe quando a Moringa pisa em outro chão. É o que evita o enjoo.
-- Não conhece a sala: quem a segura na beira é o motor, por `camera.limite`, que sabe o tamanho da janela. Numa em pé cabem só 240 pontos.
local camera = {ahead = 26, floor_gap = 34, free = 68}

function camera.new(x, y, way)
  return {x = x + way * camera.ahead, y = y - camera.floor_gap, look = way * camera.ahead, floor = y}
end

function camera.step(c, x, y, way, ground, dt)
  c.look = c.look + (way * camera.ahead - c.look) * math.min(1, dt * 1.8)
  if ground or y > c.floor then c.floor = y elseif y < c.floor - camera.free then c.floor = y + camera.free end
  c.x = c.x + (x + c.look - c.x) * math.min(1, dt * 7)
  c.y = c.y + (c.floor - camera.floor_gap - c.y) * math.min(1, dt * 5)
  return c.x, c.y
end

return camera
