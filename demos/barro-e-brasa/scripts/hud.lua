-- SPDX-License-Identifier: MIT
-- O que se escreve por cima do jogo: placar, dicas, achados, mapa e fim. Só mostra; não decide nada do jogo.
local chart = incluir("regras/chart.lua")
local state = incluir("regras/state.lua")
local hud = {}
local told, tip_time, drawn = {}, 0, 0
local tipped, got                                            -- a última linha de baixo, {nome, ações}, e o último achado: para dizer de novo
local MARKS = "arte/placar.png"

local function put(name, field, value)                       -- só fala com a tela quando algo muda
  local key = name .. "." .. field
  if told[key] ~= value then told[key] = value; mudar_na_tela(name, field, value, "placar") end
end

function hud.open()
  told = {}
  abrir_tela("placar")
end

function hud.life(game)
  for i = 1, state.start_life + state.most_jugs do
    put("brasa" .. i, "visivel", i <= game.top)
    local full = i <= game.life
    if told["full" .. i] ~= full then
      told["full" .. i] = full
      mudar_na_tela("brasa" .. i, "recorte", {full and 0 or 24, 0, 24, 24}, "placar")
    end
  end
end

-- A vida do chefe, em doze partes. Sem chefe, some.
function hud.boss(b)
  put("chefe", "visivel", b ~= nil)
  if not b then return end
  local parts = math.ceil(b.life / b.top * 12)
  if told.parts == parts then return end
  told.parts = parts
  for i = 1, 12 do mudar_na_tela("fole" .. i, "recorte", {i <= parts and 48 or 72, 4, 24, 16}, "placar") end
end

-- O nome da tecla de uma ação, como a pessoa a escolheu.
local function key(action)
  local low = opcao("teclas." .. action):lower():gsub("^k_", "")
  if #low == 1 then return low:upper() end
  local ok, name = pcall(texto, "tecla." .. low)
  return ok and name or low:upper()
end

-- Uma linha embaixo, por alguns segundos. As teclas entram nos lugares {1} a {4}.
local function write_tip()
  local words = "@" .. tipped[1]
  for i = 2, #tipped do words = words .. "|" .. key(tipped[i]) end
  if tipped.unsaved then words = texto("guardar.titulo") .. ". " .. texto("guardar.porque") end   -- os dois são do Ateliê
  put("dica", "texto", words)
end
local function show_tip(line, seconds)
  tipped, tip_time = line, seconds
  write_tip()
  put("rodape", "visivel", true)
end
function hud.tip(...) show_tip({...}, 6) end
function hud.say(name, seconds) show_tip({name}, seconds or 2.5) end
function hud.unsaved() show_tip({"guardar.porque", unsaved = true}, 8) end

function hud.step(dt)
  if tip_time <= 0 then return end
  tip_time = tip_time - dt
  if tip_time <= 0 then put("rodape", "visivel", false) end
end

local PICTURE = {duplo = 1, garra = 2, peso = 3}
local KEYS = {duplo = "pular", garra = "pular", peso = "baixo"}
local function write_found()
  local name = got
  mudar_na_tela("nome", "texto", "@achado." .. name, "achado")
  mudar_na_tela("como", "texto", "@achado." .. name .. "_como" .. (KEYS[name] and "|" .. key(KEYS[name]) or ""), "achado")
  mudar_na_tela("figura", "recorte", {((PICTURE[name] or 4) - 1) * 24, 24, 24, 24}, "achado")
end
function hud.found(name)
  got = name
  write_found()
  abrir_tela("achado")
end

-- As teclas, e o nome delas no idioma de agora: a pessoa pode ter mudado os dois nas Opções.
function hud.again()
  if tipped then write_tip() end
  if got then write_found() end
end

-- O mapa das salas vistas, na tela da pausa. Quem a abre, logo depois, é comum/pausa.lua.
function hud.map(game, world, x, y)
  for i = 1, drawn do tirar_da_tela("m" .. i, "pausa") end
  drawn = 0
  local function add(house, figure, cut)
    drawn = drawn + 1
    por_na_tela{tela = "pausa", nome = "m" .. drawn, tipo = "imagem", em = "mapa", casa = house, figura = figure, recorte = cut}
  end
  for _, c in ipairs(chart.cells(world, game.seen, x, y)) do
    add(c.house, "arte/mapa.png", {c.piece % 27 * 40, ((c.area - 1) * 3 + c.piece // 27) * 24, 40, 24})
    if c.save then add(c.house, MARKS, {120, 0, 24, 24}) end
    if c.here then add(c.house, MARKS, {96, 0, 24, 24}) end
  end
  for name, n in pairs(PICTURE) do mudar_na_tela("tem_" .. name, "recorte", {(game.skills[name] and n - 1 or 4) * 24, 24, 24, 24}, "pausa") end
  mudar_na_tela("vistas", "texto", "@pausa.vistas|" .. state.count(game.seen) .. "|" .. #world.order .. "|" .. state.count(game.jugs) .. "|" .. state.most_jugs, "pausa")
end

function hud.finish(game, world)
  abrir_tela("fim")
  local minutes = math.floor(game.time / 60)
  mudar_na_tela("conta", "texto", ("@fim.conta|%d|%02d|%d"):format(minutes, math.floor(game.time) % 60, game.falls), "fim")
  mudar_na_tela("achou", "texto", "@pausa.vistas|" .. state.count(game.seen) .. "|" .. #world.order .. "|" .. state.count(game.jugs) .. "|" .. state.most_jugs, "fim")
end

return hud
