-- SPDX-License-Identifier: MIT
-- As regras do dominó, de quatro jogadores ou de dois: dar as pedras, jogar, comprar, passar, bater, trancar e contar os pontos.
-- Não conhece tela, som, arquivo nem hora.
--
-- O sorteio é todo por semente, e as sementes ficam na partida: state.seed é a das pedras, e state.machine_seed, a da máquina. Por isso a
-- partida gravada no meio continua como continuaria. As duas primeiras vêm de fora, e uma não sai da outra: quem soubesse a das pedras saberia
-- a mão de todos.
--
-- A pedra é um número de dois algarismos: 63 é a de seis e três, sempre com o lado maior na frente. Na mesa (line), os algarismos
-- seguem o desenho: 36 é a mesma pedra, com o três à esquerda. Assim o estado é só número, texto, sim ou não e lista, e se grava.
--
-- Os modos: "pairs", em dupla; "single", cada um por si; "duel", um contra um, em que as pedras que sobram ficam fora; e "draw", um contra um, em que
-- elas são o monte, e quem não tem pedra que sirva compra até ter.
local rules = {MODES = {pairs = 4, single = 4, duel = 2, draw = 2}, HAND = 7, TARGET = 6, POINTS = {simple = 1, double = 2, both = 3, cross = 4, blocked = 1, tie = 0}}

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
function rules.players(mode) return rules.MODES[mode] end
local function next_player(state) return state.turn % #state.hands + 1 end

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
  local players = rules.players(state.mode)
  for player = 1, players do
    state.hands[player] = table.move(all, (player - 1) * rules.HAND + 1, player * rules.HAND, 1, {})
    state.passed[player] = {}
  end
  if players < 4 then state.stock = table.move(all, players * rules.HAND + 1, #all, 1, {}) end
  state.line, state.passes, state.result, state.phase = {}, 0, nil, "playing"
end

-- A pedra com que se sai na primeira rodada: a maior carroça ou, sem nenhuma, a de mais pontos.
local function opening(hand)
  local function worth(tile) return (rules.is_double(tile) and 1000 or 0) + rules.pips(tile) * 10 + left(tile) end
  local best = hand[1]
  for _, tile in ipairs(hand) do
    if worth(tile) > worth(best) then best = tile end
  end
  return best, worth(best)
end

-- Uma partida nova. mode é um dos modos; target, os pontos que ganham a partida. As duas sementes são inteiros sorteados fora
-- daqui, um de cada vez; só contam os 52 bits de baixo.
function rules.new(mode, seed, machine_seed, target)
  assert(rules.MODES[mode], "esse modo não existe")
  assert(math.type(seed) == "integer" and math.type(machine_seed) == "integer", "as sementes são dois inteiros")
  seed, machine_seed = seed & SEED_MASK, machine_seed & SEED_MASK
  assert(seed ~= machine_seed, "a semente da máquina não pode ser a das pedras")
  local state = {
    mode = mode, target = target or rules.TARGET, round = 1, score = mode == "single" and {0, 0, 0, 0} or {0, 0},
    seed = seed, machine_seed = machine_seed,
  }
  deal(state)
  local most = -1
  for player, hand in ipairs(state.hands) do
    local _, worth = opening(hand)
    if worth > most then state.starter, most = player, worth end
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
-- `stock` é quantas pedras há para comprar; sem ele, nenhuma.
function rules.moves(hand, line, round, stock)
  local found = {}
  if #line == 0 then
    local first = opening(hand)
    for _, tile in ipairs(hand) do
      if round > 1 or tile == first then found[#found + 1] = {tile = tile, side = "right"} end
    end
    return found
  end
  local first, last = rules.ends(line)
  for _, tile in ipairs(hand) do
    if rules.has(tile, first) then found[#found + 1] = {tile = tile, side = "left"} end
    if rules.has(tile, last) then found[#found + 1] = {tile = tile, side = "right"} end
  end
  if #found == 0 then found[1] = (stock or 0) > 0 and {draw = true} or {pass = true} end
  return found
end

-- Quantas pedras há para comprar.
function rules.left_to_draw(state) return state.mode == "draw" and #state.stock or 0 end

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
  for _ = 1, #state.hands do
    if rules.side_of(state.mode, player) == best and (not chosen or rules.hand_pips(state.hands[player]) < rules.hand_pips(state.hands[chosen])) then chosen = player end
    player = player % #state.hands + 1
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

local function note_lack(state, player)
  local first, last = rules.ends(state.line)
  for _, number in ipairs(first == last and {first} or {first, last}) do
    local known = false
    for _, one in ipairs(state.passed[player]) do known = known or one == number end
    if not known then table.insert(state.passed[player], number) end
  end
end

-- Faz a jogada de quem está na vez: {tile = 63, side = "left" ou "right"}, {draw = true} ou {pass = true}. Quem compra continua na vez.
-- Recusada, devolve false e o porquê, e nada muda.
function rules.play(state, move)
  if state.phase ~= "playing" then return false, "a rodada acabou" end
  if type(move) ~= "table" then return false, "a jogada é uma tabela, com a pedra e o lado, ou com a compra ou com o passe" end
  local player, allowed = state.turn, nil
  local hand, line = state.hands[player], state.line
  for _, one in ipairs(rules.moves(hand, line, state.round, rules.left_to_draw(state))) do
    if one.tile == move.tile and one.side == move.side and one.pass == move.pass and one.draw == move.draw then allowed = one end
  end
  if not allowed then
    return false, move.pass and "só passa quem não tem pedra que sirva nem o que comprar"
      or move.draw and "só compra quem não tem pedra que sirva, e enquanto há monte" or "essa pedra não serve aí"
  end
  move = allowed                                            -- daqui em diante vale a jogada das regras, e não a tabela que veio de fora
  if move.draw then                                         -- a pedra comprada pode ter um número que antes faltava: só se sabe o que falta agora
    state.passed[player] = {}
    note_lack(state, player)
    hand[#hand + 1] = table.remove(state.stock)
    return true
  end
  state.turn = next_player(state)
  if move.pass then
    note_lack(state, player)
    state.passes = state.passes + 1
    if state.passes == #state.hands then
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

-- O que um jogador vê: a mão dele, a mesa, quantas pedras cada um e o monte têm e em que números cada um passou. É cópia, e não
-- vão a mão dos outros nem as sementes.
function rules.view(state, player)
  local counts = {}
  for one, hand in ipairs(state.hands) do counts[one] = #hand end
  return {
    player = player, mode = state.mode, target = state.target, round = state.round, turn = state.turn, starter = state.starter, passes = state.passes,
    hand = copy(state.hands[player]), line = copy(state.line), counts = counts, passed = copy(state.passed),
    stock = state.stock and #state.stock or 0, score = copy(state.score),
  }
end

return rules
