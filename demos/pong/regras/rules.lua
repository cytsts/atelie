-- SPDX-License-Identifier: MIT
-- As regras do Pong: as raquetes, a bola, as tabelas, o ponto, o saque e o placar. Não conhece tela, som, toque, arquivo nem hora.
-- Toda função recebe uma partida e devolve outra, sem mexer na que recebeu. Um passo vale 1/60 de segundo.
--
-- Medida de lugar é em milésimos de ponto da cena, e a de velocidade, em milésimos por passo: tudo é inteiro, e por isso a mesma entrada dá
-- o mesmo jogo em toda máquina. Conta a partir do canto de cima, à esquerda, com y para baixo. O lado 1 é o da esquerda; o 2, o da direita.
--
-- A partida é só número e lista de números, e por isso se grava:
--   goal       quantos pontos ganham a partida
--   score      os pontos de cada lado
--   paddles    o meio de cada raquete, em y
--   ball       {x, y, vx, vy}: o meio da bola e quanto ela anda por passo
--   wait       quantos passos faltam para o saque; 0 com a bola em jogo
--   receiver   o lado para onde vai o saque deste ponto
--   hits       quantas vezes a bola bateu em raquete neste ponto
--   winner     quem ganhou; 0 enquanto ninguém
--   seed       a semente do próximo sorteio
local rules = {
  POINT = 1000, STEPS = 60,                                    -- milésimos num ponto da cena, e passos num segundo
  WIDTH = 320000, HEIGHT = 180000,                             -- a quadra
  BALL = 2500,                                                 -- metade do lado da bola, que é quadrada
  PADDLE = 16000, THICK = 4000, FACE = 12000,                  -- metade da altura da raquete, a grossura, e a distância da frente dela ao fundo da quadra
  PADDLE_SPEED = 4000,                                         -- o que uma raquete anda por passo, no máximo
  START = 2500, GAIN = 100, TOP = 5000,                        -- quanto a bola avança por passo no saque, quanto ganha em cada raquete, e o teto
  FLATTEST = 50, STEEPEST = 1000,                              -- quanto a bola sobe ou desce em cada mil que avança: nunca reta, nunca mais de 45 graus
  PAUSE = 60,                                                  -- passos parada antes do saque
  LONGEST = 99,                                                -- o maior placar que se pode pedir
}
rules.PLANE = rules.FACE + rules.BALL                          -- onde está o meio da bola quando ela encosta na raquete da esquerda
rules.REACH = rules.PADDLE + rules.BALL                        -- a que distância do meio da raquete a bola ainda pega nela

local LOW, HIGH = rules.BALL, rules.HEIGHT - rules.BALL        -- o meio da bola encostada em cada tabela
local SEED_MASK = (1 << 52) - 1                                -- o motor grava número como double: uma semente maior perderia o fim

