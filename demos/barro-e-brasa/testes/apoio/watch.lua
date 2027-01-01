-- SPDX-License-Identifier: MIT
-- Quem vigia as entradas ao acaso. testes/jogador/barro.py o põe no fim de scripts/jogo.lua, numa cópia do jogo: por isso ele vê as variáveis de lá.
-- Só olha, e diz: VIGIA defeito ...; VIGIA abriu, guardou ou voltou, com o estado inteiro; VIGIA aqui, com o lugar; VIGIA tela, com a que ficou por cima.
local play_step, play_start, play_keep, play_key = passo, comeco, guardar, acionou
local kept, falls, waiting, steps = false, 0, 0, 0

local function say(what, more) dizer("VIGIA " .. what .. " " .. more) end
local function written(value)                                -- sempre igual para a mesma tabela
  if type(value) ~= "table" then return tostring(value) end
  local list = {}
  for name, one in pairs(value) do list[#list + 1] = name .. "=" .. written(one) end
  table.sort(list)
  return "{" .. table.concat(list, ",") .. "}"
end
local function whole(g)                                      -- o tempo e as quedas à parte: seguem também para quem se apaga
  local rest = {}
  for name, one in pairs(g) do if name ~= "time" and name ~= "falls" then rest[name] = one end end
  return g.falls .. " " .. written(rest)
end

function guardar(...)
  local why = play_keep(...)
  kept = not why
  return why
end
local function check_kept()
  if not kept then return end
  kept = false
  local disk = recuperar().jogo
  if written(disk) ~= written(game) then say("defeito", "o guardado não é o jogado: " .. written(disk) .. " e " .. written(game)) end
  say("guardou", whole(disk))
end
function comeco(...)
  play_start(...)
  falls = game.falls
  say("abriu", whole(game))
  check_kept()
end

function passo(dt)
  play_step(dt)
  steps = steps + 1
  check_kept()
  if falls ~= game.falls then falls = game.falls; say("voltou", whole(game)) end
  waiting = wait and waiting + 1 or 0
  if waiting > 90 then say("defeito", "a espera não acaba, na sala " .. room.id) end
  local x, y = hero_at()
  if not wait then
    if rooms.at(world, x, y - 9) ~= room then say("defeito", ("fora da sala %s: %g, %g"):format(room.id, x, y)) end
    if rooms.letter(room, rooms.cell_at(room, x, y - 9)) == "#" then say("defeito", ("dentro da parede, na sala %s: %g, %g"):format(room.id, x, y)) end
    if game.life < 1 or game.life > game.top then say("defeito", "a brasa passou do que pode: " .. game.life) end
  end
  if steps % 5 == 0 then say("aqui", ("%s %.2f %.2f %s"):format(room.id, x, y, wait and "espera" or "joga")) end
end

function acionou(...)
  play_key(...)
  say("botão", (...))
end
