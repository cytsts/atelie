-- SPDX-License-Identifier: MIT
-- O jogo: abre a partida, conta o tempo e as moedas, guarda a cada uma e diz como acabou. As regras estão em regras/; menu, pausa e fim, em comum/.
local regras = incluir("regras/jogo.lua")
local partida, jogo                                          -- {jogo, acabou, escolhas, placar}: o que se guarda, como diz comum/menu.lua
local mostrado                                               -- o que está no placar: só muda quando é outro

local function placar()
  local agora = "@jogo.placar|" .. #jogo.moedas .. "|" .. regras.total .. "|" .. regras.resta(jogo)
  if agora ~= mostrado then mudar_na_tela("pontos", "texto", agora, "placar") mostrado = agora end
end

local function guarda()
  jogo.lugar = ler("heroi", "lugar.em")
  partida.jogo = jogo
  local motivo = guardar(partida)
  if motivo then dizer("não guardou: " .. motivo) end
end

local function acaba(como)
  partida.acabou = true
  guarda()
  tocar(como == "ganhou" and "som/vitoria.wav" or "som/derrota.wav")
  fechar_tela("placar")
  abrir_tela("fim")
  mudar_na_tela("resultado", "texto", "@fim." .. como, "fim")
  mudar_na_tela("detalhe", "texto", "@fim.detalhe|" .. #jogo.moedas .. "|" .. math.floor(jogo.tempo), "fim")
end

function comeco()
  partida = recuperar()
  jogo = partida.jogo or regras.nova()
  for _, moeda in ipairs(jogo.moedas) do apagar(moeda) end
  if jogo.lugar then mover("heroi", jogo.lugar) end
  abrir_tela("placar")
  placar()
  guarda()
end

function passo(segundos)
  if partida.acabou then return end
  jogo.tempo = jogo.tempo + segundos
  placar()
  if regras.fim(jogo) then acaba(regras.fim(jogo)) end
end

function moeda_pega(moeda)                                   -- a moeda avisa que sumiu: veja scripts/moeda.lua
  apagar(moeda)
  if partida.acabou then return end
  regras.pega(jogo, moeda)
  guarda()
end
