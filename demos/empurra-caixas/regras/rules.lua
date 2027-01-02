-- SPDX-License-Identifier: MIT
-- As regras do Empurra-caixas: andar, empurrar, desfazer até o começo, recomeçar, contar e reconhecer o fim da fase.
-- Não conhece tela, som, toque nem arquivo. Toda função recebe a fase, que regras/reader.lua lê, e a partida, e não muda nenhuma das duas.
--
-- As casas vão de 1 a largura vezes altura, da esquerda para a direita e de cima para baixo. A partida é só número, texto e lista:
--   drawing   o desenho da fase, para saber se ela mudou depois de guardada
--   moves     os passos, uma letra cada: l, r, u e d são esquerda, direita, cima e baixo; maiúscula, se empurrou
--   player    a casa da pessoa
--   boxes     a casa de cada caixa; a caixa 2 é a 2 até o fim
local rules = {MOST_MOVES = 5000}                              -- abrir uma partida refaz os passos todos, e isto cabe numa chamada

local LETTERS = {left = "l", right = "r", up = "u", down = "d"}

-- Quantas casas há desta até a do lado. Serve o nome do lado, "left", e serve a letra do passo, "l" ou "L".
function rules.distance(level, way)
  local letter = way:sub(1, 1):lower()
  return letter == "l" and -1 or letter == "r" and 1 or letter == "u" and -level.width or level.width
end

function rules.new_game(level)
  return {drawing = level.drawing, moves = "", player = level.player, boxes = table.move(level.boxes, 1, #level.boxes, 1, {})}
end

-- A partida em forma de mesa, que se pode mudar: `at` diz que caixa está em cada casa, e `missing`, quantas estão fora do lugar.
local function open(level, game)
  local board = {player = game.player, boxes = {}, at = {}, missing = 0}
  for index, cell in ipairs(game.boxes) do
    board.boxes[index], board.at[cell] = cell, index
    if not level.goals[cell] then board.missing = board.missing + 1 end
  end
  return board
end

local function close(game, board, moves)
  return {drawing = game.drawing, moves = moves, player = board.player, boxes = board.boxes}
end

local function carry(level, board, index, to)
  local from = board.boxes[index]
  board.at[from], board.at[to], board.boxes[index] = nil, index, to
  board.missing = board.missing + (level.goals[from] and 1 or 0) - (level.goals[to] and 1 or 0)
  return {index = index, from = from, to = to}
end

-- Um passo na mesa. Devolve a letra dele e a caixa que andou, se alguma andou; ou nil e o motivo.
local function step(level, board, letter)
  if board.missing == 0 then return nil, "a fase já acabou" end
  local way = rules.distance(level, letter)
  local to = board.player + way
  if level.walls[to] then return nil, "há uma parede" end
  local index, box = board.at[to], nil
  if index then
    if level.walls[to + way] then return nil, "a caixa está encostada na parede" end
    if board.at[to + way] then return nil, "há outra caixa atrás desta" end
    letter, box = letter:upper(), carry(level, board, index, to + way)
  end
  board.player = to
  return letter, box
end

-- Anda uma casa para "left", "right", "up" ou "down", e empurra a caixa que estiver ali. Devolve a partida depois e o movimento, para a tela animar:
--   from, to   de onde e para onde a pessoa foi
--   box        a caixa empurrada: {index, from, to, stuck}; stuck é true se ela parou num canto fora do lugar. Sem caixa, nil
--   solved     true se a fase acabou com este passo
-- Passo que não pode devolve nil e o motivo.
function rules.move(level, game, direction)
  local letter = LETTERS[direction]
  if not letter then return nil, "essa direção não existe" end
  if #game.moves >= rules.MOST_MOVES then return nil, "a partida chegou a " .. rules.MOST_MOVES .. " passos: desfaça ou recomece" end
  local board = open(level, game)
  local taken, box = step(level, board, letter)
  if not taken then return nil, box end
  if box then box.stuck = level.corners[box.to] end
  return close(game, board, game.moves .. taken), {from = game.player, to = board.player, box = box, solved = board.missing == 0}
end

-- Desfaz o último passo, também depois do fim. Devolve a partida de antes e o movimento ao contrário; sem passo nenhum, nil e o motivo.
function rules.undo(level, game)
  if game.moves == "" then return nil, "não há passo para desfazer" end
  local board, letter, box = open(level, game), game.moves:sub(-1), nil
  local way = rules.distance(level, letter)
  if letter == letter:upper() then box = carry(level, board, board.at[game.player + way], game.player) end
  board.player = game.player - way
  return close(game, board, game.moves:sub(1, -2)), {from = game.player, to = board.player, box = box, solved = false}
end

function rules.steps(game) return #game.moves end

function rules.pushes(game)
  local _, count = game.moves:gsub("%u", "")
  return count
end

function rules.is_solved(level, game)
  return open(level, game).missing == 0
end

-- As caixas presas: fora do lugar, com parede de um lado e em cima ou embaixo. Delas a fase não sai sem desfazer.
-- Lista vazia não promete que ainda há saída: duas caixas podem prender uma à outra.
function rules.stuck(level, game)
  local found = {}
  for index, cell in ipairs(game.boxes) do
    if level.corners[cell] then found[#found + 1] = index end
  end
  return found
end

-- Abre uma partida guardada: refaz cada passo desde o começo e confere onde tudo parou. Estragada, devolve nil e o motivo.
function rules.restore(level, saved)
  if type(saved) ~= "table" then return nil, "não é uma partida" end
  if saved.drawing ~= level.drawing then return nil, "a partida é de outra fase, ou o desenho desta mudou" end
  local moves = saved.moves
  if type(moves) ~= "string" then return nil, "faltam os passos" end
  if #moves > rules.MOST_MOVES then return nil, "são mais de " .. rules.MOST_MOVES .. " passos" end
  local wrong = moves:find("[^lrudLRUD]")
  if wrong then return nil, "passo " .. wrong .. ": não é uma direção" end

  local game = rules.new_game(level)
  local board = open(level, game)
  for number = 1, #moves do
    local letter = moves:sub(number, number)
    local taken, why = step(level, board, letter:lower())
    if not taken then return nil, "passo " .. number .. ": " .. why end
    if taken ~= letter then return nil, "passo " .. number .. ": " .. (taken < letter and "empurra uma caixa, e não diz" or "diz que empurra, e não há caixa") end
  end
  if saved.player ~= board.player then return nil, "a pessoa não está onde os passos levam" end
  if type(saved.boxes) ~= "table" then return nil, "faltam as caixas" end
  for index = 1, math.max(#board.boxes, #saved.boxes) do
    if saved.boxes[index] ~= board.boxes[index] then return nil, "a caixa " .. index .. " não está onde os passos levam" end
  end
  return close(game, board, moves)
end

return rules
