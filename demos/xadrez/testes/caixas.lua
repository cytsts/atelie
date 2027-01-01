-- SPDX-License-Identifier: MIT
-- As caixas do placar e do fim não cobrem o tabuleiro nem cortam texto, na janela pequena e na em pé, com o texto mais comprido que cada linha pode ter.
local cabe = incluir("testes/apoio/caixas.lua")
local SEM_GUARDAR = "Not saving: check the disk."                   -- do motor; fica no lugar das vitórias
local NAO_DEU = "Não deu: a etiqueta Event aparece duas vezes no texto que se leu, e a…"  -- o motivo vem do script, com até 60 letras

teste("o placar cabe ao lado do tabuleiro, com todo recado", function()
  cabe("placar", {
    vez = {"jogo.vez_", "jogo.pensando"}, pontos = {"jogo.pontos_", SEM_GUARDAR}, ["sem-guardar"] = false,
    aviso = {"jogo.xeque", "jogo.saia_do_xeque", "jogo.presa", "jogo.nao_vale", "jogo.escolha_uma", "jogo.aberta", NAO_DEU},
  })
end)
teste("a tela do fim cabe ao lado do tabuleiro, com todo motivo", function()
  cabe("fim", {resultado = {"fim.empate", "fim.maquina_", "fim.pessoa_"}, motivo = {"fim.motivo_"}, ["sem-guardar"] = false, detalhe = {"jogo.pontos_", SEM_GUARDAR, NAO_DEU}})
end)
