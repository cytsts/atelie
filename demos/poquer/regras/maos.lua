-- SPDX-License-Identifier: MIT
-- As cartas e a conta das mãos: dá a uma mão de cinco a sete cartas um número só, e o maior ganha.
--
-- Uma carta é um número de 0 a 51: `carta // 4` é o valor, de 0 (dois) a 12 (ás), e `carta % 4`, o naipe.
local hands = {}

hands.names = {"carta alta", "um par", "dois pares", "trinca", "sequência", "mesmo naipe", "trinca com par", "quadra",
  "sequência do mesmo naipe", "sequência real"}

local ranks = {"2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A"}
local suits = {"p", "o", "c", "e"}                          -- paus, ouros, copas e espadas; no pôquer nenhum vale mais que outro

function hands.text(card) return ranks[card // 4 + 1] .. suits[card % 4 + 1] end

-- "Ae 10c" vira a lista das duas cartas. Serve para testes e para ler partida escrita.
function hands.read(text)
  local cards, known = {}, {}
  for card = 0, 51 do known[hands.text(card)] = card end
  for word in text:gmatch("%S+") do cards[#cards + 1] = known[word] or error("não conheço a carta " .. word) end
  return cards
end

-- A carta mais alta da melhor sequência, ou nil. `mask` tem um bit por valor; o ás também vale antes do dois.
local function straight(mask)
  local low = mask << 1 | mask >> 12
  local runs = low & low >> 1 & low >> 2 & low >> 3 & low >> 4
  if runs == 0 then return nil end
  for bit = 9, 0, -1 do
    if runs >> bit & 1 == 1 then return bit + 3 end
  end
end

-- O número guarda a categoria e, depois dela, os cinco valores que desempatam, quatro bits para cada um.
local function pack(category, a, b, c, d, e)
  return category << 20 | a << 16 | (b or 0) << 12 | (c or 0) << 8 | (d or 0) << 4 | (e or 0)
end

-- Os valores mais altos de `mask`, tirando até dois deles.
local function highest(mask, without, other)
  if without then mask = mask & ~(1 << without) end
  if other then mask = mask & ~(1 << other) end
  local found, size = {}, 0
  for rank = 12, 0, -1 do
    if mask >> rank & 1 == 1 then
      size = size + 1
      found[size] = rank
      if size == 5 then break end
    end
  end
  return found
end

-- O valor da melhor mão de cinco que há em cinco, seis ou sete cartas.
function hands.score(cards)
  local count = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}
  local size, masks, all = {0, 0, 0, 0}, {0, 0, 0, 0}, 0
  for i = 1, #cards do
    local card = cards[i]
    local rank, suit = card // 4, card % 4 + 1
    count[rank + 1] = count[rank + 1] + 1
    size[suit] = size[suit] + 1
    masks[suit] = masks[suit] | 1 << rank
    all = all | 1 << rank
  end

  local flush
  for suit = 1, 4 do
    if size[suit] >= 5 then flush = masks[suit] end
  end
  if flush then
    local top = straight(flush)
    if top then return pack(top == 12 and 10 or 9, top) end
  end

  local four, three, pair, second
  for rank = 12, 0, -1 do
    local n = count[rank + 1]
    if n == 4 then four = four or rank
    elseif n == 3 and not three then three = rank
    elseif n >= 2 then                                      -- uma segunda trinca serve de par da primeira
      if not pair then pair = rank else second = second or rank end
    end
  end

  if four then return pack(8, four, highest(all, four)[1]) end
  if three and pair then return pack(7, three, pair) end
  if flush then return pack(6, table.unpack(highest(flush))) end
  local top = straight(all)
  if top then return pack(5, top) end
  if three then
    local rest = highest(all, three)
    return pack(4, three, rest[1], rest[2])
  end
  if second then return pack(3, pair, second, highest(all, pair, second)[1]) end
  if pair then
    local rest = highest(all, pair)
    return pack(2, pair, rest[1], rest[2], rest[3])
  end
  return pack(1, table.unpack(highest(all)))
end

-- De 1, carta alta, a 10, sequência real. O nome está em hands.names.
function hands.category(score) return score >> 20 end

-- As cinco cartas que fazem a melhor mão, para a tela mostrar, e o valor dela. Olha todas as escolhas de cinco.
function hands.best(cards)
  local best, chosen = -1, nil
  local n = #cards
  for a = 1, n - 4 do for b = a + 1, n - 3 do for c = b + 1, n - 2 do for d = c + 1, n - 1 do for e = d + 1, n do
    local five = {cards[a], cards[b], cards[c], cards[d], cards[e]}
    local score = hands.score(five)
    if score > best then best, chosen = score, five end
  end end end end end
  return chosen, best
end

return hands
