-- SPDX-License-Identifier: MIT
-- Uma caixa que nasce no começo, sobe um metro por segundo e atende quando mandam pular.
local caixa

function comeco()
  caixa = criar{nome = "Caixa", em = {0, 0, 1}}
  dizer("nasceu " .. ler(caixa, "nome"))
end

function passo(segundos)
  local em = ler(caixa, "lugar.em")
  mover(caixa, {em[1], em[2], em[3] + segundos})
end

function pulou(altura, quem)
  mudar(caixa, "pulo.altura", altura)
  anotar(caixa, quem)
end
