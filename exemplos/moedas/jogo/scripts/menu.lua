-- SPDX-License-Identifier: MIT
-- O menu: começar, continuar a partida guardada, opções e sair.
local regras = incluir("regras/partida.lua")
local FASE = "cenas/fase.cena.toml"

function comeco()
  musica("musicas/passeio.wav")
  abrir_tela("menu")
  local jogo = recuperar()
  if jogo and not regras.ganhou(jogo) then
    mudar_na_tela("guardada", "texto", "@menu.guardada|" .. #jogo.moedas .. "|" .. regras.total)
    mudar_na_tela("guardada", "visivel", true)
  else
    mudar_na_tela("continuar", "ativo", false)           -- o foco passa para Jogar
  end
end

function acionou(nome)
  tocar("sons/clique.wav")
  if nome == "jogar" then
    guardar(regras.nova())
    abrir(FASE)
  elseif nome == "continuar" then
    abrir(FASE)
  elseif nome == "opcoes" then
    abrir_opcoes()
  elseif nome == "sair" then
    fechar_jogo()
  end
end
