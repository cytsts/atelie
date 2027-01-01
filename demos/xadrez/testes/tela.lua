-- SPDX-License-Identifier: MIT
-- A tela do xadrez, jogada com um motor de mentira: cada botão de cada tela, os textos que não se abrem, e partidas ao acaso em que se mexe em tudo a qualquer passo.
local diz = dizer                                            -- o de verdade: o motor de mentira tem o dele
local motor = incluir("testes/apoio/motor.lua")
incluir("scripts/jogo.lua")
local tabuleiro = incluir("scripts/tabuleiro.lua")
local Chess = incluir("regras/notation.lua")
local PECAS = {"peao", "cavalo", "bispo", "torre", "dama", "rei"}
local CONTRA_MAQUINA, PESSOA = 1, 2
local DE_FORA = "partidas/abrir.txt"

local function confere(certo, o_que) if not certo then error(o_que, 0) end end
local function jogo()
  coroutine.yield()
  local lido = Chess.load(motor.guardada().jogo.salvo)
  coroutine.yield()
  return lido
end
local function quantos() return #motor.guardada().jogo.salvo.moves end
local function em(casa) return tabuleiro.lugar(casa) end
local function marcada(imagem)
  for _, uma in ipairs(motor.pecas()) do if uma.imagem == imagem then return true end end
  return false
end
local function nova(adversario, posicao, comeca)
  local brancas = comeca or 1
  motor.abre{escolhas = {adversario = adversario, nivel = 1, comeca = brancas},
    jogo = posicao and {brancas = brancas, virado = brancas == 2, escritos = {}, salvo = Chess.save(Chess.read_position(posicao))}}
  motor.passos(60)
end

