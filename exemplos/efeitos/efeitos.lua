-- SPDX-License-Identifier: MIT
-- Um de cada efeito, em quinze segundos, e de novo. Os segundos do roteiro são os das fotos que main.cpp tira.
local heroi, bicho, carta
local tempo, proximo = 0, 1
local Verso, Frente, Chefe = {0, 32, 24, 32}, {24, 32, 24, 32}, {32, 0, 32, 32}

local roteiro = {
  {0.5, "deslizar: o herói ataca e volta", function()
    local ida = deslizar{peca = heroi, em = {30, 40}, segundos = 0.5, curva = "comeco-suave", aviso = "chegou"}
    deslizar{peca = heroi, em = {-90, 40}, segundos = 0.5, depois = ida}
  end},
  {2.5, "rodar e crescer: o bicho pula, com mola", function()
    rodar(bicho, 360, 0.8)
    local maior = crescer{peca = bicho, escala = 1.6, segundos = 0.4, curva = "mola"}
    crescer{peca = bicho, escala = 1, segundos = 0.4, depois = maior}
  end},
  {4, "virar: a carta mostra a frente", function() virar(carta, Frente, 0.6) end},
  {5, "virar de novo", function() virar(carta, Verso, 0.6) end},
  {6, "colorir e opacidade: o bicho fica roxo e some", function()
    colorir(bicho, {0.7, 0.4, 1}, 0.4)
    opacidade{peca = bicho, quanto = 0.15, segundos = 0.8}
  end},
  {7, "e volta", function() colorir(bicho, {1, 1, 1}, 0.4) opacidade(bicho, 1, 0.4) end},
  {8, "tom: anoitece", function() tom({0.35, 0.4, 0.8}, 1) end},
  {9.5, "chuva", function() chuva(0.8, 1) end},
  {12, "para de chover, e amanhece", function() chuva(0, 0.5) tom({1, 1, 1}, 1) end},
  {13.2, "escurecer: fecha e abre", function()
    local fechou = escurecer(1, 0.6)
    escurecer{quanto = 0, segundos = 0.6, depois = fechou}
  end},
}

function comeco()
  heroi = criar{nome = "Herói", em = {-90, 40}}
  mudar(heroi, "imagem.pedaco", {0, 0, 32, 32})
  bicho = criar{nome = "Bicho", em = {60, 40}}
  mudar(bicho, "imagem.pedaco", Chefe)
  carta = criar{nome = "Carta", em = {0, -40}}
  mudar(carta, "imagem.pedaco", Verso)
end

function chegou()                                          -- o herói alcançou o bicho: o golpe, a tela que treme e a poeira
  golpe{folha = "corte", onde = bicho, escala = 1.5}
  poeira({30, 54}, 24)
end

function aviso(nome)                                       -- o quadro marcado da folha do golpe
  if nome == "acertou" then tremer(5, 0.5) end
end

function apressar_tudo()                                   -- a tecla P
  apressar_movimento()
end

function passo(segundos)
  tempo = tempo + segundos
  local cada = roteiro[proximo]
  if cada and tempo >= cada[1] then
    dizer(cada[2])
    cada[3]()
    proximo = proximo + 1
  elseif tempo >= 15 then
    tempo, proximo = 0, 1
  end
end
