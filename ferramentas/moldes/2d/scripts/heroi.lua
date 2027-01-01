-- SPDX-License-Identifier: MIT
-- O personagem: anda para os lados e para na parede. Mude os números e rode de novo.
local VELOCIDADE = 4      -- metros por segundo
local METADE = 5          -- pontos do meio do corpo até a beira dele

local andar = incluir("regras/andar.lua")

local eu                  -- o número desta peça na cena

function comeco(quem)
  eu = quem
end

function passo(segundos)
  local lado = acao("direita") - acao("esquerda")
  if lado == 0 then
    mudar(eu, "quadros.toca", "para")
    return
  end
  mudar(eu, "imagem.espelhada", lado < 0)
  local em = ler(eu, "lugar.em")
  local x = andar(em[1], lado, pontos(VELOCIDADE) * segundos, METADE, function(beira) return solido(beira, em[2] - 1) end)
  if not x then
    mudar(eu, "quadros.toca", "para")
  else
    mover(eu, {x, em[2]})
    mudar(eu, "quadros.toca", "anda")
  end
end