-- Tudo parado: o que se vê é o que está na partida, peça por peça, sem sobra.
local function parado(o_que)
  motor.dedo(nil)
  for _ = 1, 8 do
    local tela = motor.presa()
    if tela == "pausa" then motor.botao("seguir", tela)
    elseif tela == "trocar" then motor.botao("ficar", tela)
    elseif tela == "partida" then motor.botao("fechar", tela)
    elseif tela == "promocao" then motor.botao("dama", tela) end
    motor.passos(60)
  end
  if marcada("arte/escolhida.png") then motor.aperta("voltar") motor.passos(60) end
  local agora, no_lugar, na_tela, na_partida = jogo(), 0, 0, 0
  for _, uma in ipairs(motor.pecas()) do
    if uma.imagem:find("%-branco") or uma.imagem:find("%-preto") then na_tela = na_tela + 1 end
    for _, at in ipairs(Chess.squares) do
      local peca, lugar = agora.board[at], em(Chess.name(at))
      if peca ~= 0 and uma.inteira and uma.imagem == ("arte/%s-%s.png"):format(PECAS[math.abs(peca)], peca > 0 and "branco" or "preto") and uma.em[1] == lugar[1] and uma.em[2] == lugar[2] then
        no_lugar = no_lugar + 1
      end
    end
  end
  for _, at in ipairs(Chess.squares) do if agora.board[at] ~= 0 then na_partida = na_partida + 1 end end
  confere(no_lugar == na_partida and na_tela == na_partida, ("%s: na partida há %d peças, na tela %d, e no lugar %d"):format(o_que, na_partida, na_tela, no_lugar))
  confere(#motor.guardada().jogo.escritos == agora.count, o_que .. ": os lances escritos não são os da partida")
  return agora
end

local function joga(lance) motor.toca(em(lance:sub(1, 2))) motor.toca(em(lance:sub(3, 4))) motor.passos(80) end
local function texto()                                       -- da pausa à partida em texto
  motor.botao("pausar", motor.presa() or "placar")
  motor.botao("texto", "pausa")
  motor.passos(80)
  confere(motor.presa() == "partida", "a partida em texto não abriu: " .. tostring(motor.presa()))
end

teste("desfazer enquanto a máquina pensa tira o lance da pessoa, e a resposta velha não chega", function()
  nova(CONTRA_MAQUINA)
  for _ = 1, 10 do
    motor.toca(em("e2")) motor.toca(em("e4")) motor.passos(18)
    confere(quantos() == 1, "o lance da pessoa: " .. quantos())
    motor.aperta("voltar")
    motor.passos(200)
    confere(quantos() == 0, "sobrou lance: " .. quantos())
  end
  nova(CONTRA_MAQUINA, nil, 2)
  motor.aperta("voltar")
  motor.passos(200)
  confere(quantos() == 1, "a máquina não abriu a partida")
end)

teste("desfazer e virar com a peça no dedo", function()
  for _, o_que in ipairs{"voltar", "virar", "texto"} do
    nova(PESSOA)
    motor.dedo(em("e2")) motor.passos(2)
    motor.dedo(em("e4")) motor.passos(2)
    if o_que == "voltar" then motor.aperta("voltar") elseif o_que == "virar" then motor.botao("pausar", "placar") motor.botao("virar", "pausa") else texto() motor.botao("fechar", "partida") end
    motor.passos(5)
    parado(o_que)
    confere(quantos() == (o_que == "texto" and 1 or 0), o_que .. ": " .. quantos() .. " lances")  -- na volta do texto, o dedo ainda leva a peça
  end
end)

teste("cada botão da promoção", function()
  for botao, escrito in pairs{dama = "a8=Q+", torre = "a8=R+", bispo = "a8=B", cavalo = "a8=N", voltar = false} do
    nova(PESSOA, "7k/P6p/8/8/8/8/8/K7 w - - 0 1")
    joga("a7a8")
    confere(motor.presa() == "promocao", "não perguntou")
    motor.botao("pausar", "promocao")
    motor.botao("seguir", "pausa")
    confere(motor.presa() == "promocao" and quantos() == 0, "a pausa decidiu")
    motor.botao("pausar", "promocao")
    motor.botao("virar", "pausa")
    motor.passos(20)
    confere(motor.presa() == "promocao" and motor.guardada().jogo.virado, "virar não voltou à pergunta")
    motor.abre(motor.guardada())                             -- sair e voltar
    motor.passos(60)
    confere(motor.presa() == "promocao", "reabrir perdeu a pergunta")
    motor.botao(botao, "promocao")
    motor.passos(100)
    parado(botao)
    confere((motor.guardada().jogo.escritos[1] or false) == escrito, botao .. ": " .. tostring(motor.guardada().jogo.escritos[1]))
  end
end)

teste("cada botão da partida em texto, no meio e no fim", function()
  motor.texto[DE_FORA] = "1. e4 a6 2. e5 d5 *"
  for _, lances in ipairs{{"e2e4"}, {"f2f3", "e7e5", "g2g4", "d8h4"}} do
    local acaba = #lances == 4
    local function comeca() nova(PESSOA) for _, lance in ipairs(lances) do joga(lance) end motor.passos(60) texto() end
    comeca() motor.botao("guardar", "partida")
    confere(motor.campo("feito", "texto") == "@partida.guardada" and motor.guardada(1).pgn:find("1. " .. (acaba and "f3" or "e4"), 1, true), "não guardou")
    motor.botao("fechar", "partida") motor.passos(20)
    confere(motor.presa() == (acaba and "fim" or nil) and quantos() == #lances, "fechar: " .. tostring(motor.presa()))
    for botao, vieram in pairs{abrir = #lances, ["de-fora"] = 4} do
      comeca() motor.botao(botao, "partida")
      if not acaba then
        confere(motor.presa() == "trocar", "não perguntou antes de trocar")
        motor.botao("ficar", "trocar")
        confere(motor.presa() == "partida", "ficar não voltou")
        motor.botao(botao, "partida") motor.botao("pausar", "trocar") motor.botao("seguir", "pausa")
        confere(motor.presa() == "trocar" and quantos() == #lances, "a pausa decidiu")
        motor.botao("trocar", "trocar")
      end
      motor.passos(100)
      parado(botao)
      confere(quantos() == vieram, botao .. ": vieram " .. quantos())
    end
  end
end)

teste("o texto que não se abre é recusado com o motivo, e a partida continua", function()
  for que, ruim in pairs{falta = false, vazio = "", bytes = "1. \xC3", ["palavra enorme"] = "1. " .. ("é|\n"):rep(3):gsub("\n", "") .. ("x"):rep(5000) .. " *", posicao = "9/8/8 w - - 0 1", letra = "éééé/8"} do
    motor.texto[DE_FORA] = ruim or nil
    nova(PESSOA) joga("e2e4") texto()
    motor.botao("de-fora", "partida") motor.botao("trocar", "trocar")
    motor.passos(60)
    local disse = tostring(motor.campo("aviso", "texto"))
    confere(disse:find("^@partida.nao_deu|[^|]+$") and utf8.len(disse) < 160, que .. ": disse " .. disse)
    parado(que)
    joga("e7e5")
    confere(quantos() == 2, que .. ": a partida parou")
  end
end)

teste("o botão que pausa no fim, e virar dali", function()
  nova(PESSOA)
  for _, lance in ipairs{"f2f3", "e7e5", "g2g4", "d8h4"} do joga(lance) end
  motor.passos(60)
  confere(motor.presa() == "fim" and motor.guardada().acabou, "não acabou")
  confere(motor.campo("desfazer", "ativo") == false, "a partida que acabou ainda se desfaz")
  motor.botao("pausar", "fim")
  motor.botao("virar", "pausa")
  motor.passos(20)
  confere(motor.presa() == "fim" and motor.guardada().jogo.virado, "virar no fim")
end)

-- Uma coisa qualquer que a pessoa pode fazer agora. Devolve o nome dela, para dizer onde foi.
local BOTOES = {pausa = {"seguir", "virar", "texto"}, promocao = {"dama", "cavalo", "voltar", "pausar"}, partida = {"guardar", "abrir", "de-fora", "fechar", "pausar"}, trocar = {"ficar", "ficar", "trocar", "pausar"}}
local function qualquer(agora)
  local tela = motor.presa()
  if tela == "fim" then return "fim" end
  if tela then
    local qual = BOTOES[tela][math.random(#BOTOES[tela])]
    motor.botao(qual, tela)
    return tela .. ":" .. qual
  end
  local sorte, moves = math.random(13), Chess.moves(agora)
  if sorte <= 7 and #moves > 0 then
    local from, to = Chess.parts(moves[math.random(#moves)])
    local de, para = em(Chess.name(from)), em(Chess.name(to))
    if math.random(2) == 1 then motor.toca(de) motor.toca(para) else motor.arrasta(de, para) end
    return "lance " .. Chess.name(from) .. Chess.name(to)
  elseif sorte == 8 then motor.aperta("voltar") return "voltar"
  elseif sorte == 9 then motor.botao("desfazer", "placar") return "desfazer"
  elseif sorte == 10 then motor.botao("pausar", "placar") return "pausar"
  elseif sorte == 11 then motor.dedo(em(Chess.name(Chess.squares[math.random(64)]))) motor.passos(math.random(0, 3)) return "encosta"
  elseif sorte == 12 then motor.dedo(nil) motor.passos(1) return "solta"
  end
  motor.toca(em(Chess.name(Chess.squares[math.random(64)])))
  return "toca"
end

teste("partidas ao acaso, mexendo em tudo a qualquer passo", function()
  math.randomseed(71)
  motor.texto[DE_FORA] = "4k3/P6p/8/8/8/8/p6P/4K3 w - - 0 1" -- com promoção à mão
  local acabaram, feitos = 0, 0
  for volta = 1, 24 do
    nova(volta % 2 == 0 and CONTRA_MAQUINA or PESSOA, volta % 3 == 0 and motor.texto[DE_FORA] or nil, volta % 4 < 2 and 1 or 2)
    local fez = {}
    for vez = 1, 40 do
      local agora = jogo()
      for _ = 1, math.random(4) do fez[#fez + 1] = qualquer(agora) motor.passos(math.random(0, 20)) end
      local onde = ("partida %d, vez %d, depois de %s"):format(volta, vez, table.concat(fez, ", ", math.max(1, #fez - 6)))
      agora = parado(onde)
      feitos = feitos + 1
      if motor.guardada().acabou then acabaram = acabaram + 1 break end
      -- e ela anda: a vez é da pessoa, e um lance possível se joga
      local antes, brancas = quantos(), motor.guardada().jogo.brancas == 1
      confere(volta % 2 == 1 or (agora.turn == 1) == brancas, onde .. ": a máquina parou")
      local from, to = Chess.parts(Chess.moves(agora)[1])
      joga(Chess.name(from) .. Chess.name(to))
      parado(onde .. ", e um lance")
      confere(quantos() > antes, onde .. ": não joga, e diz " .. tostring(motor.campo("aviso", "texto")))
      if motor.guardada().acabou then acabaram = acabaram + 1 break end
    end
  end
  diz(("%d conferências, e %d partidas até o fim"):format(feitos, acabaram))
end)
