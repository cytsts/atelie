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

-- Joga uma partida até o fim. Devolve quantas mãos teve, quantas cartas abertas se olharam e quantas vezes o aparelho passou de mão.
local function joga_inteira(regra, pessoas, semente, acerta)
  local variante, random = incluir(ARQUIVOS[regra]), common.random(semente)
  local function sorteia(de, ate) return de + random(ate - de + 1) - 1 end
  local lugares = ({{1}, {1, 3}, {1, 2}})[pessoas]
  local motor = novo_motor({escolhas = {variante = regra, pessoas = pessoas, nivel = 1}}, sorteia)
  local com = #lugares == 1 and 1 or nil                     -- quem está com o aparelho; nada, se ele está passando de mão
  local conta = {maos = 0, abertas = 0, passou = 0, pensou = 0}
  motor.ao_pensar = function(entrada)
    local jogo = motor.guardada.jogo
    local campos = {visao = true, variante = true, nivel = true, semente = true}
    for campo in pairs(entrada) do assert(campos[campo], "a máquina recebeu " .. campo) end
    assert(entrada.semente ~= jogo.seed, "a máquina recebeu a semente das cartas")
    common.equal(common.text(entrada.visao), common.text(rules.view(variante, jogo, jogo.turn)), "o que a máquina recebeu")
    conta.pensou = conta.pensou + 1
  end
  for vez = 1, 20000 do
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
      for _, uma in ipairs(motor.cartas()) do
        local carta = nome_da_carta(uma.folha)
        for _, mao in ipairs(jogo.hands) do for _, outra in ipairs(mao) do assert(carta ~= outra, "a mão ficou aberta ao passar o aparelho") end end
      end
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
  local olhadas = 0
  local function olha(motor, jogo)
    if olhadas >= 40 then return end
    olhadas = olhadas + 1
    coroutine.yield()
    local outro = novo_motor(motor.guardada, function(de) return de end)
    for _ = 1, 4 do outro.passo() end
    common.equal(common.text(outro.guardada.jogo), common.text(jogo), "a partida aberta de novo")
    common.equal(#outro.lugares, #motor.lugares, "o que se pode escolher")
    coroutine.yield()
  end
  for semente = 77, 80 do joga_inteira(1, 1, semente, olha) end
  assert(olhadas > 10, "olhou pouco")
end)
