-- SPDX-License-Identifier: MIT
-- As regras do dominó de quatro jogadores: dar as pedras, jogar, passar, bater, trancar e contar os pontos.
-- Não conhece tela, som, arquivo nem hora.
--
-- O sorteio é todo por semente, e as sementes ficam na partida: state.seed é a das pedras, e state.machine_seed, a da máquina. Por isso a
-- partida gravada no meio continua como continuaria. As duas primeiras vêm de fora, e uma não sai da outra: quem soubesse a das pedras saberia
-- a mão de todos.
--
-- A pedra é um número de dois algarismos: 63 é a de seis e três, sempre com o lado maior na frente. Na mesa (line), os algarismos
-- seguem o desenho: 36 é a mesma pedra, com o três à esquerda. Assim o estado é só número, texto, sim ou não e lista, e se grava.
local rules = {PLAYERS = 4, HAND = 7, TARGET = 6, POINTS = {simple = 1, double = 2, both = 3, cross = 4, blocked = 1, tie = 0}}

-- A semente tem 52 bits porque o Ateliê grava número como double: com 64, os últimos se perderiam ao gravar.
local SEED_MASK = (1 << 52) - 1

local function left(tile) return tile // 10 end
local function right(tile) return tile % 10 end
local function flip(tile) return right(tile) * 10 + left(tile) end

local function copy(value)
  if type(value) ~= "table" then return value end
  local made = {}
  for key, inside in pairs(value) do made[key] = copy(inside) end
  return made
end

-- O sorteio: um inteiro de 1 a n, e a semente seguinte. Só conta com inteiros, e com a mesma semente responde sempre igual.
function rules.draw(seed, n)
  seed = seed + 0x9E3779B97F4A7C15 & SEED_MASK
  local mixed = (seed ~ seed >> 30) * 0xBF58476D1CE4E5B9
  mixed = (mixed ~ mixed >> 27) * 0x94D049BB133111EB
  return ((mixed ~ mixed >> 31) >> 1) % n + 1, seed
end

function rules.pips(tile) return left(tile) + right(tile) end
function rules.is_double(tile) return left(tile) == right(tile) end
function rules.has(tile, number) return left(tile) == number or right(tile) == number end
function rules.next_player(player) return player % rules.PLAYERS + 1 end

-- O lado que ganha os pontos: em dupla, os jogadores 1 e 3 contra 2 e 4; sozinho, cada um é um lado.
function rules.side_of(mode, player) return mode == "pairs" and (player - 1) % 2 + 1 or player end

