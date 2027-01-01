-- SPDX-License-Identifier: MIT
-- O buraco é um sensor: a bola que passa devagar cai, e a veloz segue.
local DEVAGAR = 120       -- pontos por segundo

local eu

function comeco(quem)
  eu = quem
end

function passo()
  for _, quem in ipairs(encostadas(eu)) do
    local v = velocidade(quem)
    if v[1] * v[1] + v[2] * v[2] < DEVAGAR * DEVAGAR then
      mudar("cena", "jogo.tacadas", ler(quem, "conta.tacadas"))
      apagar(quem)
      apagar("mira")
    end
  end
end
