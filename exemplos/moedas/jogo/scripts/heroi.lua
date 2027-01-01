-- SPDX-License-Identifier: MIT
-- O personagem: anda para os lados e pula. Quem para na parede e no chão é a física; a velocidade e a altura do pulo estão na cena.
local eu

function comeco(quem)
  eu = quem
end

function passo()
  local lado = acao("direita") - acao("esquerda")
  andar(eu, lado)
  if apertou("pular") then
    if no_chao(eu) then tocar("sons/pulo.wav") end
    pular(eu)
  end

  if lado ~= 0 then mudar(eu, "imagem.espelhada", lado < 0) end
  mudar(eu, "quadros.toca", lado ~= 0 and no_chao(eu) and "anda" or "para")
end
