-- SPDX-License-Identifier: MIT
-- O caminho, só por conta: ninguém fica preso, e o que as salas desenham é o que o caminho diz.
local route = incluir("regras/route.lua")
local rooms = incluir("regras/rooms.lua")
local world = incluir("testes/apoio/world.lua")

teste("de todo estado a que se chega, chega-se ao fim", function()
  local states = route.explore()
  assert(#states > 200, "são poucos estados: " .. #states)
  local stuck = route.stuck(states)
  assert(#stuck == 0, "fica preso em: " .. table.concat(stuck, " | "))
end)

teste("cada habilidade é precisa, e se pega antes de ser precisa", function()
  for _, skill in ipairs(route.skills) do
    local states = route.explore(skill)                     -- o mundo sem ela: o fim não pode ser alcançado, e o lugar dela tem de ser
    local holder, ends, reached = nil, false, false
    for place, what in pairs(route.places) do
      for _, thing in ipairs(what.has or {}) do if thing == skill then holder = place end end
    end
    for _, s in ipairs(states) do
      ends = ends or s.at == route.finish
      reached = reached or s.at == holder
    end
    assert(holder and reached, skill .. ": não se chega ao lugar dela sem ela")
    assert(not ends, skill .. ": o fim se alcança sem ela")
  end
end)

teste("a porta do chefe é precisa, e as outras duas são atalho", function()
  local function ends(without)
    coroutine.yield()                                        -- cada conta destas é uma chamada inteira
    for _, s in ipairs(route.explore(without)) do if s.at == route.finish then return true end end
    return false
  end
  assert(not ends("b"))
  assert(ends("a") and ends("c") and ends("cantaro1") and ends("cantaro2"))
end)

-- Conta as aberturas: uma segunda, entre duas salas que já se ligam, também é caminho novo.
teste("cada passagem desenhada é uma ligação do caminho, e cada ligação entre salas, uma passagem", function()
  local drawn, told = {}, {}
  local function add(to, a, b) if a ~= b then to[a .. ">" .. b] = (to[a .. ">" .. b] or 0) + 1 end end
  for _, p in ipairs(rooms.passages(world)) do add(drawn, p.from, p.to) end
  for _, link in ipairs(route.links) do
    local from, to = route.room(link[1]), route.room(link[2])
    add(told, from, to)
    add(told, to, from)
  end
  for name, n in pairs(drawn) do assert(n == told[name], ("passagem %s: as salas desenham %d, e route.links tem %d. Falta a ligação dela em regras/route.lua?"):format(name, n, told[name] or 0)) end
  for name in pairs(told) do assert(drawn[name], "route.links tem a passagem " .. name .. ", e as salas não") end
end)

teste("o que cada sala traz é o que o caminho diz", function()
  local drawn, told = {}, {}
  for _, id in ipairs(world.order) do
    for _, thing in ipairs(rooms.things(world.rooms[id])) do
      if thing.kind == "skill" then drawn[id .. " " .. rooms.skills[thing.letter]] = true end
      if thing.kind == "lever" then drawn[id .. " " .. thing.letter] = true end
      if thing.kind == "jug" then drawn[id .. " cantaro"] = true end
      if thing.kind == "boss" then drawn[id .. " chefe"] = true end
    end
  end
  for place, what in pairs(route.places) do
    for _, thing in ipairs(what.has or {}) do told[route.room(place) .. " " .. thing:gsub("%d", "")] = true end
  end
  told[route.finish .. " chefe"] = true
  for name in pairs(drawn) do assert(told[name], "as salas têm " .. name .. ", e o caminho não") end
  for name in pairs(told) do assert(drawn[name], "o caminho tem " .. name .. ", e as salas não") end
end)

-- ---- o que o desenho pede, medido por inundação: de uma casa se passa às quatro vizinhas que não são parede. Não há pulo nem queda aqui.

local function set(...) local s = {}; for _, name in ipairs{...} do s[name] = true end; return s end
local function words(s) local list = {}; for name in pairs(s) do list[#list + 1] = name end; table.sort(list); return table.concat(list, " ") end

-- As casas a que se chega de um lugar sem sair das salas de `inside`, com as portas e os chãos rachados de `shut` fechados, e os outros abertos.
local function flood(place, inside, shut)
  local state = {doors = {}, cracked = {}}
  for _, door in ipairs{"a", "b", "c"} do state.doors[door] = not shut[door] end
  for _, id in ipairs(world.order) do state.cracked[id] = not shut["%" .. id] end
  local home, at = world.rooms[route.room(place)], route.places[place].at
  local wet, queue = {}, {{home.x * rooms.wide + at[1], home.y * rooms.high + at[2]}}
  local function pour(col, row)
    local key = col .. "," .. row
    if wet[key] then return end
    local room = rooms.at(world, col * rooms.tile, row * rooms.tile)
    if not room or not inside[room.id] then return end
    if rooms.blocks(room, state, rooms.letter(room, col - room.x * rooms.wide, row - room.y * rooms.high)) then return end
    wet[key] = true
    queue[#queue + 1] = {col, row}
  end
  assert(rooms.legend[rooms.letter(home, at[1], at[2])] ~= "wall", place .. ": a casa do lugar é parede")
  local i = 1
  while queue[i] do
    local col, row = queue[i][1], queue[i][2]
    wet[col .. "," .. row] = true
    pour(col + 1, row) pour(col - 1, row) pour(col, row + 1) pour(col, row - 1)
    i = i + 1
  end
  return wet
end
local function wets(wet, place)
  local room, at = world.rooms[route.room(place)], route.places[place].at
  return wet[room.x * rooms.wide + at[1] .. "," .. room.y * rooms.high + at[2]] == true
end

-- As portas e os chãos rachados desenhados numa sala.
local function obstacles(id)
  local found = {}
  for letter in table.concat(world.rooms[id].rows):gmatch("[abc%%]") do found[letter == "%" and "%" .. id or letter] = true end
  return found
end

-- De um lado, o peso quebra o chão; do outro, ele já tem de estar quebrado. Por cima: a casa molhada está logo acima da rachada.
local function above(wet, id)
  local room = world.rooms[id]
  for row = 1, room.lines - 1 do
    for col = 0, room.cols - 1 do
      if rooms.letter(room, col, row) == "%" and wet[room.x * rooms.wide + col .. "," .. room.y * rooms.high + row - 1] then return true end
    end
  end
  return false
end

-- O que o desenho pede para ir de um lugar ao outro, em portas e peso.
local function drawn_needs(from, to)
  local inside, near, needs, shut = set(route.room(from), route.room(to)), {}, {}, {}
  for id in pairs(inside) do for name in pairs(obstacles(id)) do near[name] = true end end
  assert(wets(flood(from, inside, {}), to), ("de %s a %s: não há passagem no desenho, nem com tudo aberto"):format(from, to))
  for name in pairs(near) do
    local wet = flood(from, inside, set(name))
    if not wets(wet, to) then needs[name:sub(1, 1) == "%" and above(wet, name:sub(2)) and "peso" or name] = true else shut[name] = true end
  end
  assert(wets(flood(from, inside, shut), to), ("de %s a %s: dois obstáculos fecham dois caminhos diferentes, e o caminho escrito não sabe dizer isso"):format(from, to))
  return words(needs)
end

teste("cada ligação pede, na ida e na volta, as portas e o peso que o desenho pede", function()
  for _, link in ipairs(route.links) do
    for way = 1, 2 do
      local from, to, told = link[way], link[3 - way], link[way + 2]
      if told then
        local said = {}
        for need in told:gmatch("%S+") do if need ~= "duplo" and need ~= "garra" then said[need] = true end end
        local needs = drawn_needs(from, to)
        assert(words(said) == needs, ("de %s a %s: o desenho pede '%s', e o caminho diz '%s'"):format(from, to, needs, words(said)))
        if way == 1 then assert(link.breaks == (said.peso and "%" .. route.room(from) or nil), from .. " a " .. to .. ": o que quebra não está dito") end
      end
      coroutine.yield()
    end
  end
end)

teste("todo obstáculo do desenho fecha alguma ligação, e cada coisa se pega do lugar dela sem abrir nada", function()
  local asked = {}
  for _, link in ipairs(route.links) do
    for need in (link[3] .. " " .. (link[4] or "")):gmatch("%S+") do asked[need] = true end
  end
  local every = {}
  for _, id in ipairs(world.order) do
    for name in pairs(obstacles(id)) do every[name] = true; assert(asked[name], name .. ", da sala " .. id .. ", não fecha ligação nenhuma") end
  end
  local letters = {duplo = "1", garra = "2", peso = "3", cantaro1 = "V", cantaro2 = "V"}
  for place, what in pairs(route.places) do
    local id = route.room(place)
    local wet = flood(place, set(id), every)
    for _, name in ipairs(what.has or {}) do
      local got = false
      for _, t in ipairs(rooms.things(world.rooms[id])) do
        got = got or t.letter == (letters[name] or name) and wet[world.rooms[id].x * rooms.wide + t.col .. "," .. world.rooms[id].y * rooms.high + t.row]
      end
      assert(got, name .. ": de " .. place .. " não se chega a ele")
    end
    coroutine.yield()
  end
end)
