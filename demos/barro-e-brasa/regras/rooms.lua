-- SPDX-License-Identifier: MIT
-- As salas: lê o mundo e os desenhos em texto, e responde o que há em cada lugar. Não conhece cena, tela nem física.
-- Lugares e medidas em pontos do mundo inteiro; a casa de uma sala conta do zero, a partir do canto dela.
local rooms = {tile = 16, wide = 20, high = 11}              -- a casa em pontos, e a tela em casas
local T = rooms.tile

-- O que cada letra do desenho quer dizer. Veja a legenda no README.
rooms.legend = {
  ["#"] = "wall", ["."] = "empty", ["="] = "ledge", ["^"] = "spikes", ["~"] = "embers", ["%"] = "cracked",
  a = "door", b = "door", c = "door", x = "door", A = "lever", B = "lever", C = "lever",
  S = "save", ["@"] = "start", ["1"] = "skill", ["2"] = "skill", ["3"] = "skill", V = "jug", j = "jar",
  k = "foe", p = "foe", g = "foe", f = "foe", X = "boss", M = "lift",
}
rooms.skills = {["1"] = "duplo", ["2"] = "garra", ["3"] = "peso"}
rooms.foes = {k = "caco", p = "pingo", g = "bolota", f = "fuligem"}

local function lines(text)
  local list = {}
  for line in text:gmatch("[^\r\n]+") do
    if line:sub(1, 1) ~= ";" then list[#list + 1] = line end
  end
  return list
end

-- Lê o mundo. `read` recebe o nome da sala e dá o texto dela.
function rooms.load(text, read)
  local world = {order = {}, rooms = {}}
  for _, line in ipairs(lines(text)) do
    local id, x, y, w, h, area = line:match("^(%w+)%s+(%d+)%s+(%d+)%s+(%d+)%s+(%d+)%s+(%w+)%s*$")
    if not id then error("salas/mundo.txt: não entendi a linha: " .. line) end
    if world.rooms[id] then error("salas/mundo.txt: a sala " .. id .. " aparece duas vezes") end
    local room = {id = id, x = tonumber(x), y = tonumber(y), w = tonumber(w), h = tonumber(h), area = area, rows = lines(read(id))}
    room.cols, room.lines = room.w * rooms.wide, room.h * rooms.high
    room.left, room.top = room.x * rooms.wide * T, room.y * rooms.high * T
    room.right, room.bottom = room.left + room.cols * T, room.top + room.lines * T
    if #room.rows ~= room.lines then error(("salas/%s.txt: tem %d linhas, e pede %d"):format(id, #room.rows, room.lines)) end
    for i, row in ipairs(room.rows) do
      if #row ~= room.cols then error(("salas/%s.txt: a linha %d tem %d letras, e pede %d"):format(id, i, #row, room.cols)) end
      local wrong = row:gsub(".", function(c) return rooms.legend[c] and "" end)
      if wrong ~= "" then error(("salas/%s.txt: a linha %d tem %s, que a legenda não conhece"):format(id, i, wrong)) end
    end
    world.order[#world.order + 1], world.rooms[id] = id, room
  end
  return world
end

-- A letra de uma casa. Fora da sala vale a da beira, para o chão continuar até a sala vizinha.
function rooms.letter(room, col, row)
  col, row = math.max(0, math.min(room.cols - 1, col)), math.max(0, math.min(room.lines - 1, row))
  return room.rows[row + 1]:sub(col + 1, col + 1)
end

-- A casa segura por todos os lados? Depende do que já se abriu nesta partida; `shut` é a porta do chefe, que só fecha na luta.
function rooms.blocks(room, state, letter, shut)
  local kind = rooms.legend[letter]
  if kind == "wall" then return true end
  if kind == "cracked" then return not state.cracked[room.id] end
  if kind == "door" then
    if letter == "x" then return shut == true end
    return not state.doors[letter]
  end
  return false
end

function rooms.cell_at(room, x, y)
  return (x - room.left) // T, (y - room.top) // T
end

-- Há parede neste ponto do mundo?
function rooms.solid(room, state, x, y, shut)
  local col, row = rooms.cell_at(room, x, y)
  return rooms.blocks(room, state, rooms.letter(room, math.tointeger(col), math.tointeger(row)), shut)
end

-- O que machuca neste ponto: "spikes", "embers" ou nada. O perigo ocupa só a metade de baixo da casa.
function rooms.hazard(room, x, y)
  local col, row = rooms.cell_at(room, x, y)
  local kind = rooms.legend[rooms.letter(room, math.tointeger(col), math.tointeger(row))]
  if (kind == "spikes" or kind == "embers") and y - room.top - row * T >= T / 2 then return kind end
end

-- A sala em que um ponto do mundo está, ou nada.
function rooms.at(world, x, y)
  for _, id in ipairs(world.order) do
    local r = world.rooms[id]
    if x >= r.left and x < r.right and y >= r.top and y < r.bottom then return r end
  end
end

-- As coisas da sala: cada letra que não é parede, chão nem perigo, com o meio do pé dela em pontos do mundo.
function rooms.things(room)
  local found = {}
  for row = 0, room.lines - 1 do
    for col = 0, room.cols - 1 do
      local letter = rooms.letter(room, col, row)
      local kind = rooms.legend[letter]
      if kind ~= "wall" and kind ~= "empty" and kind ~= "ledge" and kind ~= "spikes" and kind ~= "embers" and kind ~= "cracked" and kind ~= "door" then
        found[#found + 1] = {kind = kind, letter = letter, col = col, row = row, x = room.left + col * T + T / 2, y = room.top + (row + 1) * T}
      end
    end
  end
  return found
end

-- Junta as casas que passam em `wanted(letra)` nos maiores retângulos que der, em pontos: menos peças, e chão sem emenda.
-- `over` casas a mais de cada lado repetem a beira, para ninguém cair na passagem de uma sala para outra.
function rooms.boxes(room, wanted, over)
  over = over or 0
  local done, list = {}, {}
  local function free(col, row)
    return not done[row * 1000 + col] and wanted(rooms.letter(room, col, row))
  end
  for row = -over, room.lines - 1 + over do
    for col = -over, room.cols - 1 + over do
      if free(col, row) then
        local last, low = col, row
        while last < room.cols - 1 + over and free(last + 1, row) do last = last + 1 end
        local whole = true
        while whole and low < room.lines - 1 + over do
          for c = col, last do
            if not free(c, low + 1) then whole = false; break end
          end
          if whole then low = low + 1 end
        end
        for r = row, low do
          for c = col, last do done[r * 1000 + c] = true end
        end
        list[#list + 1] = {x = room.left + col * T, y = room.top + row * T, w = (last - col + 1) * T, h = (low - row + 1) * T}
      end
    end
  end
  return list
end

-- As passagens entre duas salas vizinhas: {de, para, lado}, uma vez para cada sentido. Duas aberturas separadas por parede são duas passagens.
function rooms.passages(world)
  local list = {}
  local function open(letter) return rooms.legend[letter] ~= "wall" end
  for _, id in ipairs(world.order) do
    local r, last = world.rooms[id], {}                      -- `last`: em cada lado, a sala a que dava a casa de antes
    local function try(col, row, side, x, y)
      local before = last[side]
      last[side] = nil
      if not open(rooms.letter(r, col, row)) then return end
      local other = rooms.at(world, x, y)
      if not other then error("salas/" .. id .. ".txt: a beira está aberta, e não há sala do outro lado") end
      local c, l = rooms.cell_at(other, x, y)
      if not open(rooms.letter(other, c, l)) then error(("salas/%s.txt: a passagem para %s está tapada do outro lado, na coluna %d e na linha %d de lá"):format(id, other.id, c + 1, l + 1)) end
      last[side] = other.id
      if before ~= other.id then list[#list + 1] = {from = id, to = other.id, side = side} end
    end
    for row = 0, r.lines - 1 do
      local y = r.top + row * T
      try(0, row, "left", r.left - 1, y)
      try(r.cols - 1, row, "right", r.right, y)
    end
    for col = 0, r.cols - 1 do
      local x = r.left + col * T
      try(col, 0, "up", x, r.top - 1)
      try(col, r.lines - 1, "down", x, r.bottom)
    end
  end
  return list
end

return rooms
