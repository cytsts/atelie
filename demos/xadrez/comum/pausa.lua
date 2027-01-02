-- SPDX-License-Identifier: MIT
-- A pausa e o fim de toda demo. É o script de uma peça sem imagem da cena do jogo. Igual em todas: não mude aqui.
-- Esc e Start pausam, e também o botão `pausar`. O jogo abre a tela `fim`; quem atende os botões dela é este arquivo.
-- Sair para o menu não guarda nada: volta-se ao que scripts/jogo.lua guardou por último. No jogo de mesa, é a última jogada; no de ação, o último ponto em que ele guarda.
local nova = incluir("comum/partida.lua")

function comeco()                                            -- a cena abre aos poucos
  local fechado = escurecer(1, 0)
  escurecer{quanto = 0, segundos = 0.3, depois = fechado}
end

function pausa()
  abrir_tela("pausa")
end

function acionou(nome, valor, tela)
  if nome == "pausar" then
    tocar("som/clique.wav")
    pausa()
  elseif tela ~= "pausa" and tela ~= "fim" and tela ~= nova.aviso then
    return
  elseif nome == "seguir" then
    tocar("som/clique.wav")
    fechar_tela("pausa")
  elseif nome == "opcoes" then
    tocar("som/clique.wav")
    abrir_opcoes()
  elseif nome == "de-novo" then                              -- outra, com as mesmas escolhas e o mesmo placar
    tocar("som/clique.wav")
    local antes = recuperar() or {}
    nova.abre({escolhas = antes.escolhas, placar = antes.placar, sempre = antes.sempre})
  elseif nome == "entendi" then
    tocar("som/clique.wav")
    fechar_tela(nova.aviso)
  elseif nome == "menu" then
    tocar("som/clique.wav")
    abrir("cenas/menu.cena.toml")
  end
end
