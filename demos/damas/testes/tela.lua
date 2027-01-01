-- SPDX-License-Identifier: MIT
-- A tela das damas, jogada com um motor de mentira: cada botão, a tomada com mais de um caminho, e partidas ao acaso em que se mexe em tudo a qualquer passo.
local diz = dizer                                            -- o de verdade: o motor de mentira tem o dele
local motor = incluir("testes/apoio/motor.lua")
incluir("scripts/jogo.lua")
local tabuleiro = incluir("scripts/tabuleiro.lua")
local draughts, ways = incluir("regras/rules.lua"), incluir("regras/caminhos.lua")
local IMAGEM = {[1] = "arte/pedra-branca.png", [2] = "arte/dama-branca.png", [-1] = "arte/pedra-preta.png", [-2] = "arte/dama-preta.png"}
local CONTRA_MAQUINA, PESSOA = 1, 2

local function confere(certo, o_que) if not certo then error(o_que, 0) end end
local function jogo()
  coroutine.yield()
  local lido = draughts.replay(motor.guardada().jogo.lances)
  coroutine.yield()
  return lido
end
local function quantos() return #motor.guardada().jogo.lances - 2 end
local function em(casa) return tabuleiro.lugar(casa) end
local function nova(adversario, posicao, comeca, passos)
  local brancas = comeca or 1
  motor.abre{escolhas = {adversario = adversario, nivel = 1, comeca = brancas}, jogo = posicao and {brancas = brancas, virado = brancas == 2, lances = draughts.record(draughts.new(posicao, 5))}}
  motor.passos(passos or 60)
end

-- Tudo parado: o que se vê é o que está na partida, peça por peça, sem sobra.
local function parado(o_que)
  motor.larga()
  for _ = 1, 8 do
    if motor.presa() == "pausa" then motor.botao("seguir", "pausa") end
    motor.passos(60)
  end
  if motor.marcada("arte/escolhida.png") then motor.aperta("voltar") motor.passos(60) end
  local agora, vistas, esperadas = jogo(), 0, 0
  for _, uma in ipairs(motor.pecas()) do
    for at = 1, 32 do
      local lugar = em(ways.name(at))
      if uma.imagem == IMAGEM[agora.board[at]] and uma.em[1] == lugar[1] and uma.em[2] == lugar[2] and uma.inteira then vistas = vistas + 1 end
    end
    if uma.imagem:find("pedra") or uma.imagem:find("dama") then esperadas = esperadas + 1 end
  end
  local na_partida = 0
  for at = 1, 32 do if agora.board[at] ~= 0 then na_partida = na_partida + 1 end end
  confere(vistas == na_partida and esperadas == na_partida, ("%s: na partida há %d peças, na tela %d, e no lugar %d"):format(o_que, na_partida, esperadas, vistas))
  return agora
end

local function esta(imagem, casa)
  local lugar = em(casa)
  for _, uma in ipairs(motor.pecas()) do if uma.imagem == imagem and uma.em[1] == lugar[1] and uma.em[2] == lugar[2] then return true end end
  return false
end

teste("a partida congelada: desfazer enquanto a máquina pensa no primeiro lance não a cala", function()
  motor.abre{escolhas = {adversario = CONTRA_MAQUINA, nivel = 1, comeca = 2}}
  motor.passos(1)
  motor.aperta("voltar")
  motor.passos(200)
  confere(quantos() == 1, "a máquina não jogou")
end)

teste("desfazer enquanto ela pensa tira o lance da pessoa, e a resposta velha não chega", function()
  nova(CONTRA_MAQUINA)
  for _ = 1, 10 do
    motor.toca(em("c3")) motor.toca(em("d4")) motor.passos(18)
    confere(quantos() == 1, "o lance da pessoa: " .. quantos())
    motor.aperta("voltar")
    motor.passos(200)
    confere(quantos() == 0, "sobrou lance: " .. quantos())
  end
  parado("depois de desfazer")
end)

