-- SPDX-License-Identifier: MIT
-- A máquina que joga. Ela recebe o que rules.view mostra e responde com uma ordem, como uma pessoa: a raquete dela tem a mesma velocidade.
--
-- Olha a bola de tempos em tempos, e só age sobre o que viu no olhar anterior: o que ela sabe tem sempre o atraso do nível, ou mais. E mira
-- errado, com um erro sorteado a cada bola que vem, maior quanto mais depressa ela vem.
local rules = incluir("regras/rules.lua")
local machine = {order = {"easy", "medium", "hard"}}

-- delay    passos entre um olhar e agir sobre ele
-- spread   o maior erro da mira na velocidade do saque, em milésimos de ponto
-- sees     "ball": vai para a altura em que viu a bola; "line": faz a conta de onde ela chega, sem contar com a tabela; "bounce": conta com ela
machine.levels = {
  easy = {delay = 24, spread = 20000, sees = "ball"},
  medium = {delay = 16, spread = 33000, sees = "line"},
  hard = {delay = 10, spread = 15000, sees = "bounce"},
}

local LOW, HIGH = rules.BALL, rules.HEIGHT - rules.BALL

-- A memória da máquina, também só de dados, para se gravar com a partida:
--   level    o nível
--   seed     a semente dos erros, que não é a da partida
--   left     passos até o próximo olhar
--   seen     a bola no último olhar, {x, y, vx, vy}; vazia antes do primeiro
--   coming   se a última bola em que pensou vinha para ela
--   error    o erro desta bola, de -1000 a 1000
--   order    o que está mandando
function machine.new(level, seed)
  if not machine.levels[level] then return nil, "esse nível não existe" end
  if math.type(seed) ~= "integer" or seed < 0 or seed >= 1 << 52 then return nil, "a semente é um inteiro de 0 a 2^52 - 1" end
  return {level = level, seed = seed, left = 1, seen = {}, coming = false, error = 0, order = 0}
end

-- Em que altura a bola vista chega à raquete, pelo que o nível sabe.
local function guess(seen, sees)
  if sees == "ball" then return seen.y end
  local y = seen.y + seen.vy * math.max(0, seen.x - rules.PLANE) // -seen.vx
  if sees == "bounce" then                                     -- dobra o caminho em cada tabela
    local span = HIGH - LOW
    local along = (y - LOW) % (2 * span)
    y = LOW + (along > span and 2 * span - along or along)
  end
  return math.max(LOW, math.min(HIGH, y))
end

local function think(memory, level)
  local seen = memory.seen
  local coming = seen.vx < 0
  if coming and not memory.coming then
    local drawn
    drawn, memory.seed = rules.draw(memory.seed, 2001)
    memory.error = drawn - 1001
  end
  memory.coming = coming
  if coming then
    local miss = memory.error * level.spread // 1000 * -seen.vx // rules.START
    memory.order = rules.aim(guess(seen, level.sees) + miss)
  else
    memory.order = level.sees == "ball" and 0 or rules.aim(rules.HEIGHT // 2)  -- o fácil espera onde está; os outros voltam ao meio
  end
end

-- Um passo da máquina: chame em todo passo, também na espera do saque. Devolve a memória depois e a ordem para rules.step.
function machine.play(memory, view)
  local level = machine.levels[memory.level]
  local after = {
    level = memory.level, seed = memory.seed, left = memory.left - 1, seen = memory.seen, coming = memory.coming, error = memory.error,
    order = memory.order,
  }
  if after.left == 0 then
    if after.seen.x then think(after, level) end
    after.seen, after.left = {x = view.x, y = view.y, vx = view.vx, vy = view.vy}, level.delay
  end
  return after, after.order
end

-- A memória guardada, conferida, numa tabela nova. Estragada, devolve nil e o motivo.
function machine.restore(saved)
  if type(saved) ~= "table" then return nil, "não é a memória da máquina" end
  local function whole(value, low, high) return math.type(value) == "integer" and value >= low and value <= high end
  local level = type(saved.level) == "string" and machine.levels[saved.level]
  if not level then return nil, "esse nível não existe" end
  if not whole(saved.seed, 0, (1 << 52) - 1) then return nil, "a semente da máquina não serve" end
  if not whole(saved.left, 1, level.delay) then return nil, "a espera da máquina não existe" end
  if not whole(saved.error, -1000, 1000) or type(saved.coming) ~= "boolean" then return nil, "o erro da máquina não existe" end
  if not rules.is_order(saved.order) then return nil, "a máquina manda uma ordem que não existe" end
  local seen = saved.seen
  if type(seen) ~= "table" then return nil, "falta a bola que a máquina viu" end
  if next(seen) ~= nil then
    local inside = whole(seen.x, -rules.BALL, rules.WIDTH + rules.BALL) and whole(seen.y, LOW, HIGH)
    if not inside or not whole(seen.vx, -rules.TOP, rules.TOP) or not whole(seen.vy, -rules.TOP, rules.TOP) then
      return nil, "a máquina viu uma bola que não existe"
    end
    seen = {x = seen.x, y = seen.y, vx = seen.vx, vy = seen.vy}
  elseif saved.left ~= 1 then
    return nil, "falta a bola que a máquina viu"
  end
  return {
    level = saved.level, seed = saved.seed, left = saved.left, seen = seen or {}, coming = saved.coming, error = saved.error, order = saved.order,
  }
end

return machine
