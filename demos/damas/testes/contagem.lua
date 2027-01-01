-- SPDX-License-Identifier: MIT
-- A contagem de sequências de lances das damas, contra a publicada, e os lances comparados com os de um segundo gerador em partidas sorteadas.
local draughts = incluir("regras/rules.lua")
local checker = incluir("testes/apoio/conferidor.lua")

-- Publicada por Rein Halbersma em ludi-dctl, test/src/perft/initial/board_08x08.cpp, caso Brazilian, sem repetir o lance que toma as mesmas
-- pedras por outro caminho. Ele a tirou de uma conversa do fórum shashki.com em que vários autores compararam os seus geradores.
local PUBLISHED = {7, 49, 302, 1469, 7473, 37628, 187302, 907830}

local function count(board, side, depth)
  local moves = draughts.generate(board, side)
  if depth == 1 then return #moves end
  if depth == 3 then coroutine.yield() end
  local sum = 0
  for _, move in ipairs(moves) do
    local piece, out = draughts.make(board, move)
    sum = sum + count(board, -side, depth - 1)
    draughts.unmake(board, move, piece, out)
  end
  return sum
end

teste("a contagem de sequências é igual à publicada, até a profundidade 8", function()
  for depth, wanted in ipairs(PUBLISHED) do
    local got = count(draughts.new().board, 1, depth)
    if got ~= wanted then error("profundidade " .. depth .. ": " .. got .. " sequências, e a publicada é " .. wanted, 0) end
  end
  dizer("contagem: igual à publicada até a profundidade " .. #PUBLISHED .. ", com " .. PUBLISHED[#PUBLISHED] .. " sequências")
end)

-- A do começo quase não passa por dama. Aqui metade das partidas sai de um tabuleiro com damas espalhadas.
local function scattered()
  local places = {W = {}, B = {}}
  local free = {}
  for at = 1, 32 do free[at] = at end
  for _, side in ipairs{"W", "B"} do
    for i = 1, math.random(2, 7) do
      local at = table.remove(free, math.random(#free))
      local row = (at - 1) // 4
      local king = math.random(3) == 1 or row == (side == "W" and 7 or 0)
      places[side][i] = (king and "K" or "") .. string.char(97 + 2 * ((at - 1) % 4) + row % 2) .. row + 1
    end
  end
  return "W:W" .. table.concat(places.W, ",") .. ":B" .. table.concat(places.B, ",")
end

local function text(move)
  local function name(at) return string.char(97 + 2 * ((at - 1) % 4) + (at - 1) // 4 % 2) .. (at - 1) // 4 + 1 end
  local gone = {}
  for i, at in ipairs(move.taken or {}) do gone[i] = name(at) end
  table.sort(gone)
  return name(move.from) .. " " .. name(move.to) .. " " .. table.concat(gone, " ")
end

teste("dois geradores dão os mesmos lances em quatrocentas partidas sorteadas", function()
  local positions, captures, most, crowned = 0, 0, 0, 0
  for round = 1, 400 do
    local start = round % 2 == 0 and scattered() or nil
    local game = assert(draughts.new(start))
    local grid = checker.grid(game.board)
    while true do
      coroutine.yield()
      local ours, theirs, after = {}, {}, {}
      local list = draughts.moves(game)
      for i, move in ipairs(list) do ours[i] = text(move) end
      for _, move in ipairs(checker.moves(grid, game.turn == 1 and "w" or "b")) do
        if not after[move.text] then theirs[#theirs + 1] = move.text end
        after[move.text] = move.grid
      end
      table.sort(ours)
      table.sort(theirs)
      if table.concat(ours, ", ") ~= table.concat(theirs, ", ") then
        error("partida " .. round .. ", lance " .. #game.log .. ", vez de " .. game.turn .. ", a partir de " .. tostring(start) .. "\n" .. table.concat(draughts.record(game), " ") .. "\nas regras: " .. table.concat(ours, ", ") .. "\no outro: " .. table.concat(theirs, ", "), 0)
      end
      positions = positions + 1
      if list.most > 0 then captures, most = captures + 1, math.max(most, list.most) end
      if draughts.outcome(game) then break end
      local move = list[math.random(#list)]
      draughts.play(game, move)
      grid = after[text(move)]
      if math.abs(game.board[move.to]) ~= math.abs(game.log[#game.log].piece) then crowned = crowned + 1 end
      local other = checker.grid(game.board)
      for row = 1, 8 do if table.concat(other[row]) ~= table.concat(grid[row]) then error("o tabuleiro depois de " .. text(move) .. " não é o mesmo", 0) end end
    end
  end
  if positions < 10000 or captures < 2000 or most < 4 or crowned < 200 then error("as partidas sorteadas passaram por pouca coisa", 0) end
  dizer("dois geradores: iguais em " .. positions .. " posições, " .. captures .. " com tomada, a maior de " .. most .. " peças, e " .. crowned .. " damas feitas")
end)
