-- SPDX-License-Identifier: MIT
-- O caminho: os lugares do mundo, o que há em cada um e o que cada ligação pede. É só conta: o teste prova por aqui que ninguém fica preso.
-- As salas desenhadas em salas/ têm de dizer o mesmo, e o teste compara as duas coisas.
local route = {start = "b1", finish = "f5"}

-- Um lugar é uma sala, ou uma parte dela que se alcança de outro jeito: "c2.fundo" fica na sala c2.
-- `at`: uma casa vazia dele, coluna e fileira: é de onde o teste inunda o desenho. `has`: habilidade, alavanca ou cântaro que se pega ali.
route.places = {
  b1 = {at = {6, 8}}, ["b1.alto"] = {at = {3, 4}, has = {"cantaro1"}}, b2 = {at = {6, 8}}, b3 = {at = {6, 8}}, b4 = {at = {2, 8}, has = {"duplo"}}, b5 = {at = {8, 8}},
  c1 = {at = {6, 8}}, ["c1.leste"] = {at = {36, 8}}, c2 = {at = {2, 8}}, ["c2.fundo"] = {at = {6, 19}, has = {"A"}}, ["c2.chamine"] = {at = {14, 8}},
  c3 = {at = {7, 8}, has = {"peso"}}, c4 = {at = {6, 8}, has = {"garra"}}, c5 = {at = {8, 8}, has = {"C", "cantaro2"}},
  f1 = {at = {12, 8}}, f2 = {at = {6, 8}}, f3 = {at = {14, 8}}, ["f3.alto"] = {at = {23, 2}, has = {"B"}}, ["f3.leste"] = {at = {34, 8}}, f4 = {at = {10, 8}}, f5 = {at = {6, 8}},
}

-- {de, para, o que pede para ir, o que pede para voltar}. Nada a pedir é "". Nulo na volta: por ali não se volta.
-- As portas, o peso e o chão já quebrado (%sala) o teste confere contra o desenho. O duplo e a garra, que são pulo, estão escritos à mão.
-- O peso só quebra o chão por cima. `breaks` é o que a ida deixa quebrado para sempre.
route.links = {
  {"b1", "b2", "", ""},
  {"b1", "b1.alto", "duplo", ""},
  {"b2", "b3", "", ""},
  {"b3", "b4", "", ""},
  {"b2", "b5", "duplo", ""},
  {"b5", "c1", "", ""},
  {"c1", "c1.leste", "duplo", "duplo"},
  {"c1.leste", "c2", "", ""},
  {"c2", "c2.fundo", "", "duplo"},
  {"b4", "c2.fundo", "a", "a"},
  {"c2.fundo", "c4", "", ""},
  {"c2.fundo", "c2.chamine", "garra", ""},
  {"c2.chamine", "c3", "", ""},
  {"c4", "c5", "peso", "%c4 garra", breaks = "%c4"},
  {"b2", "f1", "peso", "%b2 garra", breaks = "%b2"},
  {"f1", "f2", "duplo", "duplo"},
  {"f2", "f3", "", ""},
  {"f3", "f3.alto", "garra", ""},
  {"f3.leste", "f3.alto", "garra", ""},
  {"f3.leste", "c5", "c", "c"},
  {"f2", "f4", "b", "b garra"},
  {"f4", "f5", "", ""},
}
route.skills = {"duplo", "garra", "peso"}

function route.room(place) return (place:match("^%w+")) end

local function fits(needs, have)
  for need in needs:gmatch("%S+") do
    if not have[need] then return false end
  end
  return true
end

-- O estado é o lugar e o que já se tem. Alavanca vira porta aberta, com a mesma letra minúscula.
local function key(at, have)
  local list = {}
  for name in pairs(have) do list[#list + 1] = name end
  table.sort(list)
  return at .. " " .. table.concat(list, ",")
end
local function take(at, have)
  local now = {}
  for name in pairs(have) do now[name] = true end
  for _, thing in ipairs(route.places[at].has or {}) do now[thing:match("^%u$") and thing:lower() or thing] = true end
  return now
end

-- Para onde dá para ir daqui, com o que se tem: uma lista de {place = o lugar, have = o que se passa a ter}.
function route.moves(at, have)
  local list = {}
  for _, link in ipairs(route.links) do
    local from, to, go, back = table.unpack(link, 1, 4)
    if at == from and fits(go, have) then
      local now = have
      if link.breaks then                                    -- na ida o chão se quebra, e fica quebrado
        now = {[link.breaks] = true}
        for name in pairs(have) do now[name] = true end
      end
      list[#list + 1] = {place = to, have = now}
    end
    if at == to and back and fits(back, have) then list[#list + 1] = {place = from, have = have} end
  end
  return list
end

-- Todo estado a que se pode chegar, a partir do começo, também passando por uma coisa sem pegá-la.
-- `without` tira uma coisa do mundo. Devolve a lista dos estados, cada um com os números dos seguintes.
function route.explore(without)
  local states, number = {}, {}
  local function add(at, have)
    if without then have[without] = nil end
    local k = key(at, have)
    if not number[k] then
      states[#states + 1] = {at = at, have = have, next = {}}
      number[k] = #states
    end
    return number[k]
  end
  add(route.start, {})
  local i = 1
  while states[i] do
    local s = states[i]
    s.next[#s.next + 1] = add(s.at, take(s.at, s.have))        -- pegar o que há, ou seguir sem
    for _, to in ipairs(route.moves(s.at, s.have)) do s.next[#s.next + 1] = add(to.place, to.have) end
    i = i + 1
  end
  return states
end

-- Os estados de que não se chega ao fim. Tem de ser uma lista vazia.
function route.stuck(states)
  local before, good, queue = {}, {}, {}
  for i, s in ipairs(states) do
    for _, n in ipairs(s.next) do
      before[n] = before[n] or {}
      table.insert(before[n], i)
    end
    if s.at == route.finish then good[i] = true; queue[#queue + 1] = i end
  end
  local at = 1
  while queue[at] do
    for _, i in ipairs(before[queue[at]] or {}) do
      if not good[i] then good[i] = true; queue[#queue + 1] = i end
    end
    at = at + 1
  end
  local bad = {}
  for i, s in ipairs(states) do
    if not good[i] then bad[#bad + 1] = key(s.at, s.have) end
  end
  return bad
end

return route
