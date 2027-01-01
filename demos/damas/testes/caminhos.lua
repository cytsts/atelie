-- SPDX-License-Identifier: MIT
-- As voltas de uma tomada e os motivos de recusa, que a tela mostra.
local draughts = incluir("regras/rules.lua")
local ways = incluir("regras/caminhos.lua")
local checker = incluir("testes/apoio/conferidor.lua")

local function same(got, wanted, what)
  if got ~= wanted then error(what .. ": veio " .. tostring(got) .. ", e era " .. tostring(wanted), 0) end
end

-- "c3:e5:g7" de cada volta do primeiro lance que sai de `from`.
local function texts(position, from)
  local game, list = draughts.new(position), {}
  for _, move in ipairs(draughts.moves(game)) do
    if ways.name(move.from) == from then
      for _, path in ipairs(ways.all(game.board, move)) do
        local parts = {from}
        for _, at in ipairs(path) do parts[#parts + 1] = ways.name(at) end
        list[#list + 1] = table.concat(parts, ":")
      end
    end
  end
  table.sort(list)
  return table.concat(list, " ")
end

local function why(position, from, to)
  local game = draughts.new(position)
  local reason, most = ways.why(game.board, game.turn, draughts.moves(game), ways.number(from), to and ways.number(to))
  return reason .. " " .. most
end

teste("o nome e o número de cada casa são os das regras", function()
  for at = 1, 32 do same(ways.number(ways.name(at)), at, ways.name(at)) end
  same(ways.number("a2"), nil, "a2 é clara")
  same(draughts.text({from = ways.number("c3"), to = ways.number("d4")}), "c3-d4", "o mesmo nome")
end)

teste("a volta em que se pode ir por dois lados aparece dos dois jeitos", function()
  same(texts("W:Wc3:Bd4,d6", "c3"), "c3:e5:c7", "um caminho só")
  same(texts("W:Wa1,c3:Bd4", "c3"), "c3:e5", "uma parada")
  same(texts("W:Wd2:Bc3,c5,e3,e5", "d2"), "d2:b4:d6:f4:d2 d2:f4:d6:b4:d2", "a volta inteira, pelos dois lados")
end)

teste("são tantas voltas quantas o segundo gerador acha, em posições sorteadas", function()
  math.randomseed(51)
  local many = 0
  for _ = 1, 400 do
    coroutine.yield()
    local free, sides = {}, {W = {}, B = {}}
    for at = 1, 32 do free[at] = at end
    for _, side in ipairs{"W", "B"} do
      local list = sides[side]
      for i = 1, side == "W" and math.random(1, 4) or math.random(5, 11) do
        local at = table.remove(free, math.random(#free))
        local king = math.random(2) == 1 or side == "W" and at > 28 or side == "B" and at < 5
        list[i] = (king and "K" or "") .. ways.name(at)
      end
    end
    local position = "W:W" .. table.concat(sides.W, ",") .. ":B" .. table.concat(sides.B, ",")
    local game, mine = draughts.new(position), 0
    local moves = draughts.moves(game)
    for _, move in ipairs(moves) do mine = mine + #ways.all(game.board, move) end
    same(mine, #checker.moves(checker.grid(game.board), "w"), position)
    if mine > #moves then many = many + 1 end
  end
  if many == 0 then error("nenhuma posição tinha duas voltas", 0) end
end)

teste("cada recusa tem o motivo certo", function()
  same(why("W:Wc3,g3:Bd4", "g3"), "must 1", "há o que tomar, e esta peça não toma")
  same(why("W:Wc3,g3:Bd4", "g3", "h4"), "must 1", "o passo simples, com tomada na mesa")
  same(why("W:Wc3:Bd4", "c3", "b4"), "must 1", "a própria peça que toma, andando")
  same(why("W:Wc3,g3:Bd4,d6,f4", "g3"), "most 2", "toma uma, e há quem tome duas")
  same(why("W:Wc3,g3:Bd4,d6,f4", "g3", "e5"), "most 2", "o mesmo, na casa de destino")
  same(why("W:Wa1,b2,c1:Bh8", "a1"), "stuck 0", "trancada")
  same(why("W:Wc3:Bh8", "c3", "c5"), "far 0", "longe demais")
  same(why("W:Wc3:Bh8", "c3", "b2"), "far 0", "pedra não anda para trás")
end)

teste("a casa onde acaba uma tomada menor também é recusada pela lei da maioria", function()
  local position = "W:Wa1,h4:Bb2,b4,g5,e7,c7"                -- a1:c3:a5 toma duas; h4:f6:d8:b6 toma três
  same(why(position, "a1", "c3"), "most 3", "no primeiro salto")
  same(why(position, "a1", "a5"), "most 3", "no fim da série")
  same(why(position, "a1", "e5"), "far 3", "aonde ela não chega nem tomando")
end)
