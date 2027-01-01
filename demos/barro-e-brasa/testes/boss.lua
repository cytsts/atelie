-- SPDX-License-Identifier: MIT
-- O Fole: três fases, todo golpe com aviso, e dá para vencer.
local boss = incluir("regras/boss.lua")
local DT = 1 / 60
local card = setmetatable({}, {__index = function(_, field) return ficha("chefe", "fole", field) end})
local function new() return boss.new(card, 200, 144, 16, 304) end

teste("as fases mudam a cada terço da vida, na ordem", function()
  local b, seen = new(), {1}
  while b.mode ~= "down" do
    local said = boss.hit(b, 1)
    if said == "phase" then seen[#seen + 1] = b.phase; assert(b.life == b.top * (4 - b.phase) // 3, "mudou de fase com " .. b.life) end
  end
  assert(table.concat(seen, ",") == "1,2,3" and b.life == 0)
  assert(boss.hit(b, 1) == nil, "apanhou depois de caído")
end)

teste("nenhum golpe vem sem o aviso da ficha", function()
  for phase = 1, 3 do
    local b, warned, strikes = new(), nil, 0
    b.phase = phase
    for i = 1, 60 * 40 do
      for _, e in ipairs(boss.step(b, card, {x = 60 + i % 200, y = 144}, DT)) do
        if e.kind == "warn" then warned = i end
        if e.kind == "gust" or e.kind == "jump" or e.kind == "rock" then
          strikes = strikes + 1
          assert(warned and (i - warned) * DT >= card["aviso_" .. phase] - DT * 1.5, "fase " .. phase .. ": " .. e.kind .. " sem aviso")
        end
      end
      coroutine.yield()
    end
    assert(strikes >= 8, "fase " .. phase .. ": só " .. strikes .. " golpes")
  end
end)

teste("o salto cai dentro da sala, perto da Moringa", function()
  for _, x in ipairs{0, 20, 160, 300, 400} do
    local b = new()
    b.turn = 2                                               -- o próximo é o salto
    for _ = 1, 60 * 5 do
      local landed = false
      for _, e in ipairs(boss.step(b, card, {x = x, y = 144}, DT)) do landed = landed or e.kind == "land" end
      if landed then break end
    end
    assert(b.y == 144 and b.x >= 49 and b.x <= 271 and math.abs(b.x - math.max(50, math.min(270, x))) < 6, x .. ": caiu em " .. b.x)
  end
end)

teste("na chuva, há lugar para a Moringa entre duas fuligens", function()
  local b = new()
  b.phase, b.turn = 3, 0
  local marks = {}
  for _ = 1, 60 * 2 do
    for _, e in ipairs(boss.step(b, card, {x = 160, y = 144}, DT)) do if e.kind == "mark" then marks[#marks + 1] = e.x end end
  end
  assert(#marks == 5)
  for i = 2, 5 do assert(marks[i] - marks[i - 1] >= 16 + 10 + 20) end
end)
