-- SPDX-License-Identifier: MIT
-- A tela do dominó, jogada com um motor de mentira: partidas ao acaso em que se pausa, sai e reabre em qualquer passo, e a mão dos outros que nunca aparece.
local motor = incluir("testes/apoio/motor.lua")
local rules, caminho, arranja = incluir("regras/rules.lua"), incluir("scripts/caminho.lua"), incluir("scripts/arranjo.lua")

local function confere(certo, o_que) if not certo then error(o_que, 0) end end
local function estado() return motor.guardada().jogo.estado end
local function nova(modo, nivel) motor.entradas = {} motor.abre{escolhas = {modo = modo, nivel = nivel}} end
local function da_mao(numero) return numero // 10 >= numero % 10 and numero or numero % 10 * 10 + numero // 10 end

-- Nenhuma peça da cena diz uma pedra dos outros, pelo nome ou pelo pedaço da folha, e a máquina só recebe o que vê quem ela joga.
local function escondida(onde)
  local agora = estado()
  if agora.phase ~= "playing" then return end
  local deles = {}
  for quem = 2, #agora.hands do for _, pedra in ipairs(agora.hands[quem]) do deles[pedra] = true end end
  for nome, uma in pairs(motor.pecas()) do
    confere(not deles[tonumber(nome:match("^pedra%-(%d+)$"))], onde .. ": a cena tem a peça " .. nome)
    confere(not nome:find("^verso") or uma["imagem.arquivo"] == "arte/verso.png", onde .. ": " .. nome .. " está aberta")
  end
  for _, entrada in ipairs(motor.entradas) do
    for campo in pairs(entrada) do confere(campo == "visao" or campo == "nivel" or campo == "semente", onde .. ": a máquina recebeu " .. campo) end
    for campo in pairs(entrada.visao) do confere(campo ~= "hands" and campo ~= "seed" and campo ~= "machine_seed", onde .. ": a visão tem " .. campo) end
  end
  motor.entradas = {}
end

-- Quanto da peça se vê, na largura, sem a beira vazia da imagem; nada, se ela não é da mesa ou está apagada.
local function largura_visivel(nome, uma)
  local arquivo, tamanho = uma["imagem.arquivo"], uma["imagem.tamanho"]
  if uma["imagem.visivel"] == false then return nil end
  if arquivo == "arte/ponta.png" then return 80 end
  if nome == "vez" then return 72 end
  if nome:find("^lugar") or arquivo == "arte/verso.png" then return tamanho[uma.giro % 180 == 90 and 2 or 1] end
  if nome:find("^pedra") or nome:find("^verso") then return uma.giro % 180 == 90 and tamanho[2] * 84 / 92 or tamanho[1] * 168 / 176 end
end

-- Tudo parado: a mesa e a sua mão estão na tela, cada pedra no seu lugar, e a tela que prende é a que o estado pede.
local function parado(onde)
  if motor.presa() == "pausa" then motor.botao("seguir", "pausa") end
  motor.dedo(nil)
  for _ = 1, 40 do                                           -- as máquinas jogam até ser a vez da pessoa
    motor.passos(60)
    local agora = estado()
    if motor.presa() or agora.turn == 1 and agora.phase == "playing" then break end
  end
  motor.passos(150)                                          -- o balão de quem passou ainda some, e só então a tela abre
  escondida(onde)
  local guardado = motor.guardada().jogo
  local agora, pecas = guardado.estado, motor.pecas()
  local lugares = caminho.lugares(agora.line, guardado.esquerda, arranja(motor.janela[1], motor.janela[2], medida_da_tela()).mesa)
  for i, numero in ipairs(agora.line) do
    local uma = pecas["pedra-" .. da_mao(numero)]
    confere(uma and math.abs(uma.em[1] - lugares[i].x) < 0.01 and math.abs(uma.em[2] - lugares[i].y + 57) < 0.01, onde .. ": a pedra " .. numero .. " não está no lugar")
  end
  for _, pedra in ipairs(agora.hands[1]) do confere(pecas["pedra-" .. pedra] and pecas["pedra-" .. pedra].em[2] > 200, onde .. ": a pedra " .. pedra .. " da mão não aparece") end
  for nome, uma in pairs(motor.janela[1] == 640 and pecas or {}) do  -- numa janela de 640 por 360, depois de 377 só cabe o que está entre as caixas
    local corpo = largura_visivel(nome, uma)
    confere(not corpo or math.abs(uma.em[1]) + corpo / 2 <= 377 or uma.em[2] >= -162 and uma.em[2] <= 221, onde .. ": " .. nome .. " fica atrás de uma caixa")
  end
  local pede = agora.phase == "round_over" and "rodada" or agora.phase == "match_over" and "fim" or not rules.moves(agora.hands[1], agora.line, agora.round)[1].tile and "passe" or nil
  confere(agora.phase ~= "playing" or agora.turn == 1, onde .. ": a máquina parou de jogar")
  confere(motor.presa() == pede, onde .. ": a tela é " .. tostring(motor.presa()) .. ", e devia ser " .. tostring(pede))
end

