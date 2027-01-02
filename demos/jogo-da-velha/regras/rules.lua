-- SPDX-License-Identifier: MIT
-- Jogo da velha: as regras e o placar. Não conhece tela, som, toque, arquivo nem hora.
-- Toda função recebe um estado e devolve outro, sem mexer no que recebeu. Um estado é só dado: dá para gravar.
--
-- As casas vão de 1 a 9, da esquerda para a direita e de cima para baixo. Quem joga é 1 (xis) ou 2 (bola); casa vazia é 0.
local rules = {}

rules.lines = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}, {1, 4, 7}, {2, 5, 8}, {3, 6, 9}, {1, 5, 9}, {3, 5, 7}}

-- Uma partida nova. `first` é quem começa; sem ele, o xis.
function rules.new_game(first)
  return {cells = {0, 0, 0, 0, 0, 0, 0, 0, 0}, turn = first or 1, moves = {}}
end

local function copy(list)
  return table.move(list, 1, #list, 1, {})
end

-- Como a partida acabou: nil enquanto ela segue; {winner = 1 ou 2, line = as três casas}; ou {winner = 0} na velha.
-- Quem fecha duas linhas no mesmo lance ganha uma vez só, e vem a primeira delas.
function rules.result(game)
  local cells = game.cells
  for _, line in ipairs(rules.lines) do
    local mark = cells[line[1]]
    if mark ~= 0 and mark == cells[line[2]] and mark == cells[line[3]] then
      return {winner = mark, line = copy(line)}
    end
  end
  return #game.moves == 9 and {winner = 0} or nil
end

-- As casas em que se pode jogar, em ordem. Partida acabada não tem nenhuma.
function rules.legal_moves(game)
  local moves = {}
  if rules.result(game) then return moves end
  for cell = 1, 9 do
    if game.cells[cell] == 0 then moves[#moves + 1] = cell end
  end
  return moves
end

-- Joga na casa `cell`. Lance que não pode devolve nil e o motivo.
function rules.play(game, cell)
  if rules.result(game) then return nil, "a partida já acabou" end
  if not game.cells[cell] then return nil, "essa casa não existe" end
  if game.cells[cell] ~= 0 then return nil, "essa casa já está ocupada" end
  local after = {cells = copy(game.cells), turn = 3 - game.turn, moves = copy(game.moves)}
  after.cells[cell] = game.turn
  after.moves[#after.moves + 1] = cell
  return after
end

-- Desfaz o último lance. Sem lance para desfazer, devolve nil e o motivo.
function rules.undo(game)
  if #game.moves == 0 then return nil, "não há lance para desfazer" end
  local before = {cells = copy(game.cells), turn = 3 - game.turn, moves = copy(game.moves)}
  before.cells[table.remove(before.moves)] = 0
  return before
end

-- O placar: vitórias de cada um, velhas, e quem começa a próxima partida.
function rules.new_score()
  return {wins = {0, 0}, draws = 0, first = 1}
end

-- Soma uma partida acabada. Quem começa se alterna, ganhe quem ganhar.
function rules.add_result(score, game)
  local result = rules.result(game)
  if not result then return nil, "a partida ainda não acabou" end
  local after = {wins = copy(score.wins), draws = score.draws, first = 3 - score.first}
  if result.winner == 0 then
    after.draws = after.draws + 1
  else
    after.wins[result.winner] = after.wins[result.winner] + 1
  end
  return after
end

return rules
