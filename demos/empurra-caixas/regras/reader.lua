-- SPDX-License-Identifier: MIT
-- Lê uma fase do texto: a linha do nome e o desenho. Antes do desenho, linha que começa com ; é recado, e não conta. Fase errada é recusada, com a linha e o motivo.
-- O que cada letra do desenho quer dizer está no README.
local reader = {
  LARGEST = 32,                                                -- casas de cada lado: a fase inteira se lê numa chamada
  LONGEST_LINE = 200, LONGEST_TEXT = 8192,                     -- em bytes: tirar espaços de uma linha enorme demora, e o teto de instruções não vê
}

local MEANS = {
  ["#"] = {wall = true}, [" "] = {}, ["$"] = {box = true}, ["."] = {goal = true}, ["@"] = {player = true},
  ["*"] = {box = true, goal = true}, ["+"] = {player = true, goal = true},
}

local function at(line, why) return nil, "linha " .. line .. ": " .. why end

-- As linhas do desenho, o nome e em que linha o desenho começa.
local function split(text)
  if #text > reader.LONGEST_TEXT then return at(1, "o texto da fase tem no máximo " .. reader.LONGEST_TEXT .. " letras") end
  text = text:gsub("^\u{FEFF}", "")                           -- a marca que alguns editores põem no começo do arquivo, e não se vê
  local rows, name, top, ended, number = {}, nil, nil, false, 0
  for line in (text .. "\n"):gmatch("(.-)\n") do
    number = number + 1
    if #line > reader.LONGEST_LINE then return at(number, "a linha tem no máximo " .. reader.LONGEST_LINE .. " letras") end
    line = line:gsub("%s+$", "")
    if line == "" then
      ended = top ~= nil
    elseif not top and line:sub(1, 1) == ";" then             -- um recado
    elseif not name then
      name = line:match("^nome:%s*(.+)")
      if not name then return at(number, "a fase começa com o nome dela, como 'nome: A ponte'") end
    elseif ended then
      return at(number, "sobrou texto depois do desenho, que não tem linha vazia no meio")
    else
      top = top or number
      if #line > reader.LARGEST then return at(number, "o desenho tem no máximo " .. reader.LARGEST .. " casas de largura") end
      rows[#rows + 1] = line
      if #rows > reader.LARGEST then return at(number, "o desenho tem no máximo " .. reader.LARGEST .. " linhas") end
    end
  end
  if not top then return at(number, name and "falta o desenho" or "a fase está vazia") end
  return rows, name, top
end

-- As casas aonde se chega andando, como se não houvesse caixa. Se alguma dá para fora do desenho, devolve nil e a casa.
local function inside(level)
  local width, last = level.width, level.width * level.height
  local seen, queue = {[level.player] = true}, {level.player}
  local head = 1
  while queue[head] do
    local cell = queue[head]
    head = head + 1
    local column = (cell - 1) % width
    if column == 0 or column == width - 1 or cell <= width or cell > last - width then return nil, cell end
    for _, way in ipairs({-1, 1, -width, width}) do
      local next_cell = cell + way
      if not level.walls[next_cell] and not seen[next_cell] then
        seen[next_cell] = true
        queue[#queue + 1] = next_cell
      end
    end
  end
  return seen
end

-- A fase, ou nil e o motivo. Cada lista abaixo vai de 1 a width * height:
--   walls     onde há parede
--   inside    o chão de dentro, aonde se chega, também debaixo de caixa; casa que não é dele nem parede é o lado de fora
--   goals     onde há um lugar de caixa
--   corners   os cantos fora do lugar: caixa que entra num deles não sai mais
-- Além delas: name, drawing (o desenho, como veio), width, height, player (a casa da pessoa) e boxes (as casas das caixas).
function reader.read(text)
  local rows, name, top = split(text)
  if not rows then return nil, name end
  local level = {name = name, drawing = table.concat(rows, "\n"), width = 0, height = #rows, walls = {}, inside = {}, goals = {}, corners = {}, boxes = {}}
  for _, row in ipairs(rows) do level.width = math.max(level.width, #row) end

  local places = {}
  for y, row in ipairs(rows) do
    for x = 1, level.width do
      local letter = x > #row and " " or row:sub(x, x)
      local what, cell = MEANS[letter], (y - 1) * level.width + x
      if not what then return at(top + y - 1, "coluna " .. x .. ": só valem os sinais # $ . @ * + e o espaço") end
      level.walls[cell], level.goals[cell], level.corners[cell] = what.wall or false, what.goal or false, false
      if what.box then level.boxes[#level.boxes + 1] = cell end
      if what.goal then places[#places + 1] = cell end
      if what.player then
        if level.player then return at(top + y - 1, "coluna " .. x .. ": é a segunda pessoa, e a fase tem uma só") end
        level.player = cell
      end
    end
  end

  local function line_of(cell) return top + (cell - 1) // level.width end
  local boxes = level.boxes
  if not level.player then return at(top, "o desenho que começa aqui não tem pessoa: falta um @, ou um + se ela está num lugar") end
  if #boxes == 0 then return at(top, "o desenho que começa aqui não tem caixa") end
  if #boxes ~= #places then
    local extra = #boxes > #places and boxes[#places + 1] or places[#boxes + 1]
    return at(line_of(extra), "caixas e lugares têm de ser em número igual: são " .. #boxes .. " e " .. #places .. ", e a sobra começa aqui")
  end

  local reached, hole = inside(level)
  if not reached then return at(line_of(hole), "a fase está aberta: andando, a pessoa sai do desenho por aqui") end
  local solved = true
  for index, cell in ipairs(boxes) do
    if not reached[cell] then return at(line_of(cell), "a pessoa não chega a esta caixa") end
    if not reached[places[index]] then return at(line_of(places[index]), "a pessoa não chega a este lugar") end
    solved = solved and level.goals[cell]
  end
  if solved then return at(top, "o desenho que começa aqui já está resolvido") end

  for cell = 1, level.width * level.height do level.inside[cell] = reached[cell] or false end
  for cell in pairs(reached) do
    local sides = level.walls[cell - 1] or level.walls[cell + 1]
    local ends = level.walls[cell - level.width] or level.walls[cell + level.width]
    level.corners[cell] = not level.goals[cell] and sides and ends
  end
  return level
end

return reader
