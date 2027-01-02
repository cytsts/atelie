-- SPDX-License-Identifier: MIT
-- As caixas do placar e do fim não cobrem o tabuleiro nem cortam texto, na janela pequena e na em pé, com o texto mais comprido que cada linha pode ter.
local cabe = incluir("testes/apoio/caixas.lua")
local SEM_GUARDAR = "Not saving: check the disk."                   -- do motor; fica no lugar das vitórias

teste("o placar cabe ao lado do tabuleiro, com todo recado", function()
  cabe("placar", {
    vez = {"jogo.vez_", "jogo.pensando"}, pecas = {"jogo.pecas"}, pontos = {"jogo.pontos_", SEM_GUARDAR}, ["sem-guardar"] = false,
    aviso = {"jogo.tome", "jogo.tome_mais", "jogo.siga", "jogo.escolha", "jogo.escolha_uma", "jogo.porque_"},
  })
end)
teste("a tela do fim cabe ao lado do tabuleiro, com todo motivo", function()
  cabe("fim", {resultado = {"fim.empate", "fim.maquina_", "fim.pessoa_"}, motivo = {"fim.motivo_"}, ["sem-guardar"] = false, detalhe = {"jogo.pontos_", SEM_GUARDAR}})
end)
