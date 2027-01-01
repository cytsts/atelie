-- SPDX-License-Identifier: MIT
-- A tela do Pong, jogada com um motor de mentira: quem manda em cada raquete, e partidas ao acaso em que se pausa, sai e reabre em qualquer passo.
local motor = incluir("testes/apoio/motor.lua")
local recording = incluir("regras/recording.lua")
local common = incluir("testes/apoio/common.lua")
local MAQUINA, PESSOA = 1, 2

local function confere(certo, o_que) if not certo then error(o_que, 0) end end
local function nova(adversario) motor.abre{escolhas = {adversario = adversario, nivel = 1, pontos = 1}} end
local function altura(lado) return motor.pecas()["raquete-" .. lado].em[2] end

teste("em dois, o mouse é sempre da direita, também apertado e vindo de cima do botão da pausa", function()
  nova(PESSOA)
  motor.rato({400, 0}) motor.passos(5)
  motor.rato({400, 200}, true) motor.passos(5)
  confere(altura(2) > 0, "o mouse não levou a raquete da direita")
  motor.rato(nil) motor.passos(3)                            -- por cima do botão da pausa, o mouse some
  motor.rato({-500, -200}, true) motor.passos(60)            -- e reaparece longe, já apertado
  confere(altura(1) == 0, "o mouse apertado virou dedo, e mexeu na raquete da esquerda: " .. altura(1))
  confere(altura(2) < -100, "o mouse deixou de mandar na raquete da direita: " .. altura(2))
end)

teste("em dois, sem mouse, cada dedo é do lado em que encostou, até soltar", function()
  nova(PESSOA)
  motor.dedo({-400, 200}) motor.dedo({400, -200}, 2) motor.passos(30)
  motor.dedo({300, 200}) motor.passos(30)                    -- atravessa o meio, e continua da esquerda
  confere(altura(1) > 100 and altura(2) < -100, "as raquetes: " .. altura(1) .. " e " .. altura(2))
end)

teste("sozinho, o dedo vale também no lugar em que o cursor estava, e soltar o arrasto não mexe na raquete", function()
  nova(MAQUINA)
  motor.rato({-300, 180}) motor.passos(2)
  motor.rato(nil) motor.dedo({-300, 180}) motor.passos(60)
  confere(altura(1) > 150, "o dedo foi ignorado: " .. altura(1))
  nova(MAQUINA)
  motor.dedo({-300, 100}) motor.passos(40)
  local antes = altura(1)
  motor.dedo(nil) motor.segura("cima", 1) motor.passos(1) motor.segura("cima") motor.passos(5)
  confere(altura(1) == antes, "o fim do arrasto mexeu na raquete")
end)

teste("partidas ao acaso, em que se pausa, sai e reabre em qualquer passo", function()
  math.randomseed(513)
  local LADOS = {"sobe_esquerda", "desce_esquerda", "sobe_direita", "desce_direita", "cima", "baixo"}
  for partida = 1, 10 do
    nova(partida % 2 + 1)
    for vez = 1, 3000 do
      local onde, sorte, tela = "partida " .. partida .. ", vez " .. vez, math.random(10), motor.presa()
      if tela == "fim" then break end
      if tela == "pausa" then
        local guardada = motor.guardada().jogo.partida
        if sorte <= 5 then motor.abre() else motor.botao("seguir", "pausa") end
        motor.passos(1)
        local bola, x = guardada.ball, motor.pecas().bola.em[1]
        confere(guardada.winner ~= 0 or math.abs(bola.x / 250 - 640 - x) < 0.01, onde .. ": ao voltar, a bola foi de " .. bola.x / 250 - 640 .. " para " .. x)
      elseif sorte == 1 then motor.botao("pausar", "placar")
      elseif sorte == 2 and not motor.guardada().acabou then motor.abre()
      elseif sorte <= 4 then motor.segura(LADOS[math.random(#LADOS)], math.random(0, 1))
      elseif sorte == 5 then motor.dedo(nil) motor.dedo(nil, 2)
      elseif sorte == 6 then motor.dedo({math.random(-640, 640), math.random(-360, 360)}, math.random(2))
      elseif sorte == 7 then motor.rato({math.random(-640, 640), math.random(-360, 360)}, math.random(2) == 1)
      end
      motor.passos(math.random(1, 40))
      coroutine.yield()
    end
    motor.passos(100)
    local salva = motor.guardada()
    confere(motor.presa() == "fim" and salva.acabou and salva.jogo.partida.winner ~= 0, "a partida " .. partida .. " não chegou ao fim")
    local repete, acabou = assert(recording.replay(salva.jogo.fita)), nil
    repeat coroutine.yield() acabou = recording.advance(repete, 1000) until acabou ~= false
    common.same(repete.game, salva.jogo.partida, "a tela e a gravação acabaram diferentes")
  end
end)

teste("trocas longas pela tela, com pausa e volta: a gravação tem cada passo, e dá a mesma partida", function()
  local rules = incluir("regras/rules.lua")                  -- a mesma tabela que a tela usa: por ela se vê a partida a cada passo
  local agora, dados, passo_de_verdade = nil, 0, rules.step
  rules.step = function(...)
    local depois, avisos = passo_de_verdade(...)
    agora, dados = depois, dados + 1
    return depois, avisos
  end
  nova(PESSOA)
  agora = motor.guardada().jogo.partida
  local jogam = {common.skilled(11), common.skilled(29)}
  for vez = 1, 60000 do
    if motor.presa() == "fim" then break end
    if agora.winner == 0 then
      for lado = 1, 2 do                                     -- a ordem deles é um lugar, em décimos de ponto: vira um dedo naquela altura
        motor.dedo({lado == 1 and -400 or 400, (jogam[lado](common.rules.view(agora, lado)) - 300) / 10 * 4 - 360}, lado)
      end
    end
    motor.passos(1)
    if vez % 701 == 0 and not motor.presa() then
      motor.botao("pausar", "placar")
      if vez % 1402 == 0 then motor.abre() else motor.botao("seguir", "pausa") end
    end
    if vez % 50 == 0 then coroutine.yield() end
  end
  rules.step = passo_de_verdade
  local salva = motor.guardada().jogo
  confere(motor.presa() == "fim" and salva.maior >= 10, "não houve troca longa: a maior teve " .. salva.maior .. " batidas")
  confere(salva.fita.steps == dados, "a tela deu " .. dados .. " passos, e a gravação tem " .. salva.fita.steps)
  local repete, acabou = assert(recording.replay(salva.fita)), nil
  repeat coroutine.yield() acabou = recording.advance(repete, 1000) until acabou ~= false
  common.same(repete.game, salva.partida, "a tela e a gravação acabaram diferentes")
  dizer("a troca mais longa: " .. salva.maior .. " batidas, em " .. dados .. " passos")
end)
