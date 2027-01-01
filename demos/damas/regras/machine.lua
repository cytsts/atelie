-- SPDX-License-Identifier: MIT
-- A máquina que joga damas: olha os lances à frente até gastar as contas que recebeu. Não usa relógio, e o sorteio sai da semente dela, que
-- vem à parte e volta com o lance: por isso a mesma partida se repete em qualquer aparelho, também depois de gravada.
--
-- O arquivo devolve uma função que recebe as regras, de rules.lua, e devolve a máquina.
return function(draughts)
  local machine = {LEVELS = {40, 400, 4000}}                -- contas por lance: uma conta é listar os lances de uma posição
  machine.SLICE = 400                                       -- quantas dessas contas fazer por passo do jogo, com `thinking`: cabe no teto do script
  local generate, make, unmake = draughts.generate, draughts.make, draughts.unmake
  local WIN = 100000

  -- Quanto o tabuleiro vale para as brancas. A pedra vale mais perto de virar dama, e a da primeira fileira segura as damas do outro.
  local function value(board)
    local sum = 0
    for at = 1, 32 do
      local piece = board[at]
      if piece == 1 then sum = sum + 100 + (at < 5 and 8 or 2 * ((at - 1) // 4))
      elseif piece == -1 then sum = sum - 100 - (at > 28 and 8 or 2 * ((32 - at) // 4))
      elseif piece ~= 0 then sum = sum + 150 * piece end
    end
    return sum
  end

  -- Quanto vale a posição para quem joga. `work` leva as contas que restam; quando acabam, `over` avisa, e o valor que volta não serve.
  local function search(board, side, depth, low, high, ply, work)
    if work.left <= 0 then work.over = true; return 0 end
    work.left = work.left - 1
    if work.pause then
      work.slice = work.slice - 1
      if work.slice <= 0 then work.slice = coroutine.yield() end
    end
    local moves = generate(board, side)
    if #moves == 0 then return ply - WIN end
    if depth <= 0 and moves.most == 0 then return side * value(board) end  -- no meio de uma troca não se para: a conta sairia errada
    for _, move in ipairs(moves) do
      local piece, out = make(board, move)
      local score = -search(board, -side, depth - 1, -high, -low, ply + 1, work)
      unmake(board, move, piece, out)
      if work.over then return 0 end
      if score > low then low = score end
      if low >= high then break end
    end
    return low
  end

  -- Devolve o lance, ou nil se não há nenhum, e a semente seguinte.
  local function think(board, side, work, seed)
    local moves = generate(board, side)
    for i = #moves, 2, -1 do                                -- entre lances que valem o mesmo, o sorteio escolhe
      local other
      other, seed = draughts.draw(seed, i)
      moves[i], moves[other] = moves[other], moves[i]
    end
    if #moves < 2 then return moves[1], seed end
    for depth = 1, 64 do
      local low, best = -math.huge, 1
      for i, move in ipairs(moves) do
        local piece, out = make(board, move)
        local score = -search(board, -side, depth - 1, -math.huge, -low, 1, work)
        unmake(board, move, piece, out)
        if work.over then break end
        if score > low then low, best = score, i end
      end
      table.insert(moves, 1, table.remove(moves, best))     -- o melhor até aqui vai na frente: se as contas acabarem, é ele
      if work.over or low > WIN // 2 or low < -WIN // 2 then break end
    end
    return moves[1], seed
  end

  local function copy(board) return table.move(board, 1, 32, 1, {}) end

  -- O lance da máquina, ou nil se não há lance, e a semente seguinte dela, que quem chama guarda em game.machine_seed. `counts` é quantas
  -- contas ela pode fazer.
  function machine.choose(game, counts, seed) return think(copy(game.board), game.turn, {left = counts}, seed) end

  -- O mesmo lance, pensado aos poucos para a tela não parar. Devolve uma função: cada chamada, com quantas contas fazer agora, devolve o lance
  -- e a semente seguinte quando estão prontos, e nada enquanto falta. A partida não muda enquanto isso: gravada no meio da conta, ela ainda tem
  -- a semente de antes, e quem a abre pensa de novo e chega ao mesmo lance.
  function machine.thinking(game, counts, seed)
    local board, side = copy(game.board), game.turn
    local routine = coroutine.create(function(slice) return think(board, side, {left = counts, pause = true, slice = slice}, seed) end)
    return function(slice)
      local good, move, after = coroutine.resume(routine, slice)
      if not good then error(move, 0) end
      return move, after
    end
  end

  return machine
end
