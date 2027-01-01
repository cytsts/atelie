-- SPDX-License-Identifier: MIT
-- As fichas: as do projeto estão certas, e cada defeito é dito antes da luta, com o nome da ficha e o motivo.
local common = incluir("testes/apoio/comum.lua")

teste("as fichas do projeto servem: três heróis, de seis a oito inimigos e um chefe com fases", function()
  local all, flaws = common.load()
  assert(all, flaws and table.concat(flaws, "\n"))
  common.equal(#all.names.heroi, 3, "heróis")
  assert(#all.names.inimigo >= 6 and #all.names.inimigo <= 8, "inimigos: " .. #all.names.inimigo)
  common.equal(all.fase[all.inimigo["apaga-luz"].fase].depois ~= "", true, "o chefe tem mais de uma fase")
  common.equal(all.golpe.fagulha.custo, 3, "o campo que a ficha diz")
  common.equal(all.golpe.fagulha.nivel, 1, "o padrão do tipo")
end)

-- Cada troca, e o defeito que ela dá.
local WRONG = {
  {{["classe lanterneira golpes"] = {"fagulha", "fagulho"}}, "classe lanterneira, golpes: não há a ficha fagulho em golpe"},
  {{["golpe fagulha custo"] = -3}, "golpe fagulha, custo: é negativo: -3"},
  {{["inimigo rato-de-sal vida"] = -1}, "inimigo rato-de-sal, vida: é negativo: -1"},
  {{["inimigo rato-de-sal vida"] = 0}, "inimigo rato-de-sal, vida: é de 1 para cima"},
  {{["golpe fagulha custo"] = 1.5}, "golpe fagulha, custo: não é inteiro: 1.5"},
  {{["item caldo golpe"] = ""}, "item caldo, golpe: não pode ficar vazio"},
  {{["fase so-o-oco depois"] = "chamas-apagadas"}, "inimigo apaga-luz, fase: as fases dão a volta: chamas-apagadas, so-o-oco, chamas-apagadas"},
  {{["fase so-o-oco vida_ate"] = 70}, "inimigo apaga-luz, fase: so-o-oco começa com 70% da vida, e precisa ser menos que 65%"},
  {{["inimigo morcego-cego decisoes"] = {"pia"}}, "inimigo morcego-cego, decisoes: nenhuma serve sempre e sem custo: um dia ele fica sem ter o que fazer"},
  {{["inimigo morcego-cego folego"] = 3}, "inimigo morcego-cego, decisoes: pia usa pio, que custa 4, e o fôlego cheio é 3"},
  {{["fase so-o-oco decisoes"] = {"noite-toda-hora"}, ["golpe noite-fechada custo"] = 0, ["decisao noite-toda-hora quando"] = "sozinho"},
    "inimigo apaga-luz, fase: so-o-oco: nenhuma serve sempre e sem custo: um dia ele fica sem ter o que fazer"},
  {{["decisao cura-os-seus golpe"] = "mordida"}, "decisao cura-os-seus, golpe: mordida mira o outro lado, e a regra é de aliado ferido"},
  {{["decisao pica golpe"] = "mordida"}, "decisao pica, golpe: mordida não põe estado nenhum"},
  {{["decisao desespera valor"] = 0}, "decisao desespera, valor: falta dizer quanto, em vida ate"},
  {{["golpe cha-amargo tira"] = {}}, "golpe cha-amargo, tipo: de efeito, e não põe nem tira estado, nem dá fôlego"},
  {{["golpe mordida alvo"] = "um aliado"}, "golpe mordida, alvo: golpe de dano mira o outro lado"},
  {{["golpe emplastro alvo"] = "um inimigo"}, "golpe emplastro, alvo: golpe de cura mira o próprio lado"},
  {{["golpe mordida forca"] = 0}, "golpe mordida, forca: com força e soma zero, o golpe não faz nada"},
  {{["golpe seiva levanta"] = true, ["golpe seiva alvo"] = "quem usa"}, "golpe seiva, levanta: só serve em golpe de cura que mira um aliado, ou todos"},
  {{["item caldo golpe"] = "emplastro"}, "item caldo, golpe: emplastro tem custo, e o item não gasta fôlego"},
  {{["estado sono turnos_de"] = 5}, "estado sono, turnos_de: passa de turnos_ate"},
  {{["elemento brasa fraco"] = {"raiz"}}, "elemento brasa, fraco: raiz também está em forte"},
  {{["heroi tiao arma"] = "foice-curta"}, "heroi tiao, arma: lenhador não usa foice-curta"},
  {{["heroi tiao arma"] = "casaco-de-la"}, "heroi tiao, arma: casaco-de-la se veste em roupa"},
  {{["heroi tiao roupa"] = "couro-de-mina"}, "heroi tiao, roupa: couro-de-mina pede o nível 3, e é do começo"},
  {{["ajuste batalha inimigos_ate"] = 2}, "grupo escoras, inimigos: são 3, e cabem 2"},
  {{["grupo ratos nivel"] = 50}, "grupo ratos, nivel: vai de 1 a 20"},
  {{["ajuste batalha ataque"] = "fagulha"}, "ajuste batalha, ataque: fagulha precisa ser de dano, em um inimigo e sem custo"},
  {{["ajuste batalha acerto_minimo"] = 100, ["ajuste batalha acerto_maximo"] = 90}, "ajuste batalha, acerto_minimo: passa de acerto_maximo"},
}
teste("ficha errada diz qual é e por quê, antes da luta", function()
  for _, case in ipairs(WRONG) do
    coroutine.yield()
    local all, flaws = common.load(case[1])
    assert(not all, "passou: " .. case[2])
    assert(common.cards.has(flaws, case[2]), "esperava \"" .. case[2] .. "\", e veio:\n" .. table.concat(flaws, "\n"))
  end
end)

teste("vários defeitos saem todos de uma vez, e campo que o tipo não tem também é dito", function()
  local _, flaws = common.load({["golpe fagulha custo"] = -3, ["golpe labareda custo"] = -5})
  common.equal(#flaws, 2, "defeitos")
  coroutine.yield()
  _, flaws = common.cards.load(function(kind, name, field) if field ~= "peso" then return ficha(kind, name, field) end end, fichas)
  common.equal(flaws[1], "decisao apaga, peso: o tipo da ficha não tem este campo", "campo que falta")
  _, flaws = common.cards.load(ficha, function(kind) return kind == "ajuste" and {} or fichas(kind) end)
  common.equal(flaws[1], "ajuste batalha: falta esta ficha, que tem os números da conta", "sem ajustes")
end)

teste("a batalha não usa nada de fora: nem a cena, nem as fichas do motor, nem o sorteio dele", function()
  local closed = {ipairs = ipairs, pairs = pairs, type = type, tostring = tostring, table = table, string = string}
  closed.math = {type = math.type, floor = math.floor, min = math.min, max = math.max}
  closed.incluir = function(file) return incluir(file, closed) end
  setmetatable(closed, {__index = function(_, name) error("usa de fora: " .. name, 2) end, __newindex = function(_, name) error("cria global: " .. name, 2) end})
  local rules, party = incluir("batalha/rules.lua", closed), incluir("batalha/party.lua", closed)
  local words, all = incluir("batalha/words.lua", closed), assert(incluir("batalha/cards.lua", closed).load(ficha, fichas))
  local fight, notices = assert(rules.start(all, assert(party.new(all, common.team, 6)), "farol-de-dentro", 4))
  local draw = common.random(9)
  while fight.stage == "choose" or fight.stage == "auto" do
    coroutine.yield()
    for _, notice in ipairs(notices) do words.say(all, fight, notice) end
    notices = fight.stage == "auto" and rules.advance(all, fight) or assert(rules.act(all, fight, common.play(all, fight, draw)))
  end
end)