teste("desfazer e virar com a peça no dedo", function()
  for _, o_que in ipairs{"voltar", "virar"} do
    nova(PESSOA)
    motor.dedo(em("c3")) motor.passos(2)
    motor.dedo(em("d4")) motor.passos(2)
    if o_que == "voltar" then motor.aperta("voltar") else motor.botao("pausar", "placar") motor.botao("virar", "pausa") end
    motor.passos(5)
    parado(o_que)
    confere(quantos() == 0, o_que .. ": jogou sozinha")
  end
end)

teste("a volta inteira, que acaba onde começou, não deixa peça a mais", function()
  nova(PESSOA, "W:Wd2:Bc3,c5,e3,e5,h8")
  motor.toca(em("d2")) motor.toca(em("b4")) motor.passos(200)
  confere(quantos() == 1, "não jogou")
  parado("depois da volta")
  motor.aperta("voltar") motor.passos(100)
  parado("depois de desfazer a volta")
end)

teste("dois caminhos para a mesma casa: pede a próxima parada", function()
  nova(PESSOA, "W:WKa7:Bb2,e3,g5,b6")                        -- a7:d4:f2 e a7:c5:f2
  motor.toca(em("a7")) motor.toca(em("f2")) motor.passos(60)
  confere(quantos() == 0 and motor.campo("aviso", "texto") == "@jogo.escolha", "disse " .. tostring(motor.campo("aviso", "texto")))
  motor.arrasta(em("a7"), em("f2")) motor.passos(60)
  confere(quantos() == 0 and motor.campo("aviso", "texto") == "@jogo.escolha", "arrastando, disse " .. tostring(motor.campo("aviso", "texto")))
  motor.toca(em("c5")) motor.passos(200)
  confere(quantos() == 1 or motor.marcada("arte/escolhida.png"), "não seguiu")
end)

teste("a tomada em roda, que passa pela casa de onde saiu, joga-se parada por parada, e a próxima vale antes da mais adiante", function()
  local RODA = "B:Wf2,h2,Kc3,e3,c5,e5,g5,Kf6:BKf4,a5,Kg7"    -- f4 dá a volta por d2, b4 e d6, para os dois lados, e acaba em h6; ou sai dela em g3 e acaba em e1
  local inicio = draughts.new(RODA)
  local voltas = 0
  for _, lance in ipairs(draughts.moves(inicio)) do
    for _, caminho in ipairs(ways.all(inicio.board, lance)) do
      nova(PESSOA, RODA)
      motor.toca(em("f4"))
      for _, parada in ipairs(caminho) do
        if quantos() == 0 and not esta("arte/escolhida.png", ways.name(parada)) then motor.toca(em(ways.name(parada))) motor.passos(200) end
      end
      confere(quantos() == 1, "parou no meio de " .. draughts.text(lance) .. ", e diz " .. tostring(motor.campo("aviso", "texto")))
      confere(jogo().log[1].move.to == lance.to, "jogou outro lance: " .. draughts.text(lance))
      voltas = voltas + 1
    end
  end
  confere(voltas == 3, "são três voltas, e vieram " .. voltas)
  nova(PESSOA, RODA)
  motor.toca(em("f4")) motor.toca(em("d6")) motor.passos(200)  -- d6 é a próxima de uma e a terceira das outras
  confere(quantos() == 1 and jogo().log[1].move.to == ways.number("h6"), "a próxima parada não valeu primeiro")
end)

teste("a peça que não joga não fica escolhida, e a que estava continua", function()
  nova(PESSOA)
  motor.toca(em("a1"))
  confere(motor.campo("aviso", "texto") == "@jogo.porque_stuck|0" and not motor.marcada("arte/escolhida.png"), "a presa")
  motor.toca(em("c5"))
  confere(motor.campo("aviso", "texto") == "@jogo.escolha_uma", "sem escolhida, disse " .. tostring(motor.campo("aviso", "texto")))
  motor.toca(em("c3")) motor.toca(em("a1"))
  confere(esta("arte/escolhida.png", "c3"), "a que estava saiu")
  motor.toca(em("c5"))
  confere(motor.campo("aviso", "texto") == "@jogo.porque_far|0", "com escolhida, disse " .. tostring(motor.campo("aviso", "texto")))
end)

