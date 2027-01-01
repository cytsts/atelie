-- SPDX-License-Identifier: MIT
-- O personagem visto de lado. A beira do mapa o leva sozinha; a porta, que no mapa tem a marca "porta", espera o botão de cima.
local eu

function comeco(quem)
  eu = quem
end

function chegou(quem, olha)
  if olha == "esquerda" or olha == "direita" then mudar(eu, "imagem.espelhada", olha == "esquerda") end
end

function passo()
  local lado = acao("direita") - acao("esquerda")
  andar(eu, lado)
  if apertou("pular") then pular(eu) end
  if apertou("baixo") then descer(eu) end
  if lado ~= 0 then mudar(eu, "imagem.espelhada", lado < 0) end
  mudar(eu, "quadros.toca", lado ~= 0 and no_chao(eu) and "anda" or "para")

  if no_lugar(lugar_de(eu), "marca") ~= "porta" or apertou("cima") then atravessar(eu) end
end
