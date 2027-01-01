-- SPDX-License-Identifier: MIT
-- A tela joga partidas inteiras num motor de mentira: nenhuma carta aparece para quem não pode ver, e a máquina só recebe a visão dela.
local novo_motor = incluir("testes/apoio/motor.lua")
local common = incluir("testes/apoio/comum.lua")
local rules = common.rules

local ARQUIVOS = {"regras/paulista.lua", "regras/mineiro.lua"}
local VALORES, NAIPES = {"2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A"}, {"P", "O", "C", "E"}

local function nome_da_carta(folha)                          -- nada, se é o verso
  if folha[2] >= 4 * 184 then return nil end
  return VALORES[folha[1] // 132 + 1] .. NAIPES[folha[2] // 184 + 1]
end

local function nada() return 0 end                          -- quem abre uma partida guardada não sorteia nada que se confira
local BALAO = 80                                             -- dos balões para cima, o retrato não olha: o que se disse, todos ouviram

-- A mesma partida com outras cartas em todas as mãos: quem só vê o que pode não sabe qual das duas é.
local function outras_maos(motor, variante, random)
  local nova = motor.copia(motor.guardada)
  local vistas, resto = {[nova.jogo.vira or ""] = true}, {}
  for _, vaza in ipairs(nova.jogo.tricks) do for _, uma in ipairs(vaza.plays) do vistas[uma.card] = true end end
  for _, carta in ipairs(rules.deck(variante)) do if not vistas[carta] then table.insert(resto, random(#resto + 1), carta) end end
  for _, mao in ipairs(nova.jogo.hands) do for i in ipairs(mao) do mao[i] = table.remove(resto) end end
  return nova
end

-- Ao passar o aparelho, a tela é a mesma que com outras cartas nas mãos: nem face, nem estrela, nem foco, nem ordem ou tamanho dizem algo delas.
local function nada_diz_a_mao(motor, variante, random)
  local outro = novo_motor(outras_maos(motor, variante, random), nada)
  for _ = 1, 10 do outro.passo() coroutine.yield() end
  common.equal(outro.telas[#outro.telas], "passar", "a tela de quem abre de novo")
  local difere = motor.difere(outro, BALAO)
  assert(not difere, "a tela de passar o aparelho diz algo da mão: " .. tostring(difere))
  for _, como in pairs(motor.pecas) do
    assert(como["imagem.arquivo"] ~= "arte/estrela.png", "uma estrela acesa ao passar o aparelho")
    assert(como["imagem.arquivo"] ~= "arte/foco.png" or como["imagem.visivel"] == false, "o foco aceso ao passar o aparelho")
  end
  outro.fecha()
end

-- Joga uma partida até o fim. Devolve quantas mãos teve, quantas cartas abertas se olharam e quantas vezes o aparelho passou de mão.
-- `acerta(motor, jogo)` olha antes de cada escolha. Com `reabre`, a cada passo o jogo se fecha e se abre de novo, uma vez em tantas.
local function joga_inteira(regra, pessoas, semente, acerta, reabre)
  local variante, random = incluir(ARQUIVOS[regra]), common.random(semente)
  local function sorteia(de, ate) return de + random(ate - de + 1) - 1 end
  local lugares = ({{1}, {1, 3}, {1, 2}})[pessoas]
  local motor = novo_motor({escolhas = {variante = regra, pessoas = pessoas, nivel = 1}}, sorteia)
  local com = #lugares == 1 and 1 or nil                     -- quem está com o aparelho; nada, se ele está passando de mão
  local conta = {maos = 0, abertas = 0, passou = 0, pensou = 0, reabriu = 0}
  local function ao_pensar(entrada)
    local jogo = motor.guardada.jogo
    local campos = {visao = true, variante = true, nivel = true, semente = true}
    for campo in pairs(entrada) do assert(campos[campo], "a máquina recebeu " .. campo) end
    assert(entrada.semente ~= jogo.seed, "a máquina recebeu a semente das cartas")
    common.equal(common.text(entrada.visao), common.text(rules.view(variante, jogo, jogo.turn)), "o que a máquina recebeu")
    conta.pensou = conta.pensou + 1
  end
  motor.ao_pensar = ao_pensar
  for vez = 1, 20000 do
    if reabre and random(reabre) == 1 and not motor.guardada.acabou then
      coroutine.yield()
      motor.fecha()
      motor = novo_motor(motor.guardada, sorteia)
      motor.ao_pensar, conta.reabriu = ao_pensar, conta.reabriu + 1
      if #lugares > 1 then com = nil end
    end
    motor.passo()
    if vez % 5 == 0 then coroutine.yield() end
    local jogo = motor.guardada.jogo
    if motor.telas[#motor.telas] == "fim" then return conta, motor end
    local posso = {}
    local visao = com and rules.view(variante, jogo, com)
    for _, carta in ipairs(visao and visao.hand or {}) do posso[carta] = true end
    for _, carta in ipairs(visao and visao.partner or {}) do posso[carta] = true end
    for _, vaza in ipairs(jogo.tricks) do for _, uma in ipairs(vaza.plays) do posso[uma.card] = true end end
    if jogo.vira then posso[jogo.vira] = true end
    if jogo.stage ~= "scored" and jogo.stage ~= "over" then  -- na mão que acabou, as cartas à vista estão saindo da mesa
      for _, uma in ipairs(motor.cartas()) do
        local carta = nome_da_carta(uma.folha)
        if carta then
          assert(posso[carta], ("%s apareceu para %s"):format(carta, com or "ninguém"))
          conta.abertas = conta.abertas + 1
        end
      end
    end
    if motor.telas[#motor.telas] == "passar" then
      coroutine.yield()
      nada_diz_a_mao(motor, variante, random)
      com, conta.passou = jogo.turn, conta.passou + 1
      motor.acionou("pronto", "passar")
    elseif not motor.ocupada() and #motor.lugares > 0 then
      local qual = motor.lugares[random(#motor.lugares)].nome
      if qual == "seguir" then
        conta.maos = conta.maos + 1
        if #lugares > 1 then com = nil end
      end
      if acerta then acerta(motor, jogo) end
      motor.escolhe(qual)
    end
  end
  error("a partida não acabou")
end

teste("a tela joga até o fim, e cada um só vê o que pode", function()
  local maos, abertas, pensou = 0, 0, 0
  for regra = 1, 2 do
    for pessoas = 1, 3 do
      for partida = 1, 3 do
        local conta = joga_inteira(regra, pessoas, regra * 10 + pessoas + partida * 100)
        maos, abertas, pensou = maos + conta.maos, abertas + conta.abertas, pensou + conta.pensou
        assert((conta.passou > 0) == (pessoas > 1), "o aparelho passou de mão " .. conta.passou .. " vezes")
      end
    end
  end
  dizer(maos .. " mãos, " .. abertas .. " cartas abertas olhadas, " .. pensou .. " decisões da máquina")
  assert(maos > 20 and abertas > 1000 and pensou > 50, "foi pouco para provar algo")
end)

teste("fechar e abrir no meio de qualquer mão continua de onde parou", function()
  local olhadas, pedidos = 0, 0
  local function olha(motor, jogo)
    if olhadas >= 40 then return end
    olhadas = olhadas + 1
    coroutine.yield()
    local outro = novo_motor(motor.guardada, function(de) return de end)
    for _ = 1, 4 do outro.passo() end
    common.equal(common.text(outro.guardada.jogo), common.text(jogo), "a partida aberta de novo")
    common.equal(#outro.lugares, #motor.lugares, "o que se pode escolher")
    local baloes = 0
    for _, como in pairs(outro.pecas) do if como["imagem.arquivo"] == "arte/balao.png" then baloes = baloes + 1 end end
    common.equal(baloes, jogo.stage == "reply" and 1 or 0, "o balão de quem pediu")
    pedidos = pedidos + baloes
    coroutine.yield()
  end
  for semente = 77, 80 do joga_inteira(1, 1, semente, olha) end
  assert(olhadas > 10 and pedidos > 0, "olhou pouco")
end)

teste("partidas ao acaso, saindo e reabrindo em qualquer passo, chegam ao fim sem mostrar a mão de ninguém", function()
  local reabriu, passou = 0, 0
  for regra = 1, 2 do
    for partida = 0, 8 do
      local conta, motor = joga_inteira(regra, partida % 3 + 1, 500 + regra * 10 + partida, nil, 8)
      reabriu, passou = reabriu + conta.reabriu, passou + conta.passou
      local placar = motor.guardada.placar
      common.equal(placar[1] + placar[2], 1, "partidas no placar")
      common.equal(placar[motor.guardada.jogo.result.team], 1, "a dupla que ganhou")
    end
  end
  dizer(reabriu .. " vezes reaberta, e o aparelho passou " .. passou .. " vezes")
  assert(reabriu > 100 and passou > 50, "foi pouco para provar algo")
end)
