-- SPDX-License-Identifier: MIT
local limoes = 0

function comeco()
  abrir_tela("inicio")
end

function acionou(nome)
  if nome == "colher" then
    limoes = limoes + 1
    mudar_na_tela("total", "texto", "@jogo.total|Ana|" .. limoes)
    dizer(texto("jogo.total", "Ana", limoes))
  elseif nome == "opcoes" then
    abrir_opcoes()
  end
end
