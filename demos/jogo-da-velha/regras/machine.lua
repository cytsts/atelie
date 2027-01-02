-- SPDX-License-Identifier: MIT
-- A máquina que joga. Ela pensa por número de contas, e não por tempo: o mesmo limite dá o mesmo lance em qualquer aparelho.
-- Uma conta é uma posição olhada.
local rules = incluir("regras/rules.lua")
local machine = {}

-- Quantas contas cada nível faz por lance. O fácil só vê que pode fechar a linha; o médio vê também o que o outro vai fechar; no difícil
-- cabem todas as posições a partir do tabuleiro vazio, e por isso ele não perde.
machine.levels = {easy = 9, medium = 81, hard = 6045}

-- Dentro da busca cada lado é um número de 9 bits, um por casa: copiar a mesa a cada conta custaria caro demais num script.
local wins = {}                                             -- wins[bits]: esses bits têm uma linha fechada?
for bits = 0, 511 do
  wins[bits] = false
  for _, line in ipairs(rules.lines) do
    local mask = 1 << line[1] - 1 | 1 << line[2] - 1 | 1 << line[3] - 1
    if bits & mask == mask then wins[bits] = true end
  end
end

-- Até quantos lances à frente dá para olhar, com `free` casas vazias, sem passar de `budget` contas.
-- Em cada profundidade cabem, no máximo, as vazias divididas entre as de um, as do outro e as que sobram.
local function depth_for(free, budget)
  local positions, total = 1, 0
  for depth = 1, free do
    positions = positions * (free - depth + 1) // ((depth + 1) // 2)
    total = total + positions
    if total > budget then return depth - 1 end
  end
  return free
end

-- Olha os lances possíveis e devolve a lista dos melhores, todos de igual valor, e quantas contas fez.
-- Ganhar cedo vale mais que ganhar tarde, e perder tarde vale mais que perder cedo.
function machine.best_moves(game, budget)
  local moves = rules.legal_moves(game)
  local depth = depth_for(#moves, budget)
  if depth == 0 then return moves, 0 end                    -- sem conta nenhuma, todo lance é igual
  local side = {0, 0}
  for cell = 1, 9 do
    local mark = game.cells[cell]
    if mark ~= 0 then side[mark] = side[mark] | 1 << cell - 1 end
  end
  local seen, count = {}, 0

  -- Quanto vale, para quem acabou de jogar e tem `mine`, a posição em que o outro, com `yours`, joga agora.
  local function value(mine, yours, left)
    local key = mine << 9 | yours
    local known = seen[key]
    if known then return known end
    count = count + 1
    local worth = 0
    if wins[mine] then
      worth = 10 + left
    elseif left > 0 then
      local best = -100
      local taken = mine | yours
      for cell = 0, 8 do
        local bit = 1 << cell
        if taken & bit == 0 then
          local reply = value(yours | bit, mine, left - 1)
          if reply > best then best = reply end
        end
      end
      worth = -best
    end
    seen[key] = worth
    return worth
  end

  local best, list = -100, {}
  local mine, yours = side[game.turn], side[3 - game.turn]
  for _, cell in ipairs(moves) do
    local worth = value(mine | 1 << cell - 1, yours, depth - 1)
    if worth > best then best, list = worth, {} end
    if worth == best then list[#list + 1] = cell end
  end
  return list, count
end

-- O lance da máquina, ou nil se a partida acabou. `draw(n)` é o sorteio, que vem de fora: devolve um inteiro de 1 a n.
function machine.choose(game, budget, draw)
  local list = machine.best_moves(game, budget)
  return list[#list > 1 and draw(#list) or 1]
end

return machine
