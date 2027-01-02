-- SPDX-License-Identifier: MIT
-- A estante: um cartão por jogo. O que tem partida no meio diz isso, e o menu dele abre em Continuar.
local JOGOS = {velha = true, damas = true, xadrez = true, domino = true}

function comeco()
  for _, guardada in ipairs(espacos()) do                    -- só a lista: recuperar traria junto os sorteios daquela partida
    if JOGOS[guardada.nome] and guardada.estado ~= "estragada" then mudar_na_tela(guardada.nome .. "-estado", "texto", "@estante.no_meio", "estante") end
  end
  abrir_tela("estante")
end

function acionou(nome)
  tocar("som/clique.wav")
  if JOGOS[nome] then
    abrir(nome .. "/cenas/menu.cena.toml")
  elseif nome == "opcoes" then
    abrir_opcoes()
  elseif nome == "sair" then
    fechar_jogo()
  end
end
