-- SPDX-License-Identifier: MIT
-- A gravação do que cada lado mandou, e a partida que se repete a partir dela. As ordens da máquina vão junto: para repetir não é preciso ela.
--
-- Guardada, é {rules, seed, goal, steps, orders}, e full = true se encheu antes de a partida acabar. Em `orders` cada troca de ordem são seis letras: duas da ordem da esquerda, duas da
-- direita e duas de quantos passos ela durou.
local rules = incluir("regras/rules.lua")
local recording = {
  RULES = 1,                                                   -- mudou uma conta das regras ou uma medida? Aumente: a gravação de antes acabaria em outro placar
  MOST = 100000,                                               -- trocas de ordem: o motor guarda até 1 MB de texto, e isto dá 600 mil letras
}

local LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"
local PIECE, LARGEST = 6, 64 * 64 - 1
local digit = {}
for i = 1, #LETTERS do digit[LETTERS:byte(i)] = i - 1 end

local function letters(number)
  local high, low = number // 64 + 1, number % 64 + 1
  return LETTERS:sub(high, high) .. LETTERS:sub(low, low)
end

-- As duas ordens e os passos da troca que começa em `at`.
local function piece(orders, at)
  local a, b, c, d, e, f = orders:byte(at, at + PIECE - 1)
  return digit[a] * 64 + digit[b], digit[c] * 64 + digit[d], digit[e] * 64 + digit[f]
end

-- Uma gravação que começa, com a semente e os pontos que foram a rules.new_game.
function recording.new(seed, goal)
  return {seed = seed, goal = goal or 7, steps = 0, changes = 0, pieces = {}, left = 0, right = 0, count = 0}
end

local function close(tape)
  return letters(tape.left) .. letters(tape.right) .. letters(tape.count)
end

-- Anota as ordens de um passo, depois de rules.step o aceitar: o recusado não aconteceu, e não se anota. É a única função das regras que muda o que recebe: copiar a gravação a cada passo custaria caro.
-- Cheia, devolve nil e o motivo, e daí em diante não anota mais nada, nem depois de guardada e aberta: um passo depois do que faltou faria outro
-- jogo. O que já tem continua valendo, até onde foi.
function recording.add(tape, left, right)
  if tape.full then return nil, "a gravação encheu" end
  if tape.count == 0 or tape.left ~= left or tape.right ~= right or tape.count == LARGEST then
    if tape.changes >= recording.MOST then
      tape.full = true
      return nil, "a gravação encheu"
    end
    if tape.count > 0 then tape.pieces[#tape.pieces + 1] = close(tape) end
    tape.left, tape.right, tape.count, tape.changes = left, right, 0, tape.changes + 1
  end
  tape.count, tape.steps = tape.count + 1, tape.steps + 1
  return true
end

-- A gravação em forma de guardar. A que recebeu continua servindo.
function recording.save(tape)
  return {
    rules = recording.RULES, seed = tape.seed, goal = tape.goal, steps = tape.steps, full = tape.full,
    orders = table.concat(tape.pieces) .. (tape.count > 0 and close(tape) or ""),
  }
end

-- Cem mil trocas, uma a uma, não caberiam no teto de instruções de uma chamada. Por isso quem as confere é o gsub, com estas tabelas: cada ordem
-- que existe vira um ponto, e cada letra de duração vira tantos pontos quanto vale, para o tamanho do texto ser a soma.
local known, dots = {}, {}
for order = 0, rules.LAST_ORDER do
  if rules.is_order(order) then known[letters(order)] = "." end
end
for i = 1, #LETTERS do dots[LETTERS:sub(i, i)] = ("."):rep(i - 1) end

local function orders_trouble(orders, steps)
  local wrong = orders:gsub("(....)..", "%1"):gsub("..", known):find("[^.]")
  if wrong then return "troca " .. (wrong + 1) // 2 .. ": essa ordem não existe" end
  local empty = orders:gsub("....(..)", "%1"):gsub("..", {AA = "."}):find(".", 1, true)
  if empty then return "troca " .. (empty + 1) // 2 .. ": não dura nenhum passo" end
  local total = #orders:gsub("....(.).", "%1"):gsub(".", dots) * 64 + #orders:gsub(".....(.)", "%1"):gsub(".", dots)
  if total ~= steps then return "a gravação diz ter " .. steps .. " passos, e tem " .. total end
end

-- O que dá para ver sem jogar. Só ao repetir se vê se há passos depois do fim da partida.
local function trouble(saved)
  if type(saved) ~= "table" then return "não é uma gravação" end
  if saved.rules ~= recording.RULES then return "a gravação é de outra versão das regras" end
  local game, why = rules.new_game(saved.seed, saved.goal)
  if not game or not saved.goal then return why or "não diz até quantos pontos vai" end
  local orders = saved.orders
  if type(orders) ~= "string" or #orders % PIECE ~= 0 then return "as ordens estão cortadas" end
  if #orders > recording.MOST * PIECE then return "a gravação é comprida demais" end
  local wrong = orders:find("[^%w_-]")
  if wrong then return "troca " .. (wrong - 1) // PIECE + 1 .. ": há uma letra que não serve" end
  if math.type(saved.steps) ~= "integer" or saved.steps < 0 then return "não diz quantos passos tem" end
  if saved.full ~= nil and saved.full ~= true then return "não diz direito se encheu" end
  return orders_trouble(orders, saved.steps)
end

-- Abre uma gravação guardada no meio da partida, para continuar a anotar nela. Estragada, devolve nil e o motivo.
-- Passos depois do fim da partida ela não vê, porque não joga: só são recusados ao repetir.
function recording.open(saved)
  local why = trouble(saved)
  if why then return nil, why end
  local tape = recording.new(saved.seed, saved.goal)
  tape.steps, tape.full = saved.steps, saved.full
  local orders = saved.orders
  if orders ~= "" then                                         -- a última troca fica aberta: o passo seguinte pode ser igual a ela
    tape.left, tape.right, tape.count = piece(orders, #orders - PIECE + 1)
    tape.pieces[1], tape.changes = orders:sub(1, -PIECE - 1), #orders // PIECE
  end
  return tape
end

-- Começa a repetir: {game = a partida no começo, ...}. Estragada, devolve nil e o motivo.
function recording.replay(saved)
  local why = trouble(saved)
  if why then return nil, why end
  return {game = rules.new_game(saved.seed, saved.goal), orders = saved.orders, at = 1, left = 0, right = 0, count = 0}
end

-- Repete até `most` passos, e deixa em `run.game` a partida depois deles. Devolve true quando a gravação acabou, e false se ainda há passos;
-- se ela está estragada, nil e o motivo. `see(game, notices)`, se houver, é chamada a cada passo: é com ela que a tela mostra de novo.
function recording.advance(run, most, see)
  for _ = 1, most do
    if run.count == 0 then
      if run.at > #run.orders then return true end
      run.left, run.right, run.count = piece(run.orders, run.at)
      run.at = run.at + PIECE
    end
    local game, notices = rules.step(run.game, run.left, run.right)
    if not game then return nil, "troca " .. run.at // PIECE .. ": " .. notices end
    run.game, run.count = game, run.count - 1
    if see then see(game, notices) end
  end
  return false
end

return recording
