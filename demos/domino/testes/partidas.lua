-- SPDX-License-Identifier: MIT
-- Mil partidas inteiras: cada pedra uma vez só, a mesa encaixada e os pontos refeitos a partir das mãos, sem usar a conta das regras.
local help = dofile("demos/domino/testes/apoio.lua")
local rules, same = help.rules, help.same

local POINTS = {simple = 1, double = 2, both = 3, cross = 4}

local function check_tiles(state)
  local seen, count = {}, 0
  local function see(tile)
    local high, low = math.max(tile // 10, tile % 10), math.min(tile // 10, tile % 10)
    local id = high * 10 + low
    assert(low >= 0 and high <= 6, "pedra que não existe: " .. tile)
    assert(not seen[id], "pedra repetida: " .. id)
    seen[id], count = true, count + 1
  end
  for _, hand in ipairs(state.hands) do for _, tile in ipairs(hand) do see(tile) end end
  for i, tile in ipairs(state.line) do
    see(tile)
    assert(i == 1 or state.line[i - 1] % 10 == tile // 10, "mesa desencaixada")
  end
  same(count, 28, "pedra sumida")
end

-- O que a rodada devia dar, só pelas mãos que sobraram, pela mesa de antes e pela última pedra.
local function expected(state, before, move)
  local sums, empty = {}, nil
  for player, hand in ipairs(state.hands) do
    sums[player] = 0
    for _, tile in ipairs(hand) do sums[player] = sums[player] + tile // 10 + tile % 10 end
    if #hand == 0 then empty = player end
  end
  if empty then
    local first, last, high, low = before.line[1] // 10, before.line[#before.line] % 10, move.tile // 10, move.tile % 10
    local both = (high == first or low == first) and (high == last or low == last)
    return sums, state.mode == "pairs" and 2 - empty % 2 or empty, POINTS[both and (high == low and "cross" or "both") or high == low and "double" or "simple"]
  end
  for _, hand in ipairs(state.hands) do
    for _, tile in ipairs(hand) do
      for _, number in ipairs{state.line[1] // 10, state.line[#state.line] % 10} do
        assert(tile // 10 ~= number and tile % 10 ~= number, "trancou com pedra que servia: " .. tile)
      end
    end
  end
  local sides = state.mode == "pairs" and {sums[1] + sums[3], sums[2] + sums[4]} or sums
  local least, owners = math.min(table.unpack(sides)), {}
  for side, sum in ipairs(sides) do if sum == least then owners[#owners + 1] = side end end
  return sums, #owners == 1 and owners[1] or nil, #owners == 1 and 1 or 0
end

local kinds, rounds = {}, 0
for seed = 1, 1000 do
  local mode, levels = seed % 2 == 0 and "pairs" or "single", seed % 4 < 2 and {1, 1, 1, 1} or {2, 1, 2, 1}
  local function before(state) return {line = table.move(state.line, 1, #state.line, 1, {}), score = table.move(state.score, 1, #state.score, 1, {})} end
  local state = help.match(mode, levels, seed, before, function(state, move, kept)
    check_tiles(state)
    if state.phase == "playing" then same(state.score, kept.score, "ponto no meio da rodada") return end
    local sums, side, points = expected(state, kept, move)
    same(state.result.pips, sums, "a soma não é a das mãos")
    same({state.result.side or "ninguém", state.result.points}, {side or "ninguém", points}, "ponto errado")
    if side then kept.score[side] = kept.score[side] + points end
    same(state.score, kept.score, "placar errado")
    kinds[state.result.kind], rounds = (kinds[state.result.kind] or 0) + 1, rounds + 1
  end)
  for side, score in ipairs(state.score) do assert((score >= 6) == (side == state.winner), "só quem ganhou chega a seis") end
end
for kind in pairs(rules.POINTS) do assert((kinds[kind] or 0) > 20, "quase não apareceu: " .. kind) end
print("  1000 partidas, " .. rounds .. " rodadas: " .. help.text(kinds))

-- Gravar, abrir e jogar até o fim da partida dá no mesmo que não parar, nos três níveis. Grava-se no meio da primeira rodada e no fim dela:
-- dali em diante ainda há pedras para dar e jogadas para sortear.
for level = 1, 3 do
  local levels, compared = {level, level, level, level}, 0
  for seed = 1, level == 3 and 6 or 40 do
    local middle, over
    local ended = help.match(seed % 2 == 0 and "pairs" or "single", levels, seed, nil, function(state)
      if #state.line == 5 then middle = middle or help.text(state) end
      if state.phase == "round_over" then over = over or help.text(state) end
    end)
    for _, saved in ipairs{middle, over} do
      local state = load("return " .. saved)()
      same(help.finish(state, levels), ended, "nível " .. level .. ", semente " .. seed .. ": a partida gravada tomou outro rumo")
      compared = compared + 1
    end
  end
  print("  gravar e abrir no nível " .. level .. ": " .. compared .. " partidas até o fim")
  assert(compared >= 12)
end