local function toca_pedra(pedra) local uma = motor.pecas()["pedra-" .. pedra] if uma then motor.toca(uma.em) end end

-- Uma coisa qualquer que a pessoa pode fazer agora.
local function qualquer()
  local sorte, tela = math.random(12), motor.presa()
  if sorte == 1 then motor.abre() return "sai e reabre" end
  if tela == "pausa" then motor.botao("seguir", "pausa") return "segue" end
  if tela == "fim" then return "fim" end
  if sorte == 2 or tela and sorte == 3 then motor.botao("pausar", tela or "placar") return "pausa" end
  if tela == "passe" then motor.botao("passar", tela) return "passa" end
  if tela == "rodada" then motor.botao("proxima", tela) return "próxima" end
  if sorte == 3 then motor.aperta("voltar") return "volta" end
  if sorte == 4 then motor.toca({math.random(-360, 360), math.random(-360, 360)}) return "toca à toa" end
  if sorte == 5 and math.random(4) == 1 then motor.janela = motor.janela[1] == 640 and {1280, 720} or {640, 360} return "muda a janela" end
  if sorte == 5 then motor.passos(math.random(1, 40)) return "espera" end
  local mao = estado().hands[1]
  if #mao > 0 then toca_pedra(mao[math.random(#mao)]) end
  for nome, uma in pairs(motor.pecas()) do
    if nome:find("^peca") and uma["imagem.arquivo"] == "arte/ponta.png" and math.random(2) == 1 then motor.toca(uma.em) return "escolhe a ponta" end
  end
  return "joga"
end

teste("partidas ao acaso, em que se pausa, sai e reabre em qualquer passo", function()
  math.randomseed(518)
  local mexidas, telas = 0, {}
  for partida = 1, 12 do
    nova(partida % 4 + 1, partida % 3 == 0 and 2 or 1)
    for vez = 1, 2000 do
      local onde = "partida " .. partida .. ", vez " .. vez .. ", " .. qualquer()
      mexidas = mexidas + 1
      if motor.presa() then telas[motor.presa()] = true end
      escondida(onde)
      motor.passos(math.random(0, 30))
      if vez % 9 == 0 then parado(onde) end
      if motor.guardada().acabou then parado(onde) break end
      coroutine.yield()
    end
    confere(motor.guardada().acabou and motor.presa() == "fim", "a partida " .. partida .. " não chegou ao fim")
  end
  for _, tela in ipairs({"pausa", "passe", "rodada"}) do confere(telas[tela], "nenhuma partida passou pela tela " .. tela) end
  confere(mexidas > 500, "foram só " .. mexidas .. " mexidas")
end)

teste("pausar no passe e no fim da rodada não joga, e reabrir ali devolve a mesma tela", function()
  math.randomseed(7)
  local vistas, modo = {}, 1
  nova(modo, 1)
  for _ = 1, 400 do
    parado("parado")
    local tela = motor.presa()
    if tela == "fim" then modo = modo % 4 + 1 nova(modo, 1) tela = nil end
    if tela then
      local antes = estado()
      motor.botao("pausar", tela) motor.botao("seguir", "pausa")
      confere(motor.presa() == tela and #estado().line == #antes.line and estado().turn == antes.turn and estado().round == antes.round, "pausar em " .. tela .. " mexeu no jogo")
      motor.abre() parado("reaberto em " .. tela)
      confere(motor.presa() == tela and estado().passes == antes.passes, "reabrir em " .. tela .. " deu em " .. tostring(motor.presa()))
      vistas[tela] = (vistas[tela] or 0) + 1
      motor.botao(tela == "passe" and "passar" or "proxima", tela)
      motor.passos(5)
      confere(motor.presa() ~= tela or #estado().hands[1] > #antes.hands[1], tela .. ": o botão não fez nada")
    else
      for _, lance in ipairs(rules.moves(estado().hands[1], estado().line, estado().round)) do toca_pedra(lance.tile) motor.passos(30) break end
      for nome, uma in pairs(motor.pecas()) do if nome:find("^peca") and uma["imagem.arquivo"] == "arte/ponta.png" then motor.toca(uma.em) break end end
    end
    coroutine.yield()
    if (vistas.passe or 0) > 5 and (vistas.rodada or 0) > 5 then return end
  end
  error("viu poucas telas: " .. (vistas.passe or 0) .. " passes e " .. (vistas.rodada or 0) .. " rodadas", 0)
end)

teste("o nome de quem joga no meio da frase vai em letra minúscula", function()
  math.randomseed(7)
  nova(1, 1)
  for tipo, nome in pairs({blocked = "jogo.voce_no_meio", simple = "jogo.voce"}) do
    local partida = motor.guardada()
    partida.jogo.estado.phase = "round_over"
    partida.jogo.estado.result = {kind = tipo, player = 1, side = 1, points = 1, pips = {1, 2, 10, 3}}
    motor.abre(partida) motor.passos(60)
    local diz = motor.campo("rodada", "texto", "rodada")
    confere(diz:match("^[^\n]+") == "rodada." .. tipo .. "|" .. nome, "a rodada diz " .. tostring(diz))
  end
end)