-- As 28 pedras, sempre na mesma ordem.
function rules.tiles()
  local all = {}
  for high = 0, 6 do
    for low = 0, high do all[#all + 1] = high * 10 + low end
  end
  return all
end

-- Os números das duas pontas da mesa, ou nada quando ela está vazia.
function rules.ends(line)
  if #line > 0 then return left(line[1]), right(line[#line]) end
end

function rules.hand_pips(hand)
  local sum = 0
  for _, tile in ipairs(hand) do sum = sum + rules.pips(tile) end
  return sum
end

local function deal(state)
  local all, j = rules.tiles(), nil
  for i = #all, 2, -1 do
    j, state.seed = rules.draw(state.seed, i)
    all[i], all[j] = all[j], all[i]
  end
  state.hands, state.passed = {}, {}
  for player = 1, rules.PLAYERS do
    state.hands[player] = table.move(all, (player - 1) * rules.HAND + 1, player * rules.HAND, 1, {})
    state.passed[player] = {}
  end
  state.line, state.passes, state.result, state.phase = {}, 0, nil, "playing"
end

-- Uma partida nova. mode é "pairs" ou "single"; target, os pontos que ganham a partida. As duas sementes são inteiros sorteados fora
-- daqui, um de cada vez; só contam os 52 bits de baixo.
function rules.new(mode, seed, machine_seed, target)
  assert(mode == "pairs" or mode == "single", "o modo é pairs ou single")
  assert(math.type(seed) == "integer" and math.type(machine_seed) == "integer", "as sementes são dois inteiros")
  seed, machine_seed = seed & SEED_MASK, machine_seed & SEED_MASK
  assert(seed ~= machine_seed, "a semente da máquina não pode ser a das pedras")
  local state = {
    mode = mode, target = target or rules.TARGET, round = 1, score = mode == "pairs" and {0, 0} or {0, 0, 0, 0},
    seed = seed, machine_seed = machine_seed,
  }
  deal(state)
  for player, hand in ipairs(state.hands) do
    for _, tile in ipairs(hand) do
      if tile == 66 then state.starter = player end
    end
  end
  state.turn = state.starter
  return state
end

-- A rodada seguinte: sai quem ganhou a anterior; no empate, quem já tinha saído.
function rules.next_round(state)
  if state.phase ~= "round_over" then return false, "a rodada não acabou, ou a partida já tem dono" end
  state.starter = state.result.player or state.starter
  state.round = state.round + 1
  deal(state)
  state.turn = state.starter
  return true
end

-- As jogadas que a regra aceita para quem está na vez. Serve ao estado e à visão: as duas têm line e round, e a mão vem à parte.
function rules.moves(hand, line, round)
  local found = {}
  if #line == 0 then                                        -- na primeira rodada quem sai joga o duplo seis
    for _, tile in ipairs(hand) do
      if round > 1 or tile == 66 then found[#found + 1] = {tile = tile, side = "right"} end
    end
    return found
  end
  local first, last = rules.ends(line)
  for _, tile in ipairs(hand) do
    if rules.has(tile, first) then found[#found + 1] = {tile = tile, side = "left"} end
    if rules.has(tile, last) then found[#found + 1] = {tile = tile, side = "right"} end
  end
  if #found == 0 then found[1] = {pass = true} end
  return found
end

-- Que batida é esta, com a mesa de antes da última pedra.
function rules.kind_of(tile, line)
  local first, last = rules.ends(line)
  local fits_both = rules.has(tile, first) and rules.has(tile, last)
  if rules.is_double(tile) then return fits_both and "cross" or "double" end
  return fits_both and "both" or "simple"
end

-- Jogo trancado: ganha o lado com menos pontos na mão. Devolve quem sai na próxima, ou nada se empatou.
local function lowest(state)
  local sums, best, tied = {}, nil, false
  for player, hand in ipairs(state.hands) do
    local side = rules.side_of(state.mode, player)
    sums[side] = (sums[side] or 0) + rules.hand_pips(hand)
  end
  for side, sum in ipairs(sums) do
    if not best or sum < sums[best] then best, tied = side, false elseif sum == sums[best] then tied = true end
  end
  if tied then return nil end
  local chosen, player = nil, state.turn                    -- na dupla, o de mão mais leve; iguais, o primeiro na ordem da vez
  for _ = 1, rules.PLAYERS do
    if rules.side_of(state.mode, player) == best and (not chosen or rules.hand_pips(state.hands[player]) < rules.hand_pips(state.hands[chosen])) then chosen = player end
    player = rules.next_player(player)
  end
  return chosen
end

local function finish(state, kind, player)
  local result = {kind = kind, player = player, points = rules.POINTS[kind], pips = {}}
  for one, hand in ipairs(state.hands) do result.pips[one] = rules.hand_pips(hand) end
  state.result, state.phase = result, "round_over"
  if not player then return end
  local side = rules.side_of(state.mode, player)
  result.side = side
  state.score[side] = state.score[side] + result.points
  if state.score[side] >= state.target then state.phase, state.winner = "match_over", side end
end

local function note_pass(state, player)
  local first, last = rules.ends(state.line)
  for _, number in ipairs(first == last and {first} or {first, last}) do
    local known = false
    for _, one in ipairs(state.passed[player]) do known = known or one == number end
    if not known then table.insert(state.passed[player], number) end
  end
end

-- Faz a jogada de quem está na vez: {tile = 63, side = "left" ou "right"} ou {pass = true}. Recusada, devolve false e o porquê, e nada muda.
function rules.play(state, move)
  if state.phase ~= "playing" then return false, "a rodada acabou" end
  if type(move) ~= "table" then return false, "a jogada é uma tabela, com a pedra e o lado, ou com o passe" end
  local player, allowed = state.turn, nil
  local hand, line = state.hands[player], state.line
  for _, one in ipairs(rules.moves(hand, line, state.round)) do
    if one.tile == move.tile and one.side == move.side and one.pass == move.pass then allowed = one end
  end
  if not allowed then return false, move.pass and "só passa quem não tem pedra que sirva" or "essa pedra não serve aí" end
  move = allowed                                            -- daqui em diante vale a jogada das regras, e não a tabela que veio de fora
  state.turn = rules.next_player(player)
  if move.pass then
    note_pass(state, player)
    state.passes = state.passes + 1
    if state.passes == rules.PLAYERS then
      local winner = lowest(state)
      finish(state, winner and "blocked" or "tie", winner)
    end
    return true
  end
  for i, tile in ipairs(hand) do
    if tile == move.tile then table.remove(hand, i) break end
  end
  local kind = #hand == 0 and rules.kind_of(move.tile, line)
  local first, last = rules.ends(line)
  if move.side == "left" then
    table.insert(line, 1, right(move.tile) == first and move.tile or flip(move.tile))
  else
    line[#line + 1] = (not last or left(move.tile) == last) and move.tile or flip(move.tile)
  end
  state.passes = 0
  if kind then finish(state, kind, player) end
  return true
end

-- O que um jogador vê: a mão dele, a mesa, quantas pedras cada um tem e em que números cada um passou. É cópia, e não
-- vão a mão dos outros nem as sementes.
function rules.view(state, player)
  local counts = {}
  for one, hand in ipairs(state.hands) do counts[one] = #hand end
  return {
    player = player, mode = state.mode, target = state.target, round = state.round, turn = state.turn, starter = state.starter, passes = state.passes,
    hand = copy(state.hands[player]), line = copy(state.line), counts = counts, passed = copy(state.passed), score = copy(state.score),
  }
end

return rules
