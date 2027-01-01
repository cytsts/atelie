-- SPDX-License-Identifier: MIT
-- O personagem visto de cima: anda para os quatro lados, e fala com quem está à frente, também do outro lado do balcão.
local VELOCIDADE = 64     -- pontos por segundo
local eu
local olhando = "cima"

function comeco(quem)
  eu = quem
end

function chegou(quem, olha)
  if olha ~= "" then olhando = olha end
end

function passo()
  local x = acao("direita") - acao("esquerda")
  local y = acao("baixo") - acao("cima")
  if x ~= 0 then olhando = x < 0 and "esquerda" or "direita" elseif y ~= 0 then olhando = y < 0 and "cima" or "baixo" end
  voar(eu, {x * VELOCIDADE, y * VELOCIDADE})
  mudar(eu, "quadros.toca", (x ~= 0 or y ~= 0) and "anda" or "para")
  if x ~= 0 then mudar(eu, "imagem.espelhada", x < 0) end

  if apertou("agir") and no_lugar(a_frente(lugar_de(eu), olhando), "marca") == "ferreiro" then
    dizer("ferreiro: o cristal está na gruta, depois do campo")
  end
  atravessar(eu)
end
