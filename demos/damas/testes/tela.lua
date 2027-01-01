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
local function marcada(imagem)
  for _, uma in ipairs(motor.pecas()) do if uma.imagem == imagem then return true end end
  return false
end
local function nova(adversario, posicao, comeca)
  local brancas = comeca or 1
  motor.abre{escolhas = {adversario = adversario, nivel = 1, comeca = brancas}, jogo = posicao and {brancas = brancas, virado = brancas == 2, lances = draughts.record(draughts.new(posicao, 5))}}
  motor.passos(60)
end

-- Tudo parado: o que se vê é o que está na partida, peça por peça, sem sobra.
local function parado(o_que)
  motor.dedo(nil)
  for _ = 1, 8 do
    if motor.presa() == "pausa" then motor.botao("seguir", "pausa") end
    motor.passos(60)
  end
  if marcada("arte/escolhida.png") then motor.aperta("voltar") motor.passos(60) end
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
  confere(quantos() == 1 or marcada("arte/escolhida.png"), "não seguiu")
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

-- Uma coisa qualquer que a pessoa pode fazer agora. Devolve o nome dela, para dizer onde foi.
local function qualquer(agora)
  if motor.presa() == "pausa" then
    local qual = math.random(2) == 1 and "virar" or "seguir"
    motor.botao(qual, "pausa")
    return qual
  end
  if motor.presa() then return "fim" end
  local sorte = math.random(12)
  local moves = draughts.moves(agora)
  if sorte <= 6 and #moves > 0 then
    local move = moves[math.random(#moves)]
    local paths = ways.all(agora.board, move)
    local casa = ways.name(move.from)
    for _, parada in ipairs(paths[math.random(#paths)]) do
      if math.random(2) == 1 then motor.toca(em(casa)) motor.toca(em(ways.name(parada))) else motor.arrasta(em(casa), em(ways.name(parada))) end
      motor.passos(math.random(0, 25))
      casa = ways.name(parada)
    end
    return "lance " .. draughts.text(move)
  elseif sorte == 7 then motor.aperta("voltar") return "voltar"
  elseif sorte == 8 then motor.botao("desfazer", "placar") return "desfazer"
  elseif sorte == 9 then motor.botao("pausar", "placar") return "pausar"
  elseif sorte == 10 then motor.dedo(em(ways.name(math.random(32)))) motor.passos(math.random(0, 3)) return "encosta"
  elseif sorte == 11 then motor.dedo(nil) motor.passos(1) return "solta"
  end
  motor.toca(em(ways.name(math.random(32))))
  return "toca"
end

teste("partidas ao acaso, mexendo em tudo a qualquer passo", function()
  math.randomseed(71)
  local acabaram, feitos = 0, 0
  for volta = 1, 30 do
    nova(volta % 2 == 0 and CONTRA_MAQUINA or PESSOA, nil, volta % 4 < 2 and 1 or 2)
    local fez = {}
    for vez = 1, 60 do
      local agora = jogo()
      for _ = 1, math.random(4) do fez[#fez + 1] = qualquer(agora) motor.passos(math.random(0, 20)) end
      local onde = ("partida %d, vez %d, depois de %s"):format(volta, vez, table.concat(fez, ", ", math.max(1, #fez - 6)))
      agora = parado(onde)
      feitos = feitos + 1
      if motor.guardada().acabou then acabaram = acabaram + 1 break end
      -- e ela anda: a vez é da pessoa, e um lance possível se joga
      local antes, move = quantos(), draughts.moves(agora)[1]
      local brancas = motor.guardada().jogo.brancas == 1
      confere(volta % 2 == 1 or (agora.turn == 1) == brancas, onde .. ": a máquina parou")
      for _, parada in ipairs(ways.all(agora.board, move)[1]) do motor.toca(em(ways.name(move.from))) motor.toca(em(ways.name(parada))) motor.passos(60) end
      parado(onde .. ", e um lance")
      confere(quantos() > antes, onde .. ": não joga " .. draughts.text(move) .. ", e diz " .. tostring(motor.campo("aviso", "texto")))
      if motor.guardada().acabou then acabaram = acabaram + 1 break end
    end
  end
  diz(("%d conferências, e %d partidas até o fim"):format(feitos, acabaram))
end)
