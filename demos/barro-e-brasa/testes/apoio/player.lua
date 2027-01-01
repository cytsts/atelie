-- SPDX-License-Identifier: MIT
-- Quem joga o percurso. testes/jogador/barro.py põe este arquivo no lugar de scripts/controls.lua, numa cópia do jogo, e anota o que ele aperta.
-- O percurso gravado, testes/percurso.txt, são só essas ações, e roda no jogo de verdade, sem isto. A conversa se escreve de cima para baixo: cada passo é um `press`.
local rooms = incluir("regras/rooms.lua")
local world = rooms.load(ler_texto("salas/mundo.txt"), function(id) return ler_texto("salas/" .. id .. ".txt") end)
local T = rooms.tile
local FOES = {caco = true, pingo = true, bolota = true, fuligem = true}
local before, skills = {}, {}

-- ---- o que ele vê

local function me()
  local at, v = ler("heroi", "lugar.em"), velocidade("heroi")
  return {x = at[1], y = at[2], vx = v[1], vy = v[2], ground = no_chao("heroi"), wall = na_parede("heroi"), room = rooms.at(world, at[1], at[2] - 9)}
end
local function pieces(name)
  local list = {}
  for _, id in ipairs(filhas("sala")) do
    if type(name) == "table" and name[ler(id, "nome")] or ler(id, "nome") == name then
      local at = ler(id, "lugar.em")
      list[#list + 1] = {id = id, x = at[1], y = at[2], look = ler(id, "quadros.toca")}
    end
  end
  return list
end

-- ---- o que ele aperta

local FOUND = {duplo = true, garra = true, peso = true, cantaro = true}
local left                                                   -- quantos achados há na sala, se ele está indo pegar um
local function press(...)
  local keys = {}
  for i = 1, select("#", ...) do local name = select(i, ...); if name then keys[name] = true end end
  coroutine.yield(keys)
  if left and #pieces(FOUND) < left then                     -- pegou, e a tela do achado acaba de se fechar: larga tudo por um instante
    left = nil
    for _ = 1, 10 do coroutine.yield({}) end
  end
  return me()
end
local function rest(steps) for _ = 1, steps do press() end end
local function toward(from, to, slack) return to > from + (slack or 2) and "direita" or to < from - (slack or 2) and "esquerda" end

-- Há um bicho ao alcance do golpe, para este lado?
local function prey(m, way)
  for _, f in ipairs(pieces(FOES)) do
    local far = (f.x - m.x) * (way == "esquerda" and -1 or 1)
    if far > -6 and far < 36 and math.abs(f.y - m.y) < 22 then return f end
  end
end
local hits = 0
local function strike(m, way)
  hits = math.max(0, hits - 1)
  if hits == 0 and prey(m, way) then hits = 20; return "agir" end
end

local function X(col) return me().room.left + col * T + 8 end
local function Y(row) return me().room.top + row * T end       -- o pé de quem está em cima desta fileira

-- Anda até a coluna. Para de andar enquanto há um bicho na frente, e bate nele.
local function go(col, slack)
  local x, m, patience = X(col), me(), 900
  while math.abs(m.x - x) > (slack or 4) do
    local way = toward(m.x, x, 1)
    local hit = strike(m, way)
    local near = prey(m, way)
    m = press(not (near and math.abs(near.x - m.x) < 24) and way, hit)
    patience = patience - 1
    if patience == 0 then error("não cheguei à coluna " .. col .. " da sala " .. m.room.id .. ": parei em " .. (m.x - m.room.left) / T .. ", " .. (m.y - m.room.top) / T) end
  end
end

-- Espera parado os bichos que voam ou andam até aqui, e bate neles.
local function hunt(steps)
  for _ = 1, steps or 240 do
    local m, close = me(), nil
    for _, f in ipairs(pieces(FOES)) do
      if math.abs(f.x - m.x) < 110 and math.abs(f.y - m.y) < 70 and (not close or math.abs(f.x - m.x) < math.abs(close.x - m.x)) then close = f end
    end
    if not close then return end
    local way = close.x > m.x and "direita" or "esquerda"
    local faced = ler("heroi", "imagem.espelhada") == (way == "esquerda")
    press(not faced and way, faced and strike(m, way))
  end
end

-- Espera a fuligem cuspir, pula o cuspe, e segue na folga entre um e outro.
local function calm()
  local came = false
  for _ = 1, 400 do
    local m, shots = me(), pieces("cuspe")
    if came and #shots == 0 and m.ground then return end
    came = came or #shots > 0
    local near = false
    for _, s in ipairs(shots) do near = near or math.abs(s.x - m.x) < 44 end
    press(near and "pular")
  end
end

-- Sai da sala por um lado, e espera a outra.
local function leave(way)
  local from, patience = me().room.id, 900
  while me().room.id == from do
    local m = me()
    local near = prey(m, way)
    press(not (near and math.abs(near.x - m.x) < 24) and way, strike(m, way))
    patience = patience - 1
    if patience == 0 then error("não saí da sala " .. from .. ": parei em " .. (m.x - m.room.left) / T .. ", " .. (m.y - m.room.top) / T .. (near and ", com " .. ler(near.id, "nome") .. " em " .. near.x - m.x .. ", " .. near.y - m.y or "")) end
  end
  rest(20)
end

-- Pula até pisar na coluna e na fileira. `up`: primeiro sobe, e só depois vai para o lado. `col` pode ser uma função.
local function leap(col, row, up)
  local y, m, twice, started, patience = Y(row), me(), false, false, 240
  local function aim() return type(col) == "function" and col() or X(col) end
  repeat
    local way = toward(m.x, aim(), 3)
    if up and m.y > y - 2 then way = false end
    local again = started and skills.duplo and not twice and m.vy > -15 and m.y > y - 4
    if again then twice = true; press(way) end               -- solta a tecla, para apertar outra vez
    m = press(way, (not started or again or m.vy < 0) and "pular", strike(m, way))
    started, patience = true, patience - 1
    if patience == 0 then error("não pousei na coluna " .. (aim() - m.room.left) // T .. ", fileira " .. row .. ", da sala " .. m.room.id .. ": " .. (m.x - m.room.left) / T .. ", " .. (m.y - m.room.top) / T) end
  until m.ground and m.vy >= 0
  if type(col) == "number" and math.abs(m.x - aim()) > 40 then error("caí antes da coluna " .. col .. ", na sala " .. m.room.id .. ": voltei a " .. (m.x - m.room.left) / T) end
  if math.abs(m.y - y) > 3 then error("pousei na fileira " .. (m.y - m.room.top) / T .. ", e não na " .. row .. ", da sala " .. m.room.id .. ", coluna " .. (m.x - m.room.left) / T) end
end

-- Sobe entre duas paredes até pisar na fileira, do lado de `out`.
local function climb(first, row, out)
  local y, way, m, patience = Y(row), first, press("pular", first), 900
  repeat
    if m.wall ~= 0 and not m.ground then
      press(way)
      way = m.wall > 0 and "esquerda" or "direita"
      for _ = 1, 10 do m = press(way, "pular") end
    else
      m = press(m.y < y - 3 and out or way, m.vy < 0 and "pular")
    end
    patience = patience - 1
    if patience == 0 then error("não subi a chaminé da sala " .. m.room.id .. ": " .. (m.x - m.room.left) / T .. ", " .. (m.y - m.room.top) / T) end
  until m.ground and m.y < y + 2
end

local function land() local m = me(); while not m.ground do m = press() end end
local function smash()                                       -- cai com o peso, e passa pelo chão rachado
  local from = me().room
  for _ = 1, 20 do press("pular") end
  press("baixo"); while me().room == from do press() end
  rest(20)
end
local function save() rest(30) end
local function screen(name)                                   -- aqui entra o que se aperta na tela, que barro.py conhece
  dizer("TELA " .. name)
  if name == "duplo" or name == "achado" then left = #pieces(FOUND) end
end

local function photo(name) dizer("FOTO " .. name) end          -- um bom momento para a foto

-- ---- a luta

local function fight()
  while ler("heroi", "lugar.em")[1] < me().room.left + 4.2 * T do press("direita") end
  local hop, aim, seen = 0, nil, false
  while true do
    local m, b = me(), pieces("Fole")[1]
    if not b then return false end                           -- a brasa se apagou, e ela acordou no forninho
    if b.look == "caido" then return true end
    local low, high = m.room.left + 2.5 * T, m.room.right - 2 * T
    local side = m.x < b.x and -1 or 1
    local way, key
    for _, s in ipairs(pieces{rajada = true, onda = true}) do  -- o que vem rente ao chão se pula
      local last = before[s.id] or s.x
      before[s.id] = s.x
      local coming = (s.x - last) * (m.x - s.x) > 0
      if coming and math.abs(s.x - m.x) < 46 and m.ground then hop = 22 end
    end
    if hop > 0 then hop = hop - 1; key = "pular" end
    local want, marks = b.x + side * 46, pieces("cuidado")
    if #marks > 0 and not seen then seen = true; photo("chefe") end
    if b.look == "salta" then                                -- ele cai onde ela estava quando saltou: corre para o lado com mais espaço
      aim = aim or m.x
      want = aim + (aim - m.room.left > 160 and -90 or 90)
    else
      aim = nil
      if b.look == "agacha" or b.look == "sopra" or b.look == "puxa" and #marks == 0 then want = b.x + side * 100 end
    end
    for _, s in ipairs(marks) do if math.abs(s.x - m.x) < 24 then want = s.x + (m.x >= s.x and 28 or -28) end end
    for _, s in ipairs(pieces("fuligem-caindo")) do if math.abs(s.x - m.x) < 24 then want = s.x + (m.x >= s.x and 28 or -28) end end
    want = math.max(low, math.min(high, want))
    way = toward(m.x, want, 4)
    local face = m.x < b.x and "direita" or "esquerda"
    local hit = false
    hits = math.max(0, hits - 1)
    if math.abs(b.x - m.x) < 56 and m.ground and (b.look == "cansado" or b.look == "para") and not key then
      if ler("heroi", "imagem.espelhada") == (face == "direita") then way = face elseif hits == 0 then hit, hits = "agir", 20 end
    end
    press(way, key, hit)
  end
end

-- ---- o caminho

local parts = {}
parts[1] = function()
  rest(40)
  go(9); save(); leave("direita")
  go(18.5); leap(21, 7); photo("barreiro"); go(25); leave("direita")
  go(9); save(); leave("direita")
  go(4); leap(6.5, 7); leap(11.5, 7); screen("duplo"); leap(14.2, 9); go(15); skills.duplo = true
  go(14); leap(11.5, 7); leap(6.5, 7); leap(3.5, 9); leave("esquerda")
  go(9); save(); leave("esquerda")
  go(31.5); leap(31.5, 5); leap(31.5, -2); rest(20)           -- pelo alçapão do teto
  go(36); leave("direita")
  go(3); save(); go(10); hunt(); leap(18.5, 9)
  local function raft() return pieces("Tábua que anda")[1] end
  go(23); hunt()
  while raft().x - me().x > 60 do press() end
  photo("cisterna")
  leap(function() return raft().x end, 8)
  while me().room.left + 34 * T - raft().x > 50 do press() end
  leap(35, 9); leave("direita")
  go(5); press("direita"); go(8); land(); rest(5)
  while me().y < Y(19.5) do press(toward(me().x, X(me().y < Y(13.5) and 4.6 or 7), 2)) end
  land(); go(4); press("esquerda"); press("agir"); rest(30)
  leave("direita")
  go(3); save(); screen("achado"); go(8); skills.garra = true; go(3); save(); screen("sair"); rest(10)
end
parts[2] = function()
  skills.duplo, skills.garra = true, true
  rest(40); leave("esquerda")
  go(12); climb("direita", 9, "direita"); go(16); leave("direita")
  go(12.5); screen("achado"); leap(15, 8); skills.peso = true
  go(12.5); leave("esquerda"); go(12); land(); rest(5); leave("direita")
  go(3); save(); go(14); smash(); land()                     -- o Fundo do Poço: a alavanca C, o cântaro, e de volta pela chaminé
  go(11); press("esquerda"); press(false, "agir"); rest(30); screen("achado"); go(4); go(14); climb("direita", -2, "esquerda"); leave("esquerda")
  go(12, 2); leave("esquerda")
  go(14); leap(11.5, 7); leap(6.5, 7); leap(3.5, 9); leave("esquerda")
  go(9); save(); leave("esquerda"); go(25); leap(21.5, 7); go(13); leave("esquerda")
  go(6); screen("achado"); leap(2.5, 5, true); go(2); go(6); land(); leave("direita"); go(13)   -- o cântaro do nicho do começo
  smash(); land()
  go(18); leap(24.5, 9); go(28); leap(34.5, 9); leave("direita")
  go(3); save(); screen("reabrir"); rest(10)
end
parts[3] = function()
  skills.duplo, skills.garra, skills.peso = true, true, true
  rest(40); go(13); leave("direita")
  go(3); calm(); leap(9, 9); hunt(); go(12); photo("fornalha"); go(18.5); climb("direita", 3, "direita"); press("direita"); press("direita", "agir"); rest(20)
  screen("pausa"); rest(10)
  while me().x > X(19) do press("esquerda") end
  land(); go(12); go(9.5); leap(3, 9); leave("esquerda")
  go(10); while me().room.id == "f2" do press() end
  rest(20); land(); go(13); save(); leave("direita")
  while not fight() do rest(60); leave("direita") end
  photo("vitoria")
  screen("fim")
end

-- ---- no lugar de controls.lua

local controls, play = {}, nil
function controls.read()
  if not play then
    local saved = recuperar().jogo or {skills = {}}
    play = coroutine.create(parts[saved.skills.peso and 3 or saved.skills.garra and 2 or 1])
  end
  local keys = {}
  if coroutine.status(play) ~= "dead" then
    local ok, said = coroutine.resume(play)
    if not ok then error(said) end
    keys = said or {}
  end
  local names = {}
  for _, name in ipairs{"esquerda", "direita", "baixo", "pular", "agir"} do if keys[name] then names[#names + 1] = name end end
  dizer("TECLAS " .. table.concat(names, " "))
  local function begins(name) return keys[name] == true and not before[name] end
  local want = {way = (keys.direita and 1 or 0) - (keys.esquerda and 1 or 0), jump = begins("pular"), strike = begins("agir"), down = begins("baixo"), held = keys.pular == true}
  for _, name in ipairs{"pular", "agir", "baixo"} do before[name] = keys[name] end
  return want
end
return controls
