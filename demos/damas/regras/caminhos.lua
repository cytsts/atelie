-- SPDX-License-Identifier: MIT
-- O que a tela precisa saber além da regra: por onde passa uma tomada, parada por parada, e por que um lance não vale. Só conta: não conhece tela.
--
-- As regras juntam num lance só as voltas que tomam as mesmas pedras e param na mesma casa, e `path` traz uma delas. A pessoa pode querer a outra: aqui saem todas.
-- As casas são os números de regras/rules.lua, de 1 a 32, e o tabuleiro é o da partida.
local ways = {}

local function place(at) return (at - 1) % 4 * 2 + (at - 1) // 4 % 2, (at - 1) // 4 end  -- coluna e fileira, de 0 a 7
function ways.name(at) local column, row = place(at) return string.char(97 + column) .. row + 1 end
function ways.number(name)                                  -- "c3" é 10; casa clara não tem número
  local column, row = name:byte(1) - 97, name:byte(2) - 49
  return (column + row) % 2 == 0 and row * 4 + column // 2 + 1 or nil
end

-- As casas com peça entre duas da mesma diagonal, e a distância; nada, se não estão na mesma.
function ways.between(board, from, to)
  local x, y = place(from)
  local tx, ty = place(to)
  local far = math.abs(tx - x)
  if far == 0 or far ~= math.abs(ty - y) then return nil end
  local found, dx, dy = {}, (tx - x) // far, (ty - y) // far
  for step = 1, far - 1 do
    local at = (y + dy * step) * 4 + (x + dx * step) // 2 + 1
    if board[at] ~= 0 then found[#found + 1] = at end
  end
  return found, far
end

-- Todas as voltas de uma tomada: cada uma, a lista das casas onde a peça para.
function ways.all(board, move)
  if not move.taken then return {{move.to}} end
  local found, left, path = {}, {}, {}
  for _, at in ipairs(move.taken) do left[at] = true end
  local piece = board[move.from]
  local king = piece == 2 or piece == -2
  board[move.from] = 0                                      -- a casa de onde se sai fica livre para a volta
  local function follow(at)
    if #path == #move.taken then
      if at == move.to then found[#found + 1] = table.move(path, 1, #path, 1, {}) end
      return
    end
    for to = 1, 32 do
      local middle, far = nil, nil
      if board[to] == 0 then middle, far = ways.between(board, at, to) end
      if middle and #middle == 1 and left[middle[1]] and (king or far == 2) then
        left[middle[1]], path[#path + 1] = nil, to          -- a tomada continua no tabuleiro até o fim: ninguém passa por ela de novo
        follow(to)
        left[middle[1]], path[#path] = true, nil
      end
    end
  end
  follow(move.from)
  board[move.from] = piece
  return found
end

-- A peça que está em `from` pode parar em `to` tomando, de uma vez ou pulando em série? Sem `to`, pode tomar alguma?
local function jumps(board, side, piece, from, to)
  local taken = {}
  board[from] = 0                                           -- a casa de onde se sai fica livre para a volta
  local function follow(at)
    local x, y = place(at)
    for turn = 0, 3 do
      local dx, dy = turn % 2 * 2 - 1, turn // 2 * 2 - 1
      local over
      for step = 1, piece == 2 and 7 or 2 do
        local column, row = x + dx * step, y + dy * step
        if column < 0 or column > 7 or row < 0 or row > 7 then break end
        local here = row * 4 + column // 2 + 1
        if board[here] ~= 0 then
          if over or taken[here] or board[here] * side > 0 then break end
          over = here
        elseif over then
          if not to or here == to then return true end
          taken[over] = true
          local found = follow(here)
          taken[over] = nil
          if found then return true end
        end
      end
    end
    return false
  end
  local found = follow(from)
  board[from] = piece * side
  return found
end

local function walks(board, side, piece, from, to)
  if board[to] ~= 0 then return false end
  local middle, far = ways.between(board, from, to)
  return middle and #middle == 0 and (piece == 2 or far == 1 and (to > from) == (side == 1))
end

-- Por que não se joga de `from` para `to`, ou, sem `to`, com a peça de `from`; `moves` são os lances que valem, e `from`, uma peça de quem joga.
--   must    tomar é obrigatório, e isto não toma
--   most    isto toma, mas há um lance que toma mais; o segundo valor diz quantas ele toma
--   stuck   a peça não tem para onde ir
--   far     ela não chega lá
function ways.why(board, side, moves, from, to)
  local most = moves[1] and moves[1].taken and #moves[1].taken or 0
  local piece = board[from] * side
  local could, took = false, most > 0 and jumps(board, side, piece, from, to)
  for at = to or 1, to or 32 do could = could or walks(board, side, piece, from, at) end
  if most > 0 and took then return "most", most end
  if most > 0 and (could or not to) then return "must", most end
  return to and "far" or "stuck", most
end

return ways
