-- SPDX-License-Identifier: MIT
-- A fase: abre a partida guardada, conta as moedas, guarda a cada uma e cuida das telas.
local regras = incluir("regras/partida.lua")
local jogo

local function placar()
  mudar_na_tela("moedas", "texto", "@jogo.moedas|" .. #jogo.moedas .. "|" .. regras.total, "placar")
end

local function guarda()
  jogo.lugar = ler("heroi", "lugar.em")
  local motivo = guardar(jogo)
  if motivo then dizer("não guardou: " .. motivo) end
end

function comeco()
  local fechado = escurecer(1, 0)                        -- a fase abre aos poucos
  escurecer{quanto = 0, segundos = 0.4, depois = fechado}
  musica("musicas/passeio.wav")
  jogo = recuperar() or regras.nova()
  for _, moeda in ipairs(jogo.moedas) do apagar(moeda) end
  if jogo.lugar then mover("heroi", jogo.lugar) end
  abrir_tela("placar")
  placar()
end

function passo(segundos)
  jogo.tempo = jogo.tempo + segundos
end

function pausa()                                         -- Esc, ou o Start do controle
  abrir_tela("pausa")
end

-- A moeda avisa que sumiu: veja scripts/moeda.lua.
function moeda_pega(moeda)
  apagar(moeda)
  regras.pega(jogo, moeda)
  guarda()
  placar()
  dizer(texto("jogo.moedas", #jogo.moedas, regras.total))
  if regras.ganhou(jogo) then
    tocar("sons/vitoria.wav")
    abrir_tela("vitoria")
    mudar_na_tela("tempo", "texto", "@vitoria.tempo|" .. math.floor(jogo.tempo))
  end
end

function acionou(nome)
  tocar("sons/clique.wav")
  if nome == "pausar" then
    pausa()
  elseif nome == "seguir" then
    fechar_tela("pausa")
  elseif nome == "opcoes" then
    abrir_opcoes()
  elseif nome == "jogar" then
    guardar(regras.nova())
    abrir("cenas/fase.cena.toml")
  elseif nome == "menu" then
    if not regras.ganhou(jogo) then guarda() end
    abrir("cenas/menu.cena.toml")
  end
end
