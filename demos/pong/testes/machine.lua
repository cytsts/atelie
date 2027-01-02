-- SPDX-License-Identifier: MIT
-- A máquina: joga limpo, e cada nível tem o tamanho que o README diz.
local common = incluir("testes/apoio/common.lua")
local rules, machine, same = common.rules, common.machine, common.same

local function computer(level) return function(seed) return common.computer(level, seed) end end

-- A semente das partidas, a dos erros e quem joga de que lado mudam a cada uma. Os números são os da tabela do README.
local contests = {
  {"quem joga simples ganha quase sempre do fácil", common.simple, computer("easy"), 90, 100},
  {"quem joga simples ganha às vezes do médio", common.simple, computer("medium"), 10, 40},
  {"quem joga simples não ganha do difícil", common.simple, computer("hard"), 0, 5},
  {"quem joga bem ganha do difícil, e não sempre", common.skilled, computer("hard"), 60, 99},
  {"o médio ganha do fácil", computer("medium"), computer("easy"), 60, 100},
  {"o difícil ganha do médio", computer("hard"), computer("medium"), 60, 100},
}
for _, case in ipairs(contests) do
  teste("em 100 partidas, " .. case[1], function()
    local wins, points, lost, steps = common.contest(100, 7, case[2], case[3])
    dizer(string.format("%s: %d vitórias, %d a %d em pontos, %d segundos por partida", case[1], wins, points, lost, steps // 100 // rules.STEPS))
    assert(wins >= case[4] and wins <= case[5], "ganhou " .. wins .. ", e era de " .. case[4] .. " a " .. case[5])
  end)
end

teste("a máquina só recebe a visão: nem a semente da partida nem a ordem do outro estão nela", function()
  local game = common.rally({x = 100000, y = 50000, vx = 2500, vy = -500}, 40000, 60000)
  same(rules.view(game, 1), {x = 100000, y = 50000, vx = 2500, vy = -500, paddle = 40000, other = 60000})
  same(rules.view(game, 2), {x = 220000, y = 50000, vx = -2500, vy = -500, paddle = 60000, other = 40000})
end)

-- A mesma partida até um passo sorteado; ali a bola toma outro rumo. A máquina não pode mudar a ordem antes do atraso do nível.
teste("a máquina reage com atraso: bola que muda de rumo só muda a ordem depois dele", function()
  for _, name in ipairs(machine.order) do
    local delay, soonest, latest = machine.levels[name].delay, 1000, 0
    for seed = 1, 60 do
      local memory = machine.new(name, seed)
      local order
      for count = 1, 200 + seed do memory, order = machine.play(memory, {x = 300000 - count * 1000, y = 60000, vx = -2500, vy = 200}) end
      local one, other = memory, memory
      for count = 1, 3 * delay do
        local first, second
        one, first = machine.play(one, {x = 90000 - count * 250, y = 60000, vx = -2500, vy = 200})
        other, second = machine.play(other, {x = 90000 - count * 250, y = 150000, vx = -2500, vy = -200})
        if first ~= second then
          soonest, latest = math.min(soonest, count - 1), math.max(latest, count - 1)
          break
        end
      end
    end
    coroutine.yield()
    assert(soonest >= delay and latest <= 2 * delay, name .. ": mudou entre " .. soonest .. " e " .. latest .. " passos depois")
  end
end)

teste("a máquina erra: a mira cai longe de onde a bola chega, mais no fácil, e fora da raquete de vez em quando", function()
  local before
  for _, name in ipairs({"hard", "medium"}) do                  -- o fácil nem tenta adivinhar onde ela chega
    local out, seen = 0, {}
    for seed = 1, 400 do
      local memory, order = machine.new(name, seed), 0
      for count = 0, 40 do memory, order = machine.play(memory, {x = 200000 - count * 4000, y = 90000, vx = -4000, vy = 0}) end
      local away = math.abs((order - 300) * 100 - 90000)
      seen[order] = true
      if away > rules.REACH then out = out + 1 end
    end
    local kinds = 0
    for _ in pairs(seen) do kinds = kinds + 1 end
    assert(kinds > 50, "erra quase sempre igual")
    assert(out > 20 and out < 300 and (not before or out > before), name .. ": errou " .. out .. " de 400")
    before = out
    coroutine.yield()
  end
end)

teste("o difícil conta com a tabela, o médio não, e o fácil vai para onde viu a bola", function()
  local ball = {x = rules.PLANE + 100000, y = 60000, vx = -2500, vy = -2000}  -- desce 80 mil em linha reta: bate em cima e volta a 25 mil
  for name, want in pairs({easy = 60000, medium = 2500, hard = 25000}) do
    local total = 0
    for seed = 1, 400 do
      local memory, order = machine.new(name, seed), 0
      for _ = 1, 30 do memory, order = machine.play(memory, ball) end
      total = total + (memory.order - 300) * 100 - memory.error * machine.levels[name].spread // 1000
      assert(order == memory.order)
    end
    -- perto da quina a ordem para na beira da quadra, e a média sobe um pouco
    assert(total // 400 >= want - 200 and total // 400 <= want + (name == "medium" and 9000 or 1500), name .. ": mirou em " .. total // 400 .. ", e era " .. want)
    coroutine.yield()
  end
end)

teste("a memória guardada no meio continua igual, também pelo disco do motor", function()
  for _, name in ipairs(machine.order) do
    for _, at in ipairs({0, 1, 77, 300}) do
      local game, memory = rules.new_game(9), machine.new(name, 4)
      local function play(count)
        for _ = 1, count do
          local order
          memory, order = machine.play(memory, rules.view(game, 2))
          game = assert(rules.step(game, 0, order))
        end
      end
      play(at)
      assert(not guardar({partida = game, maquina = memory}))
      play(150)
      local straight = common.text({game, memory})
      local saved = recuperar()
      game, memory = assert(rules.restore(saved.partida)), assert(machine.restore(saved.maquina))
      play(150)
      same(common.text({game, memory}), straight, name .. ", passo " .. at)
      coroutine.yield()
    end
  end
end)

teste("memória estragada e nível que não existe são recusados, com o motivo", function()
  same(select(2, machine.new("god", 1)), "esse nível não existe")
  same(select(2, machine.new("easy", -1)), "a semente é um inteiro de 0 a 2^52 - 1")
  same(select(2, machine.restore(3)), "não é a memória da máquina")
  local cases = {
    {"level", "god", "esse nível não existe"}, {"level", false, "esse nível não existe"}, {"seed", 0.5, "a semente da máquina não serve"},
    {"left", 0, "a espera da máquina não existe"}, {"left", 11, "a espera da máquina não existe"}, {"error", 1001, "o erro da máquina não existe"},
    {"coming", 1, "o erro da máquina não existe"}, {"order", 101, "a máquina manda uma ordem que não existe"},
    {"seen", 1, "falta a bola que a máquina viu"}, {"seen", {}, "falta a bola que a máquina viu"},
    {"seen", {x = 1, y = 1, vx = 1, vy = 1}, "a máquina viu uma bola que não existe"},
    {"seen", {x = 1, y = 5000, vx = 1}, "a máquina viu uma bola que não existe"},
  }
  for index, case in ipairs(cases) do
    local memory = machine.new("hard", 1)
    for _ = 1, 15 do memory = machine.play(memory, {x = 100000, y = 90000, vx = -2500, vy = 200, paddle = 90000, other = 90000}) end
    assert(machine.restore(memory))
    memory[case[1]] = case[2]
    local got, why = machine.restore(memory)
    same(got == nil and why, case[3], "caso " .. index)
  end
end)
