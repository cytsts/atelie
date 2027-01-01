-- SPDX-License-Identifier: MIT
-- Acha a solução com menos passos de uma fase, ou prova que não há nenhuma até um limite. Não usa as regras do jogo: anda por conta própria,
-- e assim uma confere a outra.
--
-- Olha todas as situações a um passo do começo, depois a dois, e assim por diante: a primeira resolvida é a mais curta. Uma situação cabe num
-- inteiro: 58 bits dizem que casas têm caixa, e 6, onde está a pessoa. Por isso a fase tem no máximo 58 casas de chão.
local solver = {MOST_FLOOR = 58, REST = 2000}                  -- a cada REST situações, o teste descansa: o teto de instruções recomeça

local LETTERS = {"l", "r", "u", "d"}

-- O chão numerado de 0 em diante, o vizinho de cada casa nos quatro lados, e quantos empurrões faltam dali ao lugar mais perto.
local function map(level)
  local number, cells, near = {[level.player] = 0}, {level.player}, {{}, {}, {}, {}}
  local ways = {-1, 1, -level.width, level.width}
  local head = 1
  while cells[head] do
    for side, way in ipairs(ways) do
      local cell = cells[head] + way
      if not level.walls[cell] then
        if not number[cell] then number[cell], cells[#cells + 1] = #cells, cell end
        near[side][head - 1] = number[cell]
      end
    end
    head = head + 1
  end

  -- De cada lugar, puxa uma caixa sozinha para trás. Casa aonde ela não chega não leva a lugar nenhum: fica sem número.
  local far, queue, goals = {}, {}, 0
  for index, cell in ipairs(cells) do
    if level.goals[cell] then far[index - 1], queue[#queue + 1], goals = 0, index - 1, goals | 1 << index - 1 end
  end
  head = 1
  while queue[head] do
    local cell = queue[head]
    for side = 1, 4 do
      local back = near[side][cell]
      if back and near[side][back] and not far[back] then far[back], queue[#queue + 1] = far[cell] + 1, back end
    end
    head = head + 1
  end

  local boxes = 0
  for _, cell in ipairs(level.boxes) do boxes = boxes | 1 << number[cell] end
  return near, far, goals, boxes, #cells
end

-- Os passos, do fim para o começo: de cada situação procura uma do passo anterior que leve a ela.
local function trail(near, seen, state)
  local opposite, letters = {2, 1, 4, 3}, {}
  local steps = seen[state]
  while steps > 0 do
    local player, boxes = state & 63, state >> 6
    local before, letter
    for side = 1, 4 do
      local from, ahead = near[opposite[side]][player], near[side][player]
      if from and boxes >> from & 1 == 0 then
        local walked, pushed = boxes << 6 | from, ahead and (boxes ~ 1 << ahead | 1 << player) << 6 | from
        if seen[walked] == steps - 1 then before, letter = walked, LETTERS[side] end
        if ahead and boxes >> ahead & 1 == 1 and seen[pushed] == steps - 1 then before, letter = pushed, LETTERS[side]:upper() end
      end
    end
    state, steps, letters[steps] = before, steps - 1, letter
  end
  return table.concat(letters)
end

-- A solução mais curta, ou nil se não há; e quantas situações olhou. Com `limit`, só procura as de até esse tanto de passos.
function solver.shortest(level, limit)
  local near, far, goals, boxes, floor = map(level)
  if floor > solver.MOST_FLOOR then error("a fase tem " .. floor .. " casas de chão, e aqui cabem " .. solver.MOST_FLOOR) end
  limit = limit or math.maxinteger
  local need = 0                                              -- cada caixa ainda precisa pelo menos dos empurrões dela até o lugar mais perto
  for cell = 0, floor - 1 do
    if boxes >> cell & 1 == 1 then
      if not far[cell] then return nil, 0 end
      need = need + far[cell]
    end
  end

  local seen, count = {[boxes << 6] = 0}, 1
  local now, needs, steps = {boxes << 6}, {need}, 0
  while #now > 0 and steps < limit do
    steps = steps + 1
    local after, after_needs = {}, {}
    for index, state in ipairs(now) do
      if index % solver.REST == 0 then coroutine.yield() end
      local player, here = state & 63, state >> 6
      for side = 1, 4 do
        local to = near[side][player]
        local all, left = here, needs[index]
        if to and here >> to & 1 == 1 then
          local beyond = near[side][to]
          if beyond and far[beyond] and here >> beyond & 1 == 0 then
            all, left = here ~ 1 << to | 1 << beyond, left - far[to] + far[beyond]
          else
            to = nil
          end
        end
        local next_state = to and all << 6 | to
        if to and steps + left <= limit and not seen[next_state] then
          seen[next_state], count = steps, count + 1
          if all == goals then return trail(near, seen, next_state), count end
          after[#after + 1], after_needs[#after_needs + 1] = next_state, left
        end
      end
    end
    now, needs = after, after_needs
    coroutine.yield()
  end
  return nil, count
end

return solver
