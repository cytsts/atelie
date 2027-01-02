-- SPDX-License-Identifier: MIT
-- O personagem: anda, pula mais ou menos alto e desce da ponte. Quem sabe andar é a física; a velocidade e o pulo estão na cena.
local eu

function comeco(quem)
  eu = quem
end

function passo()
  local lado = acao("direita") - acao("esquerda")
  andar(eu, lado)
  if apertou("pular") then pular(eu) end
  if acao("pular") == 0 then pular(eu, false) end   -- soltou: sobe menos
  if apertou("baixo") then descer(eu) end

  if lado ~= 0 then mudar(eu, "imagem.espelhada", lado < 0) end
  mudar(eu, "quadros.toca", lado ~= 0 and no_chao(eu) and "anda" or "para")
end