teste("cada recusa chega à tela com o motivo", function()
  nova(PESSOA, "W:Wa1,h4:Bb2,b4,g5,e7,c7")
  motor.toca(em("a1"))
  confere(motor.campo("aviso", "texto") == "@jogo.porque_most|3", "a peça: " .. tostring(motor.campo("aviso", "texto")))
end)

teste("o botão que pausa no fim, e virar dali", function()
  nova(PESSOA, "W:Wc3:Bd4")
  motor.toca(em("c3")) motor.toca(em("e5")) motor.passos(200)
  confere(motor.presa() == "fim" and motor.guardada().acabou, "não acabou")
  confere(motor.campo("desfazer", "ativo") == false, "a partida que acabou ainda se desfaz")
  motor.botao("pausar", "fim")
  motor.botao("virar", "pausa")
  motor.passos(20)
  confere(motor.presa() == "fim" and motor.guardada().jogo.virado, "virar no fim")
end)

teste("desfazer com o dedo já na tela: ele não joga enquanto as peças voltam", function()
  nova(CONTRA_MAQUINA, "W:Wa1,b2,c3:Bb8,h8")
  motor.toca(em("c3")) motor.toca(em("d4")) motor.passos(200)
  confere(quantos() == 2, "a máquina não respondeu")
  motor.dedo(em("b2")) motor.passos(2)                        -- encostou, e ainda não andou
  motor.aperta("voltar")
  motor.dedo(em("c3")) motor.passos(2)
  motor.dedo(nil) motor.passos(200)
  parado("depois de desfazer")
  confere(quantos() == 0, "jogou: " .. quantos())
end)

teste("o toque com a peça no ar a faz chegar, e não escolhe outra", function()
  nova(PESSOA)
  motor.toca(em("c3")) motor.toca(em("d4")) motor.passos(3)
  confere(motor.anda(), "a peça já chegou")
  motor.toca(em("d4"))                                        -- encosta e solta; sozinha, ela levaria mais dez passos
  confere(not motor.anda() and esta("arte/pedra-branca.png", "d4"), "o toque não apressou")
  motor.passos(5)
  confere(not motor.marcada("arte/escolhida.png"), "escolheu")
end)

teste("o dedo que encosta com a peça no ar, e só sai depois que ela chega, não escolhe outra", function()
  nova(PESSOA)
  motor.arrasta(em("c3"), em("c5"))                         -- ela não chega lá, e volta para casa
  confere(motor.anda(), "não voltou")
  motor.dedo(em("e3")) motor.passos(20)
  confere(not motor.anda(), "ainda anda")
  motor.dedo(nil) motor.passos(5)
  confere(esta("arte/escolhida.png", "c3"), "trocou a escolhida")
  motor.toca(em("e3"))
  confere(esta("arte/escolhida.png", "e3"), "o toque seguinte não escolhe")
end)

