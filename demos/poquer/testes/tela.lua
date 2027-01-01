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

-- Joga uma partida, até o fim ou até `maos` mãos.
local function joga_inteira(escolhas, semente, maos, para)
  local random = help.dice(semente)
  local function sorteia(de, ate) return de + random(ate - de + 1) - 1 end
  local motor = novo_motor({escolhas = escolhas}, sorteia)
  local pessoas = math.min(escolhas.pessoas, escolhas.jogadores + 1)
  local com = pessoas == 1 and 1 or nil                      -- quem está com o aparelho; nada, se ele está passando de mão
  local conta = {maos = 1, abertas = 0, passou = 0, pensou = 0, mostrou = 0}
  local soma = game.sum(motor.guardada.jogo)
  motor.ao_pensar = function(entrada)
    local t = motor.guardada.jogo
    for campo in pairs(entrada) do assert(campo == "visao" or campo == "nivel" or campo == "semente", "a máquina recebeu " .. campo) end
    assert(entrada.semente ~= t.seed, "a máquina recebeu a semente das cartas")
    help.same(help.write(entrada.visao), help.write(game.view(t, t.turn)), "o que a máquina recebeu")
    for lugar, um in ipairs(entrada.visao.seats) do assert(lugar == t.turn or #um.hole == 0, "a máquina recebeu a mão de outro") end
    conta.pensou = conta.pensou + 1
  end
  for vez = 1, 60000 do
    motor.passo()
    coroutine.yield()
    local t = motor.guardada.jogo
    help.same(game.sum(t), soma, "as fichas")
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
      for _, uma in ipairs(motor.cartas()) do
        local carta = nome_da_carta(uma.folha)
        for _, um in ipairs(t.seats) do for _, outra in ipairs(um.hole) do assert(carta ~= hands.text(outra), "a mão ficou aberta ao passar o aparelho") end end
      end
      com, conta.passou = t.turn, conta.passou + 1
      motor.acionou("pronto", "passar")
    elseif not motor.ocupada() and #motor.lugares > 0 then
      local qual = motor.lugares[random(#motor.lugares)].nome
      if para then para(motor, t) end
      if qual == "seguir" then
        if maos and conta.maos >= maos then return conta, motor end
        conta.maos = conta.maos + 1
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
      local conta = joga_inteira({jogadores = jogadores, pessoas = pessoas, nivel = 1, fichas = 1}, jogadores * 10 + pessoas, 4)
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
  joga_inteira({jogadores = 3, pessoas = 1, nivel = 1, fichas = 2}, 5, 6, function(motor, t)
    olhadas = olhadas + 1
    coroutine.yield()
    local outro = novo_motor(motor.guardada, function(de) return de end)
    for _ = 1, 4 do outro.passo() end
    help.same(help.write(outro.guardada.jogo), help.write(t), "a partida aberta de novo")
    help.same(#outro.lugares, #motor.lugares, "o que se pode escolher, e o aumento pela metade")
    assert(#outro.lugares > 0 and #outro.cartas() > 0, "a mesa voltou vazia")
    coroutine.yield()
  end)
  assert(olhadas > 10, "olhou pouco")
end)
