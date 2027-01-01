-- SPDX-License-Identifier: MIT
-- O caminho até o lugar tocado.
local help = incluir("testes/apoio/common.lua")
local rules, levels, same = help.rules, help.levels, help.same
local path = incluir("regras/path.lua")

teste("vai pelo mais curto, dá a volta na caixa e não a empurra", function()
  local level = help.level("#######", "#     #", "#@$  .#", "#     #", "#######")
  local game = rules.new_game(level)
  same(#path(level, game, 18), 4, "do outro lado da caixa")
  same(path(level, game, 16), {}, "onde já está")
  same(path(level, game, 9), {"up"})
  same({path(level, game, 17), path(level, game, 1), path(level, game, 999)}, {}, "caixa, parede e fora do desenho")
end)

teste("em toda fase, o caminho até cada casa se anda sem empurrar, e o que não há é porque uma caixa tapa", function()
  for number = 1, levels.COUNT do
    local level = levels.open(number)
    local start = rules.new_game(level)
    for cell = 1, level.width * level.height do
      local way, game = path(level, start, cell), start
      for _, direction in ipairs(way or {}) do game = assert(rules.move(level, game, direction)) end
      if way then same({game.player, rules.pushes(game), game.boxes}, {cell, 0, start.boxes}) end
      for _, beside in ipairs(way and {-1, 1, -level.width, level.width} or {}) do  -- a vizinha livre de quem se alcança também se alcança
        local free = level.inside[cell + beside]
        for _, box in ipairs(start.boxes) do free = free and box ~= cell + beside end
        assert(not free or path(level, start, cell + beside), "fase " .. number .. ": falta caminho")
      end
      coroutine.yield()
    end
  end
end)

teste("a maior fase cabe numa chamada só", function()
  local rows = {("#"):rep(32)}
  for y = 2, 31 do rows[y] = "#" .. (" "):rep(30) .. "#" end
  rows[2], rows[32] = "#@$." .. (" "):rep(27) .. "#", rows[1]
  local level = help.level(table.unpack(rows))
  coroutine.yield()
  same(#path(level, rules.new_game(level), 30 * 32 + 31), 58)
end)
