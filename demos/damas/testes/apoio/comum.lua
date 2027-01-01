-- SPDX-License-Identifier: MIT
-- O que os testes dividem: as regras, a máquina e quanto uma chamada gasta.
local help = {}
help.rules = incluir("regras/rules.lua")
help.machine = incluir("regras/machine.lua")(help.rules)

-- Roda um passo por vez, cada um com o teto inteiro de uma chamada, até ele devolver verdadeiro. O do Ateliê é de um milhão de instruções, e aqui
-- o passo pode gastar 800 mil, para sobrar o que a tela gasta.
function help.steps(step)
  local over
  repeat
    coroutine.yield()
    local before = restam()
    over = step()
    local spent = before - restam()
    if spent > 800000 then error("um passo gastou " .. spent .. " instruções") end
  until over
end

-- O lance da máquina, pensado aos poucos: o do nível forte não cabe numa chamada.
function help.think(game, counts)
  local think, move, after = help.machine.thinking(game, counts, game.machine_seed), nil, nil
  repeat
    move, after = think(help.machine.SLICE)
    coroutine.yield()
  until after
  return move, after
end

return help
