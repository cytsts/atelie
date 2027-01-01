-- SPDX-License-Identifier: MIT
-- O caminho mais curto da pessoa até uma casa, sem empurrar nada: é o que faz o toque num lugar do chão. Não conhece tela, e não muda a partida.
local rules = incluir("regras/rules.lua")
local WAYS = {"left", "right", "up", "down"}

-- A lista de direções até a casa `to`, como {"left", "up"}; vazia, se a pessoa já está lá. Sem caminho livre, nil.
return function(level, game, to)
  local boxes = {}
  for _, cell in ipairs(game.boxes) do boxes[cell] = true end
  if not level.inside[to] or boxes[to] then return nil end
  local step = {}
  for _, way in ipairs(WAYS) do step[way] = rules.distance(level, way) end
  local came, queue, head = {[game.player] = "start"}, {game.player}, 1
  while queue[head] and not came[to] do
    local cell = queue[head]
    head = head + 1
    for _, way in ipairs(WAYS) do
      local beside = cell + step[way]
      if level.inside[beside] and not boxes[beside] and not came[beside] then
        came[beside], queue[#queue + 1] = way, beside
      end
    end
  end
  if not came[to] then return nil end
  local back, moves = {}, {}
  while to ~= game.player do
    back[#back + 1] = came[to]
    to = to - step[came[to]]
  end
  for index = #back, 1, -1 do moves[#moves + 1] = back[index] end
  return moves
end