-- a * b / c sem vírgula, cortado para o lado do zero: assim cada canto da quadra é o espelho exato do outro.
local function share(a, b, c)
  local product = a * b
  return product < 0 and -(-product // c) or product // c
end

local function within(value, low, high) return math.max(low, math.min(high, value)) end

-- O sorteio: um inteiro de 1 a n, e a semente seguinte.
function rules.draw(seed, n)
  seed = seed + 0x9E3779B97F4A7C15 & SEED_MASK
  local mixed = (seed ~ seed >> 30) * 0xBF58476D1CE4E5B9
  mixed = (mixed ~ mixed >> 27) * 0x94D049BB133111EB
  return ((mixed ~ mixed >> 31) >> 1) % n + 1, seed
end

-- ---- O que cada lado manda: um inteiro só, para se gravar e repetir.
--   0              nada: a raquete fica onde está
--   1 a 201        tecla ou alavanca: 101 mais a força, de -100, para cima, a 100, para baixo. Força zero é a ordem 0: 101 não existe, e é recusada
--   300 a 2100     dedo: 300 mais o lugar, em décimos de ponto
local KEY, FINGER = 101, 300
local TENTH = rules.POINT // 10
rules.LAST_ORDER = FINGER + rules.HEIGHT // TENTH

function rules.is_order(order)
  return math.type(order) == "integer" and (order >= 0 and order < KEY + 101 and order ~= KEY or order >= FINGER and order <= rules.LAST_ORDER)
end

-- A ordem de ir até `y`, em milésimos de ponto.
function rules.aim(y)
  return FINGER + (within(y, 0, rules.HEIGHT) + TENTH // 2) // TENTH
end

-- A ordem de um lado, com o que a tela leu: `finger`, o y do dedo em pontos da cena, ou nil sem dedo; `key`, de -1, para cima, a 1, para
-- baixo, ou nil. Com os dois ao mesmo tempo vale a tecla, e ao soltá-la a raquete volta a seguir o dedo.
function rules.order(finger, key)
  if key and key == key then
    local force = math.floor(within(key, -1, 1) * 100 + 0.5)
    if force ~= 0 then return KEY + force end
  end
  if finger and finger == finger then return rules.aim(math.floor(within(finger, 0, rules.HEIGHT // rules.POINT) * rules.POINT)) end
  return 0
end

-- ---- A partida

local function centre(game)
  game.ball = {x = rules.WIDTH // 2, y = rules.HEIGHT // 2, vx = 0, vy = 0}
end

-- Uma partida nova até `goal` pontos; sem ele, 7. Quem recebe o primeiro saque é sorteado. Pedido que não serve devolve nil e o motivo.
function rules.new_game(seed, goal)
  goal = goal or 7
  if math.type(seed) ~= "integer" or seed < 0 or seed > SEED_MASK then return nil, "a semente é um inteiro de 0 a 2^52 - 1" end
  if math.type(goal) ~= "integer" or goal < 1 or goal > rules.LONGEST then return nil, "a partida vai de 1 a " .. rules.LONGEST .. " pontos" end
  local receiver
  receiver, seed = rules.draw(seed, 2)
  local middle = rules.HEIGHT // 2
  local game = {goal = goal, score = {0, 0}, paddles = {middle, middle}, wait = rules.PAUSE, receiver = receiver, hits = 0, winner = 0, seed = seed}
  centre(game)
  return game
end

local function copy(game)
  local score, paddles, ball = game.score, game.paddles, game.ball
  return {
    goal = game.goal, score = {score[1], score[2]}, paddles = {paddles[1], paddles[2]}, ball = {x = ball.x, y = ball.y, vx = ball.vx, vy = ball.vy},
    wait = game.wait, receiver = game.receiver, hits = game.hits, winner = game.winner, seed = game.seed,
  }
end

-- Quanto a bola avança por passo depois de tantas raquetes no mesmo ponto.
function rules.pace(hits) return math.min(rules.START + hits * rules.GAIN, rules.TOP) end

-- A raquete depois de um passo. Dedo longe não a faz saltar: ela vai até ele na mesma velocidade da tecla.
local function carry(y, order)
  local speed = rules.PADDLE_SPEED
  if order == 0 then return y end
  if order < FINGER then
    y = y + share(order - KEY, speed, 100)
  else
    y = y + within((order - FINGER) * TENTH - y, -speed, speed)
  end
  return within(y, rules.PADDLE, rules.HEIGHT - rules.PADDLE)
end

-- Manda a bola para o lado `way`, -1 ou 1, subindo ou descendo `slope` em cada mil.
local function send(ball, way, pace, slope)
  ball.vx, ball.vy = way * pace, share(pace, slope, 1000)
end

local function serve(game, notices)
  local slope, side
  slope, game.seed = rules.draw(game.seed, 501)
  side, game.seed = rules.draw(game.seed, 2)
  slope = slope + 99                                           -- de 100 a 600: nem reta, nem impossível
  send(game.ball, game.receiver == 1 and -1 or 1, rules.START, side == 1 and -slope or slope)
  notices[#notices + 1] = {kind = "serve", side = game.receiver}
end

-- A bola avança `distance` para o lado em que vai, e bate nas tabelas que houver no caminho.
local function roll(ball, distance, notices)
  local pace, way = math.abs(ball.vx), ball.vx < 0 and -1 or 1
  ball.x = ball.x + way * distance
  local y = ball.y + share(ball.vy, distance, pace)
  while y < LOW or y > HIGH do
    local top = y < LOW
    local over = top and LOW - y or y - HIGH
    notices[#notices + 1] = {kind = "wall", side = top and "top" or "bottom", x = ball.x - way * share(over, pace, math.abs(ball.vy))}
    y = top and LOW + over or HIGH - over
    ball.vy = -ball.vy
  end
  ball.y = y
end

-- A bola chegou à frente da raquete de `side`. Se pega, volta: reta do meio, inclinada da beira. Devolve se pegou.
local function strike(game, side, notices)
  local ball = game.ball
  local offset = ball.y - game.paddles[side]
  if math.abs(offset) > rules.REACH then return false end
  game.hits = game.hits + 1
  local slope = share(offset, rules.STEEPEST, rules.REACH)
  notices[#notices + 1] = {kind = "paddle", side = side, x = ball.x, y = ball.y, offset = slope}
  if math.abs(slope) < rules.FLATTEST then slope = ball.vy < 0 and -rules.FLATTEST or rules.FLATTEST end
  send(ball, side == 1 and 1 or -1, rules.pace(game.hits), slope)
  return true
end

local function score(game, side, notices)
  notices[#notices + 1] = {kind = "point", side = side, y = game.ball.y}
  game.score[side] = game.score[side] + 1
  game.hits, game.receiver = 0, side
  centre(game)
  if game.score[side] == game.goal then
    game.winner = side
    notices[#notices + 1] = {kind = "over", side = side}
  else
    game.wait = rules.PAUSE
  end
end

-- O caminho da bola neste passo, parando em cada coisa que há nele: a frente da raquete e o fundo da quadra. Ela não pula nenhuma, por mais
-- que ande num passo só.
local function fly(game, notices)
  local ball = game.ball
  local left = math.abs(ball.vx)
  while true do
    local side = ball.vx < 0 and 1 or 2
    local depth = side == 1 and ball.x or rules.WIDTH - ball.x  -- a que distância está do fundo para onde vai
    local before = depth > rules.PLANE                          -- já passou da raquete? Então só falta sair
    local stop = before and depth - rules.PLANE or depth + rules.BALL
    if left < stop then return roll(ball, left, notices) end
    roll(ball, stop, notices)
    left = left - stop
    if not before then return score(game, 3 - side, notices) end
    strike(game, side, notices)
  end
end

-- Um passo: `left` e `right` são as ordens de cada lado, de rules.order. Devolve a partida depois e a lista do que houve, na ordem:
--   {kind = "serve", side}                 o saque saiu, para esse lado
--   {kind = "wall", side, x}               bateu na tabela "top" ou "bottom", em x
--   {kind = "paddle", side, x, y, offset}  bateu na raquete; offset vai de -1000, na beira de cima, a 1000, na de baixo
--   {kind = "point", side, y}              ponto desse lado; y é a altura em que a bola saiu
--   {kind = "over", side}                  e com ele ganhou a partida
-- Ordem que não existe, ou partida acabada, devolve nil e o motivo.
function rules.step(game, left, right)
  if game.winner ~= 0 then return nil, "a partida já acabou" end
  if not rules.is_order(left) or not rules.is_order(right) then return nil, "essa ordem não existe" end
  local after, notices = copy(game), {}
  after.paddles[1], after.paddles[2] = carry(game.paddles[1], left), carry(game.paddles[2], right)
  if after.wait > 0 then
    after.wait = after.wait - 1
    if after.wait == 0 then serve(after, notices) end
  else
    fly(after, notices)
  end
  return after, notices
end

-- O que um jogador vê, sempre como se estivesse à esquerda: a bola e as raquetes. Não há nele a semente nem o que o outro está mandando.
function rules.view(game, side)
  local ball, mirror = game.ball, side == 2
  return {
    x = mirror and rules.WIDTH - ball.x or ball.x, y = ball.y, vx = mirror and -ball.vx or ball.vx, vy = ball.vy,
    paddle = game.paddles[side], other = game.paddles[3 - side],
  }
end

-- ---- Abrir uma partida guardada

local function whole(value, low, high) return math.type(value) == "integer" and value >= low and value <= high end
local function pair(list, low, high) return type(list) == "table" and #list == 2 and whole(list[1], low, high) and whole(list[2], low, high) end

local function ball_trouble(game)
  local ball = game.ball
  if type(ball) ~= "table" then return "falta a bola" end
  if not whole(ball.x, -rules.BALL, rules.WIDTH + rules.BALL) or not whole(ball.y, LOW, HIGH) then return "a bola está fora da quadra" end
  if game.wait > 0 or game.winner ~= 0 then
    local still = ball.x == rules.WIDTH // 2 and ball.y == rules.HEIGHT // 2 and ball.vx == 0 and ball.vy == 0
    return not still and "a bola tinha de estar parada no meio" or nil
  end
  local pace = rules.pace(game.hits)
  if not whole(ball.vx, -pace, pace) or math.abs(ball.vx) ~= pace then return "a velocidade da bola não é a de " .. game.hits .. " batidas" end
  if not whole(ball.vy, -pace, pace) or math.abs(ball.vy) < share(pace, rules.FLATTEST, 1000) then return "a bola vai numa inclinação que não existe" end
end

-- A partida guardada, conferida, numa tabela nova. Estragada, devolve nil e o motivo.
function rules.restore(saved)
  if type(saved) ~= "table" then return nil, "não é uma partida" end
  if not whole(saved.goal, 1, rules.LONGEST) then return nil, "não diz até quantos pontos vai" end
  if not pair(saved.score, 0, saved.goal) then return nil, "o placar não existe" end
  if not whole(saved.winner, 0, 2) then return nil, "não diz se alguém ganhou" end
  for side = 1, 2 do
    if (saved.score[side] == saved.goal) ~= (saved.winner == side) then return nil, "o placar e o vencedor não combinam" end
  end
  if not pair(saved.paddles, rules.PADDLE, rules.HEIGHT - rules.PADDLE) then return nil, "uma raquete está fora da quadra" end
  if not whole(saved.wait, 0, saved.winner == 0 and rules.PAUSE or 0) then return nil, "a espera do saque não existe" end
  if not whole(saved.receiver, 1, 2) then return nil, "não diz para quem vai o saque" end
  if not whole(saved.seed, 0, SEED_MASK) then return nil, "a semente não serve" end
  local resting = saved.wait > 0 or saved.winner ~= 0
  if not whole(saved.hits, 0, resting and 0 or SEED_MASK) then return nil, "a conta de batidas não existe" end
  local why = ball_trouble(saved)
  if why then return nil, why end
  return copy(saved)
end

return rules
