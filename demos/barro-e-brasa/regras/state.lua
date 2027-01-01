-- SPDX-License-Identifier: MIT
-- A partida: tudo o que se guarda. Não conhece tela, tecla nem cena.
local state = {
  version = 1,                                               -- a do formato do que se guarda, e não a do jogo
  start_life = 4,
  most_jugs = 2,                                             -- quantos cântaros há nas salas. O placar tem lugar para todos
}

function state.new()
  return {
    version = state.version, room = "b1", x = 0, y = 0,                  -- x e y são do pé do herói; zero e zero é o começo desenhado na sala
    life = state.start_life, top = state.start_life,         -- quanto tem, e quanto cabe
    skills = {}, doors = {}, cracked = {}, jugs = {},        -- por nome: habilidade, porta aberta, sala do chão quebrado e sala do cântaro
    seen = {},                                               -- salas vistas
    boss = false, ended = false,                             -- o Fole caiu, e o fim já se viu
    time = 0, falls = 0,                                     -- segundos de jogo, e quantas vezes se apagou
  }
end

-- O estado que se guardou, pronto para jogar. Nada, com o motivo, se não há ou se é de um jogo mais novo.
-- Mudou o que se guarda? Some um a `version`, e converta aqui a partida de antes: a pessoa não pode perder a dela porque o jogo mudou.
function state.load(saved)
  if not saved then return nil, "vazia" end
  if saved.version ~= state.version then return nil, "versão" end
  return saved
end

function state.count(names)
  local n = 0
  for _ in pairs(names) do n = n + 1 end
  return n
end

-- Uma vez só por nome. Devolve se era novidade.
function state.mark(names, name)
  if names[name] then return false end
  names[name] = true
  return true
end

function state.jug(game, room)
  if not state.mark(game.jugs, room) then return false end
  game.top = game.top + 1
  game.life = game.top
  return true
end

function state.hurt(game, much)
  game.life = math.max(0, game.life - much)
  return game.life == 0
end

function state.heal(game, much)
  local before = game.life
  game.life = math.min(game.top, game.life + much)
  return game.life > before
end

-- O herói descansa num forninho: a brasa enche, e é aqui que ele volta.
function state.rest(game, room, x, y)
  game.room, game.x, game.y, game.life = room, x, y, game.top
end

-- Apagou-se: volta tudo ao que o forninho guardou, menos o tempo e a conta das quedas.
function state.back(game, saved)
  saved.time, saved.falls = game.time, game.falls + 1
  return saved
end

return state
