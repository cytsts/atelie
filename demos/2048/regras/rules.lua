-- SPDX-License-Identifier: MIT
-- As regras do 2048: deslizar, juntar, sortear a peça nova, contar os pontos, desfazer e guardar o recorde.
-- Não conhece tela, som, toque, arquivo nem hora. Toda função recebe uma partida e devolve outra, sem mexer na que recebeu.
--
-- As casas vão de 1 a 16, da esquerda para a direita e de cima para baixo. Casa vazia é 0; as outras têm o valor da peça.
--
-- A primeira semente vem de fora, e a próxima fica na partida. Por isso desfazer devolve também o sorteio, e a partida gravada
-- continua como continuaria.
local rules = {SIZE = 4, GOAL = 2048, UNDO = 50}

local CELLS = rules.SIZE * rules.SIZE
local SEED_MASK = (1 << 52) - 1                                -- o motor grava número como double: uma semente maior perderia o fim

-- As quatro filas de cada direção, começando pela casa em que as peças param.
local lanes = {left = {}, right = {}, up = {}, down = {}}
for i = 1, rules.SIZE do
  local left, right, up, down = {}, {}, {}, {}
  for j = 1, rules.SIZE do
    left[j] = (i - 1) * rules.SIZE + j
    right[j] = i * rules.SIZE - j + 1
    up[j] = (j - 1) * rules.SIZE + i
    down[j] = CELLS - j * rules.SIZE + i
  end
  lanes.left[i], lanes.right[i], lanes.up[i], lanes.down[i] = left, right, up, down
end

-- O sorteio: um inteiro de 1 a n, e a semente seguinte. Só conta com inteiros, e com a mesma semente responde sempre igual.
function rules.draw(seed, n)
  seed = seed + 0x9E3779B97F4A7C15 & SEED_MASK
  local mixed = (seed ~ seed >> 30) * 0xBF58476D1CE4E5B9
  mixed = (mixed ~ mixed >> 27) * 0x94D049BB133111EB
  return ((mixed ~ mixed >> 31) >> 1) % n + 1, seed
end

-- Põe uma peça nova numa casa vazia: 2 em nove de cada dez vezes, 4 na outra. Muda `cells`; devolve a peça e a semente seguinte.
local function add_piece(cells, seed)
  local empty = {}
  for cell = 1, CELLS do
    if cells[cell] == 0 then empty[#empty + 1] = cell end
  end
  local place, chance
  place, seed = rules.draw(seed, #empty)
  chance, seed = rules.draw(seed, 10)
  local piece = {at = empty[place], value = chance == 10 and 4 or 2}
  cells[piece.at] = piece.value
  return piece, seed
end

-- Uma partida nova, com duas peças. `best` é o recorde que vem de antes; sem ele, zero.
function rules.new_game(seed, best)
  local cells = {}
  for cell = 1, CELLS do cells[cell] = 0 end
  for _ = 1, 2 do
    local _, after = add_piece(cells, seed)
    seed = after
  end
  return {cells = cells, score = 0, best = best or 0, won = false, seed = seed, past = {}}
end

-- Desliza uma fila: as peças andam até encostar, e duas iguais que se encontram viram uma. Cada peça junta uma vez só por lance.
local function slide_lane(before, after, lane, motion)
  local stop, waiting = 0, nil                                -- a última casa ocupada da fila, e a peça dela que ainda pode juntar
  for _, from in ipairs(lane) do
    local value = before[from]
    if value ~= 0 then
      if waiting and waiting.value == value then
        local at = lane[stop]
        after[at] = value * 2
        motion.moves[#motion.moves + 1] = {from = from, to = at, value = value}
        motion.merges[#motion.merges + 1] = {at = at, value = value * 2, from = {waiting.from, from}}
        motion.points = motion.points + value * 2
        waiting = nil
      else
        stop = stop + 1
        waiting = {from = from, to = lane[stop], value = value}
        after[waiting.to] = value
        motion.moves[#motion.moves + 1] = waiting
      end
    end
  end
end

-- O que o lance faz, sem a peça nova: a mesa depois e o movimento, ou nada se nenhuma peça sai do lugar.
local function try(cells, direction)
  local after, motion = {}, {moves = {}, merges = {}, points = 0}
  for cell = 1, CELLS do after[cell] = 0 end
  for _, lane in ipairs(lanes[direction]) do slide_lane(cells, after, lane, motion) end
  for _, move in ipairs(motion.moves) do
    if move.from ~= move.to then return after, motion end
  end
end

-- As direções em que alguma peça anda, sempre na mesma ordem. Sem nenhuma, a partida acabou.
function rules.legal_moves(game)
  local found = {}
  for _, direction in ipairs({"left", "right", "up", "down"}) do
    if try(game.cells, direction) then found[#found + 1] = direction end
  end
  return found
end

function rules.is_over(game)
  return #rules.legal_moves(game) == 0
end

-- Desliza para "left", "right", "up" ou "down". Devolve a partida depois do lance e o movimento, para a tela animar:
--   moves    cada peça que estava na mesa, também a que ficou parada: {from, to, value}, com o valor de antes de juntar
--   merges   cada peça que nasceu de duas: {at, value, from = {a que parou ali, a que chegou}}
--   born     a peça sorteada: {at, value}
--   points   os pontos do lance
--   won      true só no lance em que a primeira peça de 2048 apareceu
-- Lance que não pode devolve nil e o motivo.
function rules.slide(game, direction)
  if not lanes[direction] then return nil, "essa direção não existe" end
  local cells, motion = try(game.cells, direction)
  if not cells then return nil, "nenhuma peça anda para esse lado" end

  local past = game.past
  local first = #past == rules.UNDO and 2 or 1                -- cheio, esquece o lance mais antigo
  past = table.move(past, first, #past, 1, {})
  past[#past + 1] = {cells = game.cells, score = game.score, best = game.best, won = game.won, seed = game.seed}

  local after = {cells = cells, score = game.score + motion.points, won = game.won, past = past}
  after.best = math.max(game.best, after.score)
  for _, merge in ipairs(motion.merges) do
    after.won = after.won or merge.value >= rules.GOAL
  end
  motion.won = after.won and not game.won
  motion.born, after.seed = add_piece(cells, game.seed)
  return after, motion
end

-- Desfaz o último lance: voltam a mesa, os pontos, o recorde e o sorteio. Sem lance guardado, devolve nil e o motivo.
function rules.undo(game)
  local last = game.past[#game.past]
  if not last then return nil, "não há lance para desfazer" end
  return {
    cells = table.move(last.cells, 1, CELLS, 1, {}), score = last.score, best = last.best, won = last.won, seed = last.seed,
    past = table.move(game.past, 1, #game.past - 1, 1, {}),
  }
end

return rules
