-- SPDX-License-Identifier: MIT
-- A estante: um cartão por jogo. O que tem partida no meio diz isso, e o menu dele abre em Continuar.
local JOGOS = {velha = 10, damas = 20, xadrez = 30, domino = 40}   -- o primeiro espaço de cada um, como em montar.py

function comeco()
  for nome, espaco in pairs(JOGOS) do
    local partida = recuperar(espaco)
    if partida and partida.jogo and not partida.acabou then mudar_na_tela(nome .. "-estado", "texto", "@estante.no_meio", "estante") end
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
