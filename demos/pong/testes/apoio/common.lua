-- SPDX-License-Identifier: MIT
-- O que os testes dividem: abrir as regras sem nada do mundo de fora, comparar tabelas, e quem joga no lugar das pessoas.
local common = {}

-- As regras abrem só com isto: sem seno, potência nem sorteio do Lua, sem cena e sem hora. Usar outra coisa para o teste com erro.
local allowed = {
  type = type, next = next, table = {concat = table.concat}, string = string,
  math = {abs = math.abs, floor = math.floor, max = math.max, min = math.min, type = math.type},
}
local closed = setmetatable({}, {
  __index = function(_, name) return allowed[name] or error("as regras usaram '" .. name .. "', que não é delas", 2) end,
  __newindex = function(_, name) error("as regras criaram a variável global '" .. name .. "'", 2) end,
})
allowed.incluir = function(file) return incluir(file, closed) end
common.rules = incluir("regras/rules.lua", closed)
common.machine = incluir("regras/machine.lua", closed)
common.recording = incluir("regras/recording.lua", closed)
local rules, machine = common.rules, common.machine

-- A tabela em texto, com as chaves em ordem. Número com vírgula para o teste: nas regras não há nenhum.
function common.text(value)
  if type(value) == "string" then return string.format("%q", value) end
  if math.type(value) == "integer" or type(value) == "boolean" or value == nil then return tostring(value) end
  assert(type(value) == "table", "não é dado inteiro: " .. tostring(value))
  local names, parts = {}, {}
  for name in pairs(value) do names[#names + 1] = name end
  table.sort(names, function(a, b) return tostring(a) < tostring(b) end)
  for i, name in ipairs(names) do parts[i] = tostring(name) .. "=" .. common.text(value[name]) end
  return "{" .. table.concat(parts, " ") .. "}"
end

function common.same(got, want, what)
  local a, b = common.text(got), common.text(want)
  if a ~= b then error((what or "diferente") .. ": veio " .. a .. ", e era " .. b, 2) end
end

-- A mesma tabela, copiada até o fim.
function common.clone(value)
  if type(value) ~= "table" then return value end
  local twin = {}
  for name, inside in pairs(value) do twin[name] = common.clone(inside) end
  return twin
end

-- Uma bola em jogo, com o que se quiser mudar.
function common.rally(ball, left, right)
  local game = assert(rules.new_game(1))
  game.wait, game.ball = 0, ball
  game.paddles = {left or rules.HEIGHT // 2, right or rules.HEIGHT // 2}
  return game
end

-- O primeiro aviso desse tipo, ou nil.
function common.find(notices, kind)
  for _, notice in ipairs(notices) do if notice.kind == kind then return notice end end
end

-- ---- Quem joga. Cada um é uma função que recebe o que vê e devolve a ordem; todos veem com atraso, como gente.

-- `late` passos de atraso: devolve o que viu há tanto tempo.
local function memory_of(late)
  local past, at = {}, 0
  return function(view)
    at = at + 1
    past[at] = view
    local old = past[at - late] or past[1]
    past[at - late] = nil
    return old
  end
end

-- Quem joga simples: só teclas, um quarto de segundo de atraso, e a ideia de ir para a altura em que a bola está. Não prevê nada.
function common.simple()
  local seen = memory_of(15)
  return function(view)
    local away = seen(view).y - view.paddle
    return rules.order(nil, away > 6000 and 1 or away < -6000 and -1 or 0)
  end
end

-- Quem joga bem: vê com um quinto de segundo, sabe onde a bola chega, também com tabela, e devolve com a beira, para o lado longe do outro. Erra a
-- mira em até 6 pontos na bola lenta, e no dobro na mais rápida.
function common.skilled(seed)
  local seen, miss, coming = memory_of(12), 0, false
  local middle, low, high = rules.HEIGHT // 2, rules.BALL, rules.HEIGHT - rules.BALL
  return function(view)
    local ball = seen(view)
    if ball.vx < 0 and not coming then miss, seed = rules.draw(seed, 12001) end
    coming = ball.vx < 0
    if not coming then return rules.aim(middle) end
    local y = ball.y + ball.vy * (ball.x - rules.PLANE) // -ball.vx
    while y < low or y > high do y = y < low and 2 * low - y or 2 * high - y end
    return rules.aim(y + (view.other > middle and 11000 or -11000) + (miss - 6001) * -ball.vx // rules.START)
  end
end

function common.computer(level, seed)
  local memory = assert(machine.new(level, seed))
  return function(view)
    local order
    memory, order = machine.play(memory, view)
    return order
  end
end

-- Uma partida inteira entre os dois. `see(game, notices, left, right)`, se houver, é chamada a cada passo.
function common.match(seed, goal, left, right, see)
  local game, steps = assert(rules.new_game(seed, goal)), 0
  while game.winner == 0 do
    local a, b = left(rules.view(game, 1)), right(rules.view(game, 2))
    local notices
    game, notices = rules.step(game, a, b)
    if not game then error(notices) end
    if see then see(game, notices, a, b) end
    steps = steps + 1
    if steps % 500 == 0 then coroutine.yield() end
    assert(steps < 200000, "a partida não acaba")
  end
  return game, steps
end

-- Em quantas de `rounds` partidas `one` ganha de `other`, trocando de lado, e quantos pontos e passos houve. Cada um é função da semente.
function common.contest(rounds, goal, one, other)
  local wins, points, lost, steps = 0, 0, 0, 0
  for round = 1, rounds do
    local side = round % 2 + 1
    local a, b = one(round * 7919), other(round * 104729)
    local game, took = common.match(round, goal, side == 1 and a or b, side == 1 and b or a)
    wins = wins + (game.winner == side and 1 or 0)
    points, lost, steps = points + game.score[side], lost + game.score[3 - side], steps + took
  end
  return wins, points, lost, steps
end

return common
