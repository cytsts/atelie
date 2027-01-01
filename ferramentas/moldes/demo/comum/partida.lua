-- SPDX-License-Identifier: MIT
-- Abrir uma partida nova, para o menu e para o fim. Igual em todas as demos: não mude aqui.
-- A cena do jogo lê o que está guardado. Se não deu para guardar, ela abriria sem partida, ou com a antiga: então não abre, e uma tela diz por quê.
-- Os textos dessa tela são do Ateliê, guardar.titulo e guardar.porque, e por isso a demo não precisa traduzi-los.
local partida = {aviso = "nao-guardou"}                     -- o nome da tela

function partida.abre(guardada)
  local motivo = guardar(guardada)
  if not motivo then abrir("cenas/jogo.cena.toml") return end
  dizer("não guardou: " .. motivo)                           -- com o arquivo, para quem procura o defeito
  criar_tela(partida.aviso)
  por_na_tela{tela = partida.aviso, nome = "quadro", tipo = "caixa", largura = 640}
  por_na_tela{tela = partida.aviso, nome = "titulo", tipo = "texto", em = "quadro", texto = "@guardar.titulo", tamanho = "titulo", lado = "centro"}
  por_na_tela{tela = partida.aviso, nome = "porque", tipo = "texto", em = "quadro", texto = "@guardar.porque"}
  por_na_tela{tela = partida.aviso, nome = "entendi", tipo = "botao", em = "quadro", texto = "@opcoes.voltar"}
  mudar_na_tela("tela", "volta", "entendi", partida.aviso)
  abrir_tela(partida.aviso)
end

return partida