-- ---- ao acaso ----
local ESPECIAIS = {"W:Wd2:Bc3,c5,e3,e5,h8", "W:WKa7:Bb2,e3,g5,b6", "W:Wa1,h4:Bb2,b4,g5,e7,c7"}  -- a volta inteira, dois caminhos, e duas tomadas em série
-- Uma posição sorteada, com damas dos dois lados e, duas vezes em três, com uma tomada de mais de uma peça.
local function sorteada(volta)
  if volta % 5 == 0 then return ESPECIAIS[math.random(#ESPECIAIS)] end
  while true do
    local livres, lados = {}, {{}, {}}
    for at = 1, 32 do livres[at] = at end
    for lado = 1, 2 do
      for i = 1, math.random(3, 7) do
        local at = table.remove(livres, math.random(#livres))
        local dama = i == 1 or at > 28 or at < 5             -- nas pontas só dama, que pedra ali já teria virado
        lados[lado][i] = (dama and "K" or "") .. ways.name(at)
      end
    end
    local posicao = "W:W" .. table.concat(lados[1], ",") .. ":B" .. table.concat(lados[2], ",")
    local lances = draughts.moves(draughts.new(posicao))
    if #lances > 0 and (volta % 3 == 0 or lances.most > 1) then return posicao end
    coroutine.yield()
  end
end

-- Os gestos de um lance possível, tocando ou arrastando a cada parada; ou um gesto à toa.
local function pede()
  local agora = jogo()
  local lances = draughts.moves(agora)
  if math.random(5) == 1 or #lances == 0 then
    motor.gesto(em(ways.name(math.random(32))), math.random(2) == 1 and em(ways.name(math.random(32))) or nil)
    return "à toa"
  end
  local lance = lances[math.random(#lances)]
  local voltas = ways.all(agora.board, lance)
  local casa, arrasta = ways.name(lance.from), math.random(2) == 1
  if not arrasta then motor.gesto(em(casa)) end
  for _, parada in ipairs(voltas[math.random(#voltas)]) do
    parada = ways.name(parada)
    motor.gesto(em(arrasta and casa or parada), em(parada))
    casa = parada
  end
  return (arrasta and "arrasta " or "toca ") .. draughts.text(lance)
end

-- Um passo: a mão faz uma parte do gesto e, às vezes, outra coisa vem no meio dele.
local function passo_ao_acaso()
  if motor.presa() == "pausa" then
    local qual = math.random(2) == 1 and "virar" or "seguir"
    motor.botao(qual, "pausa")
    return qual
  end
  local fez
  local sorte = math.random(60)
  if motor.presa() then return "fim"
  elseif sorte == 1 then fez = "voltar" motor.aperta("voltar")
  elseif sorte == 2 then fez = "desfazer" motor.botao("desfazer", "placar")
  elseif sorte == 3 then fez = "pausar" motor.botao("pausar", "placar") return fez
  elseif sorte < 16 and motor.parada() then fez = pede() end
  motor.mexe()
  return fez
end

teste("partidas ao acaso: aperta, move e solta, com desfazer, pausar e virar no meio", function()
  math.randomseed(71)
  local acabaram, feitos = 0, 0
  for volta = 1, 60 do
    local contra = volta % 2 == 0
    nova(contra and CONTRA_MAQUINA or PESSOA, volta % 4 > 0 and sorteada(volta) or nil, math.random(2), 0)
    local fez = {"abriu"}
    for vez = 1, 12 do
      for _ = 1, math.random(5, 90) do fez[#fez + 1] = passo_ao_acaso() end
      local onde = ("partida %d, vez %d, depois de %s"):format(volta, vez, table.concat(fez, ", ", math.max(1, #fez - 6)))
      local agora = parado(onde)
      feitos = feitos + 1
      if motor.guardada().acabou then acabaram = acabaram + 1 break end
      -- e ela anda: a vez é da pessoa, e um lance possível se joga
      local antes, move = quantos(), draughts.moves(agora)[1]
      confere(not contra or (agora.turn == 1) == (motor.guardada().jogo.brancas == 1), onde .. ": a máquina parou")
      motor.toca(em(ways.name(move.from)))
      for _, parada in ipairs(ways.all(agora.board, move)[1]) do motor.toca(em(ways.name(parada))) motor.passos(60) end
      parado(onde .. ", e um lance")
      confere(quantos() > antes, onde .. ": não joga " .. draughts.text(move) .. ", e diz " .. tostring(motor.campo("aviso", "texto")))
      if motor.guardada().acabou then acabaram = acabaram + 1 break end
    end
  end
  diz(("%d conferências, e %d partidas até o fim"):format(feitos, acabaram))
end)
