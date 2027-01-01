-- SPDX-License-Identifier: MIT
-- A tela joga partidas inteiras num motor de mentira: nenhuma carta aparece para quem não pode ver, a máquina só recebe a visão dela, e as fichas mostradas somam sempre
-- o mesmo.
local novo_motor = incluir("testes/apoio/motor.lua")
local help = incluir("testes/apoio/comum.lua")
local hands, _, game = help.rules()

local VALORES, NAIPES = {"2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A"}, {"p", "o", "c", "e"}
local function nome_da_carta(folha)                          -- nada, se é o verso
  if folha[2] >= 4 * 184 then return nil end
  return VALORES[folha[1] // 132 + 1] .. NAIPES[folha[2] // 184 + 1]
end

local BALAO = 80                                             -- dos balões para cima, o retrato não olha: o que se disse, todos ouviram

local function conta_pecas(motor, arquivo)
  local quantas = 0
  for _, como in pairs(motor.pecas) do if como["imagem.arquivo"] == arquivo and como["imagem.visivel"] ~= false then quantas = quantas + 1 end end
  return quantas
end

-- A mesma partida com outras cartas em todas as mãos: quem só vê o que pode não sabe qual das duas é.
local function outras_maos(motor, random)
  local nova = motor.copia(motor.guardada)
  local resto = {}
  local function junta(carta) table.insert(resto, random(#resto + 1), carta) end
  for _, carta in ipairs(nova.jogo.deck) do junta(carta) end
  for _, um in ipairs(nova.jogo.seats) do for _, carta in ipairs(um.hole) do junta(carta) end end
  for _, um in ipairs(nova.jogo.seats) do for i in ipairs(um.hole) do um.hole[i] = table.remove(resto) end end
  nova.jogo.deck = resto
  return nova
end

-- Ao passar o aparelho, a tela é a mesma que com outras cartas nas mãos: nem face, nem palavra, nem foco, nem ordem ou tamanho dizem algo delas.
local function nada_diz_a_mao(motor, random)
  local outro = novo_motor(outras_maos(motor, random), function() return 0 end)
  for _ = 1, 10 do outro.passo() coroutine.yield() end
  help.same(outro.telas[#outro.telas], "passar", "a tela de quem abre de novo")
  local difere = motor.difere(outro, BALAO)
  assert(not difere, "a tela de passar o aparelho diz algo da mão: " .. tostring(difere))
  help.same(conta_pecas(motor, "arte/foco.png"), 0, "cantos do foco ao passar o aparelho")
  outro.fecha()
end

-- Uma partida guardada logo depois de dar as cartas, com as fichas que o teste quer.
local function guardada(escolhas, fichas, semente, botao)
  local t = game.new{players = escolhas.jogadores + 1, chips = fichas, small = 10, big = 20, seed = semente * 7919, machine_seed = semente}
  t.button = botao or 1
  game.start(t)
  return {escolhas = escolhas, placar = {0, 0}, jogo = t}
end

-- Joga uma partida, até o fim ou até `mais.maos` mãos. Com `mais.partida`, a partir dela. `mais.para(motor, t)` olha antes de cada escolha. Com `mais.reabre`,
-- a cada passo o jogo se fecha e se abre de novo, uma vez em tantas.
local function joga_inteira(escolhas, semente, mais)
  mais = mais or {}
  local random = help.dice(semente)
  local function sorteia(de, ate) return de + random(ate - de + 1) - 1 end
  local motor = novo_motor(mais.partida or {escolhas = escolhas}, sorteia)
  local pessoas = math.min(escolhas.pessoas, escolhas.jogadores + 1)
  local com = pessoas == 1 and 1 or nil                      -- quem está com o aparelho; nada, se ele está passando de mão
  local conta = {maos = 1, abertas = 0, passou = 0, pensou = 0, mostrou = 0, reabriu = 0, nas_cegas = 0}
  local seguiu = false
  local soma = game.sum(motor.guardada.jogo)
  local function ao_pensar(entrada)
    local t = motor.guardada.jogo
    for campo in pairs(entrada) do assert(campo == "visao" or campo == "nivel" or campo == "semente", "a máquina recebeu " .. campo) end
    assert(entrada.semente ~= t.seed, "a máquina recebeu a semente das cartas")
    help.same(help.write(entrada.visao), help.write(game.view(t, t.turn)), "o que a máquina recebeu")
    for lugar, um in ipairs(entrada.visao.seats) do assert(lugar == t.turn or #um.hole == 0, "a máquina recebeu a mão de outro") end
    conta.pensou = conta.pensou + 1
  end
  motor.ao_pensar = ao_pensar
  for vez = 1, 60000 do
    if mais.reabre and random(mais.reabre) == 1 and not motor.guardada.acabou then
      motor.fecha()
      motor = novo_motor(motor.guardada, sorteia)
      motor.ao_pensar, conta.reabriu = ao_pensar, conta.reabriu + 1
      if pessoas > 1 then com = nil end
      coroutine.yield()
    end
    motor.passo()
    coroutine.yield()
    local t = motor.guardada.jogo
    help.same(game.sum(t), soma, "as fichas")
    if seguiu and t.hand > seguiu then
      if t.result then conta.nas_cegas = conta.nas_cegas + 1 end
      seguiu = false
    end
    if motor.telas[#motor.telas] == "fim" then return conta, motor end
    local posso = {}
    for _, carta in ipairs(t.board) do posso[hands.text(carta)] = true end
    for lugar, um in ipairs(t.seats) do
      if lugar == com or t.result and t.result.shown and not um.folded then
        for _, carta in ipairs(um.hole) do posso[hands.text(carta)] = true end
      end
    end
    for _, uma in ipairs(motor.cartas()) do
      local carta = nome_da_carta(uma.folha)
      if carta and uma.opacidade > 0 then                    -- as da mão de antes estão saindo da mesa
        assert(posso[carta], ("%s apareceu para %s, na mão %d"):format(carta, com or "ninguém", t.hand))
        conta.abertas = conta.abertas + 1
      end
    end
    if motor.telas[#motor.telas] == "passar" then
      nada_diz_a_mao(motor, random)
      coroutine.yield()
      com, conta.passou = t.turn, conta.passou + 1
      motor.acionou("pronto", "passar")
    elseif not motor.ocupada() and #motor.lugares > 0 then
      local qual = motor.lugares[random(#motor.lugares)].nome
      if mais.para then mais.para(motor, t) end
      if qual == "seguir" then
        if mais.maos and conta.maos >= mais.maos then return conta, motor end
        conta.maos, seguiu = conta.maos + 1, t.hand
        conta.mostrou = conta.mostrou + (t.result.shown and 1 or 0)
        if pessoas > 1 then com = nil end
      end
      motor.escolhe(qual)
    end
  end
  error("a partida não acabou")
end

teste("a tela joga, de duas a seis pessoas à mesa, e cada um só vê o que pode", function()
  local abertas, pensou, mostrou = 0, 0, 0
  for jogadores = 1, 5 do
    for _, pessoas in ipairs{1, 2, 6} do
      local conta = joga_inteira({jogadores = jogadores, pessoas = pessoas, nivel = 1, fichas = 1}, jogadores * 10 + pessoas, {maos = 4})
      abertas, pensou, mostrou = abertas + conta.abertas, pensou + conta.pensou, mostrou + conta.mostrou
      assert((conta.passou > 0) == (pessoas > 1), "o aparelho passou de mão " .. conta.passou .. " vezes")
    end
  end
  dizer(abertas .. " cartas abertas olhadas, " .. pensou .. " decisões da máquina, " .. mostrou .. " mãos mostradas")
  assert(abertas > 1000 and pensou > 50 and mostrou > 3, "foi pouco para provar algo")
end)

teste("a partida chega ao fim, e o placar diz quem ganhou", function()
  for semente = 1, 3 do
    local _, motor = joga_inteira({jogadores = 2, pessoas = 1, nivel = 1, fichas = 1}, semente)
    local t, placar = motor.guardada.jogo, motor.guardada.placar
    assert(motor.guardada.acabou, "não ficou guardado que acabou")
    help.same(placar[1] + placar[2], 1, "partidas no placar")
    help.same(placar[1] == 1, game.winner(t) == 1, "quem ganhou")
  end
end)

teste("fechar e abrir no meio de qualquer mão continua de onde parou", function()
  local olhadas = 0
  joga_inteira({jogadores = 3, pessoas = 1, nivel = 1, fichas = 2}, 5, {maos = 6, para = function(motor, t)
    olhadas = olhadas + 1
    coroutine.yield()
    local outro = novo_motor(motor.guardada, function(de) return de end)
    for _ = 1, 4 do outro.passo() end
    help.same(help.write(outro.guardada.jogo), help.write(t), "a partida aberta de novo")
    help.same(#outro.lugares, #motor.lugares, "o que se pode escolher, e o aumento pela metade")
    assert(#outro.lugares > 0 and #outro.cartas() > 0, "a mesa voltou vazia")
    coroutine.yield()
  end})
  assert(olhadas > 10, "olhou pouco")
end)

teste("a partida que as cegas acabam chega ao fim, e conta uma vez", function()
  local nas_cegas, sairam = 0, 0
  for semente = 1, 24 do
    local pessoas = semente % 3 == 0 and 2 or 1
    local escolhas = {jogadores = pessoas + semente % 2, pessoas = pessoas, nivel = 1, fichas = 1}
    local fichas = {}
    for lugar = 1, escolhas.jogadores + 1 do fichas[lugar] = lugar <= pessoas and 20 or 200 end
    local conta, motor = joga_inteira(escolhas, semente, {partida = guardada(escolhas, fichas, semente, 2), reabre = semente % 4 == 0 and 15 or nil})
    local t, placar = motor.guardada.jogo, motor.guardada.placar
    local ganhou = game.winner(t)
    assert(motor.guardada.acabou, "não ficou guardado que acabou")
    help.same(placar[1] + placar[2], 1, "partidas no placar")
    help.same(placar[1] == 1, (ganhou or 9) <= pessoas, "quem ganhou")
    if not ganhou then sairam = sairam + 1 end
    if placar[2] == 1 then assert(motor.escritos["jogo.sem_fichas"], "quem perdeu tudo não aparece sem fichas") end
    nas_cegas = nas_cegas + conta.nas_cegas
    local outro = novo_motor(motor.guardada, function() return 0 end)   -- fechou antes de ver a tela do fim
    for _ = 1, 10 do outro.passo() coroutine.yield() end
    help.same(outro.telas[#outro.telas], "fim", "a tela de quem abre de novo")
    help.same(help.write(outro.guardada.placar), help.write(placar), "o placar de quem abre de novo")
    outro.fecha()
  end
  dizer(nas_cegas .. " mãos acabadas pelas cegas, e " .. sairam .. " partidas em que as pessoas saíram antes do fim")
  assert(nas_cegas > 3 and sairam > 3, "foi pouco para provar algo")
end)

-- O texto que começa num ponto da cena, lido das letras que estão lá.
local LETRA = {}
for _, folha in ipairs(incluir("arte/letras.lua")) do
  for letra, onde in pairs(folha.letras) do LETRA[folha.arquivo .. " " .. onde[1] .. " " .. onde[2]] = letra end
end
local function lido(motor, x, y)
  local letras = {}
  for _, como in pairs(motor.pecas) do
    local pai = motor.pecas[como.pai]
    if como.nome == "Letra" and pai and pai.em[1] == x and pai.em[2] == y then letras[#letras + 1] = como end
  end
  table.sort(letras, function(a, b) return a.em[1] < b.em[1] end)
  for i, como in ipairs(letras) do
    local pedaco = como["imagem.pedaco"]
    letras[i] = LETRA[como["imagem.arquivo"] .. " " .. pedaco[1] .. " " .. pedaco[2]]
  end
  return table.concat(letras)
end

teste("a mão que fecha nas cegas mostra primeiro as cegas, depois a mesa, e só então quem levou", function()
  local vistas = 0
  for semente = 1, 40 do
    local partida = guardada({jogadores = 1, pessoas = 1, nivel = 1, fichas = 1}, {20, 780}, semente, 2)
    local t = partida.jogo
    assert(t.turn == 1 and game.act(t, "fold"))              -- sobram 10: a cega grande da mão seguinte leva tudo
    local motor = novo_motor(partida, function() return 0 end)
    for _ = 1, 6 do motor.passo() coroutine.yield() end
    motor.escolhe("seguir")
    local tem, deu, abriu, acabou = t.seats[1].chips, 0, false, false
    motor.escritos = {}
    for _ = 1, 20 do
      motor.passo()
      coroutine.yield()
      local agora = motor.guardada.jogo
      if not agora.result or agora.hand == t.hand then goto segue end
      local faces, versos = 0, 0
      for _, uma in ipairs(motor.cartas()) do
        if uma.opacidade > 0 then if nome_da_carta(uma.folha) then faces = faces + 1 else versos = versos + 1 end end
      end
      if versos == 2 and faces == 2 and not abriu then       -- as cartas dadas: a do outro, de costas
        deu = deu + 1
        help.same(lido(motor, -262, 206), "jogo.tudonamesa", "a placa de quem pôs tudo na cega")   -- a chave crua, sem o que as nossas letras não desenham
        help.same(lido(motor, 0, -214), "780", "a placa do outro, antes de a mesa abrir")
        if deu == 1 then
          help.same(lido(motor, -145, 204), tostring(tem), "a cega de quem pôs tudo")
          help.same(lido(motor, -5, -174), "10", "a cega do outro")
          help.same(lido(motor, 0, -12), "jogo.pote" .. tem + 10, "o pote")
        end
        assert(not motor.escritos["jogo.sem_fichas"], "disse quem perdeu antes de a mesa abrir")
      end
      abriu = abriu or versos == 0 and faces >= 4
      if motor.escritos["jogo.levou"] or motor.escritos["jogo.dividem"] then
        help.same(faces, 9, "cartas abertas ao dizer quem levou")
        help.same(motor.escritos["jogo.sem_fichas"] or false, agora.seats[1].chips == 0, "sem fichas")
        acabou = true
        break
      end
      ::segue::
    end
    if motor.guardada.jogo.result and motor.guardada.jogo.hand > t.hand then
      assert(deu > 0 and acabou, "não se viu a mão inteira")
      vistas = vistas + 1
    end
    motor.fecha()
  end
  dizer(vistas .. " mãos fechadas nas cegas")
  assert(vistas > 10, "foi pouco para provar algo")
end)

teste("partidas ao acaso, saindo e reabrindo em qualquer passo, chegam ao fim sem mostrar a mão de ninguém", function()
  local reabriu, passou = 0, 0
  for jogadores = 1, 5 do
    for _, pessoas in ipairs{1, 2, jogadores + 1} do
      local escolhas = {jogadores = jogadores, pessoas = pessoas, nivel = 1, fichas = 1}
      local semente = 900 + jogadores * 10 + pessoas
      local conta, motor = joga_inteira(escolhas, semente, {partida = guardada(escolhas, 100, semente), reabre = 12})
      local t, placar = motor.guardada.jogo, motor.guardada.placar
      reabriu, passou = reabriu + conta.reabriu, passou + conta.passou
      help.same(placar[1] + placar[2], 1, "partidas no placar")
      help.same(placar[1] == 1, (game.winner(t) or 9) <= pessoas, "quem ganhou")
    end
  end
  dizer(reabriu .. " vezes reaberta, e o aparelho passou " .. passou .. " vezes")
  assert(reabriu > 100 and passou > 50, "foi pouco para provar algo")
end)

teste("ao reabrir no fim, a mão que se mostrou está aberta, e a de quem não mostrou, não", function()
  for _, caso in ipairs{{mostra = true}, {mostra = false}} do
    local partida = guardada({jogadores = 1, pessoas = 2, nivel = 1, fichas = 1}, 200, 3)
    local t = partida.jogo
    if caso.mostra then
      assert(game.act(t, "raise", game.moves(t).raise.to) and game.act(t, "call"))
    else
      assert(game.act(t, "call") and game.act(t, "check") and game.act(t, "raise", 60))
      assert(game.act(t, "fold"))
    end
    help.same(t.result.shown, caso.mostra, "mostrou")
    local motor = novo_motor(partida, function() return 0 end)
    for _ = 1, 6 do motor.passo() coroutine.yield() end
    local viradas = 0
    for _, uma in ipairs(motor.cartas()) do if not nome_da_carta(uma.folha) then viradas = viradas + 1 end end
    help.same(viradas, caso.mostra and 0 or 2, "cartas viradas")
  end
end)

teste("quem recebe o aparelho vê o que todos os outros disseram, também ao reabrir", function()
  local motor = novo_motor(guardada({jogadores = 2, pessoas = 3, nivel = 1, fichas = 1}, 400, 4), function() return 0 end)
  local function ate_passar(qual)
    for _ = 1, 20 do qual.passo() if qual.telas[#qual.telas] == "passar" then return end end
    error("o aparelho não passou")
  end
  for _ = 1, 2 do
    ate_passar(motor)
    motor.acionou("pronto", "passar")
    for _ = 1, 4 do motor.passo() end
    motor.escolhe("pagar")
  end
  ate_passar(motor)
  for _, qual in ipairs{motor, novo_motor(motor.guardada, function() return 0 end)} do
    if qual ~= motor then ate_passar(qual) end
    qual.acionou("pronto", "passar")
    for _ = 1, 4 do qual.passo() end
    help.same(conta_pecas(qual, "arte/balao.png"), 2, "balões")
    coroutine.yield()
  end
end)

teste("pedir mais pessoas do que lugares avisa quantas jogam", function()
  local random = help.dice(6)
  local function sorteia(de, ate) return de + random(ate - de + 1) - 1 end
  for pessoas = 3, 4 do
    local motor = novo_motor({escolhas = {jogadores = 2, pessoas = pessoas, nivel = 1, fichas = 1}}, sorteia)
    for _ = 1, 3 do coroutine.yield() motor.passo() end
    help.same(motor.escritos["jogo.pessoas_demais"] or false, pessoas > 3, "o aviso")
    coroutine.yield()
  end
end)
