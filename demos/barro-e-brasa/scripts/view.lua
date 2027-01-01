-- SPDX-License-Identifier: MIT
-- A sala na cena: transforma o desenho em texto em paredes, chão, portas e enfeites. Só cria e apaga peças; quem decide é jogo.lua.
local rooms = incluir("regras/rooms.lua")
local view = {}
local T, SHEET = rooms.tile, "arte/coisas.quadros.toml"
local ROW = {barreiro = 0, cisterna = 1, fornalha = 2}

-- As 47 somas de vizinhos, em ordem, como em docs/mapa-de-azulejos.md: a folha de terreno segue a mesma.
local column = {}
do
  local n = 0
  for m = 0, 255 do
    local function corner(c, a, b) return m & c == 0 or (m & a ~= 0 and m & b ~= 0) end
    if corner(2, 1, 4) and corner(8, 4, 16) and corner(32, 16, 64) and corner(128, 64, 1) then column[m] = n; n = n + 1 end
  end
end
local AROUND = {{0, -1, 1}, {1, 0, 4}, {0, 1, 16}, {-1, 0, 64}, {1, -1, 2, 1, 4}, {1, 1, 8, 4, 16}, {-1, 1, 32, 16, 64}, {-1, -1, 128, 64, 1}}

-- De 0 a 1, sempre o mesmo para a mesma casa: é o que espalha os enfeites.
local function chance(a, b, c)
  return ((a * 7919 + b * 104729 + c * 1299709) * 48271 % 2147483647) / 2147483647
end

local function body(b, kind)
  local id = criar{nome = "Chão", pai = "sala", em = {b.x + b.w / 2, b.y + b.h / 2}}
  mudar(id, "corpo.medida", {b.w, b.h})
  mudar(id, "corpo.tipo", kind or "parado")
  return id
end

-- Uma coisa da folha `coisas`, com o pé em (x, y).
function view.put(clip, x, y, order, name, sheet)
  local id = criar{nome = name or clip, pai = "sala", em = {x, y}}
  mudar(id, "quadros.arquivo", sheet or SHEET)
  mudar(id, "quadros.toca", clip)
  mudar(id, "imagem.apoio", {0.5, 1})
  mudar(id, "imagem.ordem", order)
  return id
end

local function stretch(room, b)                              -- numa janela mais larga ou mais alta que a sala, a parede continua
  local x, y, right, bottom = b.x, b.y, b.x + b.w, b.y + b.h
  if x < room.left then x = x - 400 end
  if right > room.right then right = right + 400 end
  if y < room.top then y = y - 200 end
  if bottom > room.bottom then bottom = bottom + 200 end
  return {x = x, y = y, w = right - x, h = bottom - y}
end

local function walls(room)
  local row = ROW[room.area] * 16
  local function wall(letter) return letter == "#" end
  for _, b in ipairs(rooms.boxes(room, wall, 2)) do
    local wide = stretch(room, b)
    local id = body(wide)
    mudar(id, "imagem.arquivo", "arte/terreno.png")
    mudar(id, "imagem.pedaco", {46 * 16 + 8, row + 8, 1, 1})
    mudar(id, "imagem.tamanho", {wide.w, wide.h})
    mudar(id, "imagem.ordem", 10)
  end
  for r = -1, room.lines do
    for c = -1, room.cols do
      if wall(rooms.letter(room, c, r)) then
        local mask = 0
        for _, a in ipairs(AROUND) do
          if (not a[4] or (mask & a[4] ~= 0 and mask & a[5] ~= 0)) and wall(rooms.letter(room, c + a[1], r + a[2])) then mask = mask | a[3] end
        end
        if mask ~= 255 then
          local id = criar{nome = "Beira", pai = "sala", em = {room.left + c * T, room.top + r * T}}
          mudar(id, "imagem.arquivo", "arte/terreno.png")
          mudar(id, "imagem.pedaco", {column[mask] * 16, row, 16, 16})
          mudar(id, "imagem.apoio", {0, 0})
          mudar(id, "imagem.ordem", 11)
        end
      end
    end
  end
end

-- As casas de uma letra: um corpo só para todas as que se encostam, e uma imagem em cada uma. Devolve as peças.
local function block(room, letter, clip, order, one_way)
  local list = {}
  for _, b in ipairs(rooms.boxes(room, function(c) return c == letter end)) do
    local id = body(one_way and {x = b.x, y = b.y, w = b.w, h = 6} or b)
    if one_way then mudar(id, "corpo.um_lado", true) end
    list[#list + 1] = id
    for y = b.y, b.y + b.h - 1, T do
      for x = b.x, b.x + b.w - 1, T do list[#list + 1] = view.put(clip, x + T / 2, y + T, order) end
    end
  end
  return list
end

local GROUND = {barreiro = {"mato", "cacos", "mato"}, cisterna = {"cogumelo", "juncos", "cogumelo"}, fornalha = {"cinza", "lenha", "cacos"}}
local ABOVE = {barreiro = "raiz", cisterna = "limo", fornalha = "corrente"}

local function trim(room)                                    -- enfeites no chão livre e no teto
  for r = 1, room.lines - 2 do
    for c = 1, room.cols - 2 do
      if rooms.letter(room, c, r) == "." then
        local luck = chance(c, r, #room.id + room.x * 31 + room.y)
        if rooms.letter(room, c, r + 1) == "#" and luck > 0.72 then
          view.put("enfeite-" .. GROUND[room.area][1 + math.floor(luck * 1000) % 3], room.left + c * T + 8, room.top + (r + 1) * T, 12)
        elseif rooms.letter(room, c, r - 1) == "#" and luck > 0.7 then
          view.put("enfeite-" .. ABOVE[room.area], room.left + c * T + 8, room.top + (r + 1) * T, 12)
        end
      end
    end
  end
end

-- Monta a sala. Devolve {things = coisas com a peça de cada uma, doors = letra -> peças, cracked = peças}.
function view.build(room, game)
  if view.up then apagar("sala") end
  view.up = true
  criar{nome = "Sala", numero = "sala"}
  local built = {things = {}, doors = {}}
  mudar("limite", "mapa.arquivo", ("mapas/limite-%dx%d.mapa.toml"):format(room.w, room.h))
  mover("limite", {room.left, room.top})
  for i, name in ipairs{"fundo", "fundo-meio", "fundo-alto"} do   -- os de cima vão sem o chão pintado, que no meio de um poço parecia água
    mudar(name, "imagem.arquivo", "arte/fundo-" .. room.area .. ".png")
    mudar(name, "imagem.pedaco", {0, 0, 320, i == 1 and 180 or 146})
    mover(name, {0, room.bottom - 178 - (i - 1) * 146})
  end
  walls(room)
  block(room, "=", "tabua", 13, true)
  for letter, clip in pairs{["^"] = "espinhos", ["~"] = room.area == "cisterna" and "agua" or "brasas"} do
    for _, b in ipairs(rooms.boxes(room, function(c) return c == letter end)) do
      for x = b.x, b.x + b.w - 1, T do view.put(clip, x + T / 2, b.y + T, 30) end
    end
  end
  for _, letter in ipairs{"a", "b", "c"} do
    if not game.doors[letter] then built.doors[letter] = block(room, letter, "porta", 14) end
  end
  if not game.cracked[room.id] then built.cracked = block(room, "%", "rachado", 14) end
  trim(room)
  for _, thing in ipairs(rooms.things(room)) do built.things[#built.things + 1] = thing end
  return built
end

function view.shut(room) return block(room, "x", "grade", 14) end

function view.remove(pieces)
  for _, id in ipairs(pieces) do apagar(id) end
end

return view
