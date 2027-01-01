-- SPDX-License-Identifier: MIT
-- Abrir uma partida nova, para o menu e para o fim, e guardar a que se joga. Igual em todas as demos: não mude aqui.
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

-- Guarda, e devolve o motivo, se não deu. Enquanto não dá, o texto `sem-guardar` aparece em cada uma dessas telas, e some quando voltar a dar: o jogo segue, e cada vez que se guarda é outra tentativa.
-- `telas` são as que ficam à vista no jogo e no fim; sem ela, `placar` e `fim`.
local sem                                                    -- se a última não deu
function partida.guarda(agora, telas)
  local motivo = guardar(agora)
  local falhou = motivo ~= nil
  if falhou ~= sem then                                      -- só quando muda; a primeira vez conta, e por isso a tela sem esse texto se descobre logo
    if falhou then dizer("não guardou: " .. motivo) end
    for _, tela in ipairs(telas or {"placar", "fim"}) do mudar_na_tela("sem-guardar", "visivel", falhou, tela) end
    sem = falhou
  end
  return motivo
end

return partida
