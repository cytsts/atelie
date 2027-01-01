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
    for _, s in ipairs(route.explore(without)) do if s.at == route.finish then return true end end
    return false
  end
  assert(not ends("b"))
  assert(ends("a") and ends("c") and ends("cantaro1") and ends("cantaro2"))
end)

teste("as passagens desenhadas são as do caminho", function()
  local drawn, told = {}, {}
  for _, p in ipairs(rooms.passages(world)) do drawn[p.from .. ">" .. p.to] = true end
  for _, link in ipairs(route.links) do
    local from, to = route.room(link[1]), route.room(link[2])
    if from ~= to then told[from .. ">" .. to], told[to .. ">" .. from] = true, true end
  end
  for name in pairs(drawn) do assert(told[name], "as salas têm a passagem " .. name .. ", e o caminho não") end
  for name in pairs(told) do assert(drawn[name], "o caminho tem a passagem " .. name .. ", e as salas não") end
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

teste("toda porta e todo chão rachado são pedidos numa ligação da sala deles", function()
  for _, id in ipairs(world.order) do
    local letters = table.concat(world.rooms[id].rows)
    for door in letters:gmatch("[abc]") do
      local asked = false
      for _, link in ipairs(route.links) do
        if route.room(link[1]) == id or route.room(link[2]) == id then asked = asked or (" " .. link[3] .. " "):find(" " .. door .. " ", 1, true) ~= nil end
      end
      assert(asked, "a porta " .. door .. ", da sala " .. id .. ", não fecha ligação nenhuma")
    end
    if letters:find("%%") then
      local asked = false
      for _, link in ipairs(route.links) do asked = asked or route.room(link[1]) == id and link[3] == "peso" end
      assert(asked, "o chão rachado da sala " .. id .. " não leva a lugar nenhum")
    end
  end
end)
