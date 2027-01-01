-- SPDX-License-Identifier: MIT
-- O que os testes dividem: carregar as regras isoladas, sortear com semente, comparar, gravar e jogar uma partida.
local help = {}

-- As regras só enxergam isto. Tela, arquivo, hora, sorteio próprio ou variável solta é erro na hora.
local allowed = {assert = assert, error = error, ipairs = ipairs, pairs = pairs, tostring = tostring, type = type, math = {}, table = table, string = string}
for name, part in pairs(math) do
  if name ~= "random" and name ~= "randomseed" then allowed.math[name] = part end
end

-- Os quatro arquivos das regras, abertos do zero: hands, draw, game e bot.
function help.rules()
  local sealed = {}
  function sealed.incluir(file) return incluir(file, sealed) end
  setmetatable(sealed, {
    __index = function(_, name) return allowed[name] or error("as regras usam " .. name .. ", que não é delas", 2) end,
    __newindex = function(_, name) error("as regras criam a variável solta " .. name, 2) end,
  })
  local function open(name) return sealed.incluir("regras/" .. name .. ".lua") end
  return open("hands"), open("draw"), open("table"), open("machine")
end

-- O sorteio dos testes, separado dos do jogo: random(n) dá de 1 a n. É um xorshift de 64 bits.
function help.dice(seed)
  local x = seed * 0x9E3779B97F4A7C15 | 1
  return function(n)
    x = x ~ x << 13
    x = x ~ x >> 7
    x = x ~ x << 17
    return (x >> 1) % n + 1
  end
end

-- A tabela escrita como texto, com os nomes em ordem. Recusa o que não se grava: função, tabela que se repete, número quebrado e
-- inteiro que o double em que o Ateliê grava não guarda por inteiro.
function help.write(value, seen)
  local kind = type(value)
  if kind == "string" then return ("%q"):format(value) end
  if kind == "boolean" then return tostring(value) end
  if math.type(value) == "integer" then
    assert(math.abs(value) < 1 << 53 and math.tointeger(value + 0.0) == value, "não cabe no double em que o Ateliê grava: " .. value)
    return tostring(value)
  end
  assert(kind == "table", "não se grava: " .. tostring(value))
  seen = seen or {}
  assert(not seen[value], "a mesma tabela aparece em dois lugares")
  seen[value] = true
  local names, parts = {}, {}
  for name in pairs(value) do names[#names + 1] = name end
  table.sort(names, function(a, b)
    if type(a) == type(b) then return a < b end
    return type(a) == "number"
  end)
  for _, name in ipairs(names) do parts[#parts + 1] = ("[%s]=%s"):format(help.write(name), help.write(value[name], seen)) end
  return "{" .. table.concat(parts, ",") .. "}"
end

function help.read(text) return load("return " .. text, "partida", "t", {})() end

function help.same(got, wanted, what)
  if type(got) == "table" then got = help.write(got) end
  if type(wanted) == "table" then wanted = help.write(wanted) end
  if got ~= wanted then error(("%s: deu %s, e não %s"):format(what, got, wanted), 2) end
end

-- Uma jogada qualquer, entre as que valem. Puxa para seguir na mão, senão quase todas acabam antes da mesa.
function help.any_move(moves, random)
  local luck = random(10)
  if luck == 1 then return "fold" end
  if luck == 2 and moves.raise and random(3) == 1 then return "all_in" end
  if luck <= 5 and moves.raise then
    local range = moves.raise
    return "raise", range.from + random(math.min(range.to - range.from, 3 * range.from) + 1) - 1
  end
  return moves.check and "check" or "call"
end

-- A máquina joga a vez de quem está nela, e a semente dela anda na mesa.
function help.bot_move(game, bot, t, level, work)
  local move, amount
  move, amount, t.machine_seed = bot.decide(game.view(t, t.turn), level, t.machine_seed, work)
  return move, amount
end

-- Joga até sobrar um. `each`, se vier, é chamada depois de cada jogada.
function help.play(game, t, choose, each)
  local hands = 0
  while not game.winner(t) do
    game.start(t)
    hands = hands + 1
    if each then each(t) end
    while t.turn > 0 do
      local move, amount = choose(t)
      local done, why = game.act(t, move, amount)
      if not done then error(("%s %s recusada: %s"):format(move, amount, why)) end
      if each then each(t) end
      coroutine.yield()                                     -- o teto de instruções é por vez, como no jogo
    end
    if hands > 20000 then error("a partida não acaba") end
  end
  return game.winner(t), hands
end

-- Quantas instruções uma chamada gasta, de mil em mil. Ela tem o teto inteiro.
function help.spent(run)
  coroutine.yield()
  local before = restam()
  run()
  return before - restam()
end

return help
