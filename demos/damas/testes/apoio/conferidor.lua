-- SPDX-License-Identifier: MIT
-- Um segundo gerador de lances das damas brasileiras, lento e simples, só para conferir o primeiro. Não usa nada dele: o tabuleiro é de 8 por
-- 8, cada tomada copia o tabuleiro, e a lei da maioria é aplicada só no fim. Devolve os lances em texto, com as repetições de caminho.
local checker = {}

-- O tabuleiro: grade[fileira][coluna], de 1 a 8, com "." na casa vazia, "w" e "b" nas pedras, "W" e "B" nas damas.
function checker.grid(board)
  local grid = {}
  for row = 1, 8 do
    grid[row] = {}
    for column = 1, 8 do grid[row][column] = "." end
  end
  local letters = {[0] = ".", [1] = "w", [2] = "W", [-1] = "b", [-2] = "B"}
  local at = 0
  for row = 1, 8 do
    for column = row % 2 == 1 and 1 or 2, 8, 2 do
      at = at + 1
      grid[row][column] = letters[board[at]]
    end
  end
  return grid
end

local function copy(grid)
  local new = {}
  for row = 1, 8 do new[row] = {table.unpack(grid[row])} end
  return new
end
local function look(grid, row, column) return grid[row] and grid[row][column] end  -- nada fora do tabuleiro
local function name(row, column) return ("abcdefgh"):sub(column, column) .. row end

-- As tomadas de uma peça que está fora do tabuleiro, na mão de quem joga. A tomada vira "x", que não é vazia nem é de ninguém.
local function captures(grid, piece, row, column, enemy, start, taken, list)
  for _, up in ipairs{1, -1} do
    for _, right in ipairs{1, -1} do
      local r, c = row + up, column + right
      if piece:upper() == piece then while look(grid, r, c) == "." do r, c = r + up, c + right end end
      local victim = look(grid, r, c)
      if victim and victim:lower() == enemy then
        local after = copy(grid)
        after[r][c] = "x"
        local all = {table.unpack(taken)}
        all[#all + 1] = {r, c}
        local to_row, to_column = r + up, c + right
        while look(grid, to_row, to_column) == "." do
          list[#list + 1] = {start = start, row = to_row, column = to_column, taken = all}
          captures(after, piece, to_row, to_column, enemy, start, all, list)
          if piece:upper() ~= piece then break end
          to_row, to_column = to_row + up, to_column + right
        end
      end
    end
  end
end

-- Cada lance: {text, grid}. O texto é origem, destino e as tomadas em ordem: dois caminhos com o mesmo texto são o mesmo lance.
function checker.moves(grid, side)
  local enemy, list, quiet = side == "w" and "b" or "w", {}, {}
  for row = 1, 8 do
    for column = 1, 8 do
      local piece = grid[row][column]
      if piece:lower() == side then
        local without = copy(grid)
        without[row][column] = "."
        captures(without, piece, row, column, enemy, {row, column}, {}, list)
        for _, up in ipairs{1, -1} do
          for _, right in ipairs{1, -1} do
            local r, c = row + up, column + right
            if piece:upper() == piece then
              while look(grid, r, c) == "." do
                quiet[#quiet + 1] = {start = {row, column}, row = r, column = c, taken = {}}
                r, c = r + up, c + right
              end
            elseif up == (side == "w" and 1 or -1) and look(grid, r, c) == "." then
              quiet[#quiet + 1] = {start = {row, column}, row = r, column = c, taken = {}}
            end
          end
        end
      end
    end
  end
  local most = 0
  for _, one in ipairs(list) do most = math.max(most, #one.taken) end
  local done = {}
  for _, one in ipairs(most > 0 and list or quiet) do
    if #one.taken == most then
      local after, gone = copy(grid), {}
      local piece = grid[one.start[1]][one.start[2]]
      after[one.start[1]][one.start[2]] = "."
      for i, at in ipairs(one.taken) do after[at[1]][at[2]], gone[i] = ".", name(at[1], at[2]) end
      table.sort(gone)
      after[one.row][one.column] = one.row == (side == "w" and 8 or 1) and piece:upper() or piece
      done[#done + 1] = {text = name(one.start[1], one.start[2]) .. " " .. name(one.row, one.column) .. " " .. table.concat(gone, " "), grid = after}
    end
  end
  return done
end

-- Quantas sequências de lances há até a profundidade, contando cada caminho de tomada como um lance.
function checker.count(grid, side, depth)
  local moves = checker.moves(grid, side)
  if depth == 1 then return #moves end
  if depth == 2 then coroutine.yield() end                  -- o teto de instruções é por chamada, e a conta é comprida
  local sum = 0
  for _, move in ipairs(moves) do sum = sum + checker.count(move.grid, side == "w" and "b" or "w", depth - 1) end
  return sum
end

return checker
