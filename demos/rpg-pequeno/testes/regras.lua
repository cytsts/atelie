-- SPDX-License-Identifier: MIT
-- As regras da luta, uma a uma, em lutas montadas à mão.
local common = incluir("testes/apoio/comum.lua")
local rules, party, equal, text = common.rules, common.party, common.equal, common.text

-- Sem sorte: todo golpe acerta, sem variação nem crítico. `more` são outras trocas nas fichas.
local function calm(more)
  local changes = {["ajuste batalha variacao"] = 0, ["ajuste batalha critico"] = 0, ["ajuste batalha acerto_minimo"] = 100}
  for key, value in pairs(more or {}) do changes[key] = value end
  local all, flaws = common.load(changes)
  return all or error(table.concat(flaws, "\n"))
end
local function start(all, foes, level, seed) return assert(rules.start(all, common.group(all, level or 1), foes, seed or 1)) end
-- Dá a vez a este, com os outros depois dele, na ordem do número.
local function turn(all, fight, i)
  fight.order, fight.at = {i}, 1
  for other = 1, #fight.status do if other ~= i and rules.fighter(fight, other).hp > 0 then fight.order[#fight.order + 1] = other end end
  local lost = false
  for name in pairs(fight.status[i].states) do lost = lost or all.estado[name].perde_vez end
  fight.stage = rules.is_hero(fight, i) and not lost and "choose" or "auto"
  return fight
end
local function first(notices, what)
  for _, notice in ipairs(notices) do if notice.what == what then return notice end end
end
local function said(notices)
  local list = {}
  for i, notice in ipairs(notices) do list[i] = notice.what end
  return table.concat(list, " ")
end
local function option(all, fight, kind, name)
  for _, one in ipairs(rules.options(all, fight)) do if one.kind == kind and (one.skill or one.item) == name then return one end end
end
local DALVA, TIAO, NARA, RAT = 1, 2, 3, 4

teste("a ordem é pela agilidade, e muda quando a ficha muda", function()
  local fight = start(calm(), "ratos-e-morcego")
  equal(text(fight.order), text({5, 1, 4, 6, 3, 2}), "morcego 15, Dalva 10, ratos 9, Nara 8, Tião 6")
  coroutine.yield()
  fight = start(calm({["classe lenhador agilidade"] = 99}), "ratos-e-morcego")
  equal(fight.order[1], TIAO, "quem abre")
end)

teste("atacar: o dano sai da conta com os números das fichas", function()
  local all = calm()
  local fight = turn(all, start(all, "ratos"), TIAO)
  local notices = assert(rules.act(all, fight, {kind = "attack", target = RAT}))
  local wanted = math.floor((10 + 4) * 30 / (30 + 4))       -- ataque da classe e do machado, contra defesa 4
  equal(notices[1].what .. notices[1].who .. notices[1].target, "attack24", "o primeiro aviso")
  equal(first(notices, "hit").amount, wanted, "dano")
  equal(fight.foes[1].hp, 28 - wanted, "vida")
  coroutine.yield()
  all = calm({["golpe atacar forca"] = 2})
  fight = turn(all, start(all, "ratos"), TIAO)
  equal(first(assert(rules.act(all, fight, {kind = "attack", target = RAT})), "hit").amount, math.floor(28 * 30 / 34), "com outra ficha")
end)

teste("variação, crítico e dano mínimo vêm dos ajustes", function()
  local all = calm({["ajuste batalha variacao"] = 50})
  local least, most = 999, 0
  for seed = 1, 60 do
    coroutine.yield()
    local amount = first(assert(rules.act(all, turn(all, start(all, "ratos", 1, seed), TIAO), {kind = "attack", target = RAT})), "hit").amount
    least, most = math.min(least, amount), math.max(most, amount)
  end
  assert(least >= 6 and least <= 7 and most >= 17 and most <= 18, "de " .. least .. " a " .. most)
  all = calm({["ajuste batalha critico"] = 100, ["ajuste batalha critico_forca"] = 2})
  local hit = first(assert(rules.act(all, turn(all, start(all, "ratos"), TIAO), {kind = "attack", target = RAT})), "hit")
  equal(hit.critical, true, "crítico")
  equal(hit.amount, math.floor(14 * 30 / 34 * 2), "dano do crítico")
  coroutine.yield()
  all = calm({["inimigo rato-de-sal defesa"] = 99999, ["ajuste batalha dano_minimo"] = 3})
  equal(first(assert(rules.act(all, turn(all, start(all, "ratos"), TIAO), {kind = "attack", target = RAT})), "hit").amount, 3, "mínimo")
end)

teste("golpe gasta fôlego, e sem fôlego aparece apagado e é recusado sem mexer na luta", function()
  local all = calm()
  local fight = turn(all, start(all, "ratos"), DALVA)
  assert(rules.act(all, fight, {kind = "skill", skill = "fagulha", target = RAT}))
  equal(fight.party.heroes[DALVA].energy, 12 - 3, "fôlego")
  turn(all, fight, DALVA)
  fight.party.heroes[DALVA].energy = 2
  equal(option(all, fight, "skill", "fagulha").why, "falta fôlego", "motivo na lista")
  local before = text(fight)
  local _, why = rules.act(all, fight, {kind = "skill", skill = "fagulha", target = RAT})
  equal(why, "falta fôlego", "recusa")
  equal(text(fight), before, "a luta depois da recusa")
end)

teste("o que não se pode é recusado, com o motivo", function()
  local all = calm()
  local fight = turn(all, start(all, "ratos", 4), DALVA)
  for _, case in ipairs({
    {{kind = "skill", skill = "machadada", target = RAT}, "isto ele não pode fazer: machadada"},
    {{kind = "skill", skill = "sol-de-bolso", target = RAT}, "isto ele não pode fazer: sol-de-bolso"},
    {{kind = "item", item = "lampiao"}, "isto ele não pode fazer: lampiao"}, {{kind = "attack", target = DALVA}, "alvo que não serve: 1"},
    {{kind = "attack"}, "alvo que não serve: nil"},
    {{kind = "skill", skill = "clarao", target = RAT}, "este pega todos: não se diz o alvo"}, {{kind = "item", item = "sal-grosso", target = NARA}, "não há em quem usar"},
    {{kind = "voar"}, "isto ele não pode fazer: voar"}, {"atacar", "o pedido é uma tabela, como {kind = \"defend\"}"},
  }) do
    local before = text(fight)
    local notices, why = rules.act(all, fight, case[1])
    equal(notices, nil, case[2])
    equal(why, case[2], "motivo")
    equal(text(fight), before, "a luta depois da recusa")
  end
  equal(select(2, rules.advance(all, fight)), "não é a vez de um inimigo", "advance na vez do herói")
  equal(select(2, rules.act(all, turn(all, fight, RAT), {kind = "defend"})), "não é a vez de um herói", "act na vez do inimigo")
  equal(#rules.options(all, fight), 0, "opções na vez do inimigo")
end)

teste("defender corta o dano até a vez seguinte dele, e devolve fôlego", function()
  local all = calm({["decisao da-o-bote golpe"] = "mordida"})
  local function bite(guard)
    local fight = turn(all, start(all, "ratos"), TIAO)
    for _, i in ipairs({DALVA, NARA}) do fight.party.heroes[i].hp = 0 end
    fight.party.heroes[TIAO].energy = 1
    turn(all, fight, TIAO)
    local notices = assert(rules.act(all, fight, guard and {kind = "defend"} or {kind = "attack", target = RAT}))
    if guard then equal(notices[1].amount, 2, "fôlego de volta") end
    return first(assert(rules.advance(all, fight)), "hit").amount, fight
  end
  local open, closed, fight = bite(false), bite(true)
  local raw = 11 * 30 / (30 + 8 + 2)
  equal(open, math.floor(raw), "sem defesa")
  equal(closed, math.floor(raw * 0.5), "defendendo")
  assert(rules.advance(all, fight))
  while fight.stage == "auto" do rules.advance(all, fight) end
  equal(fight.status[TIAO].guard, false, "a defesa acaba quando a vez volta")
end)

teste("item: gasta um, faz o golpe dele, e o último some da bolsa", function()
  local all = calm()
  local fight = turn(all, start(all, "ratos"), DALVA)
  fight.party.heroes[TIAO].hp = 5
  local notices = assert(rules.act(all, fight, {kind = "item", item = "caldo", target = TIAO}))
  equal(first(notices, "heal").amount, 40 - 5, "cura até a vida cheia")
  equal(fight.party.bag.caldo, 2, "caldos")
  turn(all, fight, DALVA).party.heroes[DALVA].energy = 0
  equal(first(assert(rules.act(all, fight, {kind = "item", item = "cafe", target = DALVA})), "energy").amount, 12, "fôlego")
  equal(fight.party.bag.cafe, nil, "o último café")
end)

teste("cura e fôlego de quem já está cheio não dão aviso", function()
  local all = calm()
  local fight = turn(all, start(all, "ratos"), NARA)
  fight.party.heroes[NARA].energy = 3
  equal(said(assert(rules.act(all, fight, {kind = "skill", skill = "emplastro", target = TIAO}))), "skill turn", "cura de zero")
  equal(said(assert(rules.act(all, turn(all, fight, DALVA), {kind = "item", item = "cafe", target = DALVA}))), "item turn", "fôlego de zero")
end)

teste("quem caiu não age nem é alvo, e o sal grosso o levanta", function()
  local all = calm()
  local fight = start(all, "ratos")
  fight.party.heroes[NARA].hp = 1
  fight.status[NARA].states.veneno = 3
  local notices = assert(rules.act(all, turn(all, fight, NARA), {kind = "defend"}))
  assert(first(notices, "fallen").target == NARA and first(notices, "hurt").name == "veneno", said(notices))
  equal(text(fight.status[NARA].states), "{}", "estados de quem caiu")
  turn(all, fight, DALVA)
  equal(text(option(all, fight, "item", "caldo").targets), text({DALVA, TIAO}), "em quem usar o caldo")
  equal(text(option(all, fight, "item", "sal-grosso").targets), text({NARA}), "em quem usar o sal")
  notices = assert(rules.act(all, fight, {kind = "item", item = "sal-grosso", target = NARA}))
  assert(first(notices, "raised").target == NARA, said(notices))
  equal(fight.party.heroes[NARA].hp, 30, "vida ao levantar")
end)

teste("fugir: a chance cresce a cada tentativa, e do chefe não se foge", function()
  local all = calm({["ajuste batalha fuga"] = 0, ["ajuste batalha fuga_cresce"] = 100})
  local fight = turn(all, start(all, "ratos"), DALVA)
  assert(first(assert(rules.act(all, fight, {kind = "flee"})), "trapped"), "com chance zero")
  equal(option(all, turn(all, fight, DALVA), "flee").chance, 100, "chance")
  assert(first(assert(rules.act(all, fight, {kind = "flee"})), "fled"), "com chance cem")
  equal(fight.stage, "fled", "fim")
  equal(fight.party.money, 0, "não ganha nada")
  equal(select(2, rules.act(all, turn(all, start(all, "farol-de-dentro"), DALVA), {kind = "flee"})), "desta luta não se foge", "chefe")
end)

teste("errar: a agilidade e a cegueira pesam no acerto", function()
  local function share(changes, blind)
    local all, hits = calm(changes), 0
    for seed = 1, 200 do
      coroutine.yield()
      local fight = start(all, "ratos", 1, seed)
      if blind then fight.status[TIAO].states.cegueira = 2 end
      if first(assert(rules.act(all, turn(all, fight, TIAO), {kind = "attack", target = RAT})), "hit") then hits = hits + 1 end
    end
    return hits / 2
  end
  local plain = share({["ajuste batalha acerto_minimo"] = 0})
  local slow = share({["ajuste batalha acerto_minimo"] = 0, ["inimigo rato-de-sal agilidade"] = 46})
  local blind = share({["ajuste batalha acerto_minimo"] = 0}, true)
  assert(plain > 85 and plain < 98, "95 de acerto, menos 3 de agilidade: " .. plain)
  assert(slow > 44 and slow < 66, "menos 40 de agilidade: " .. slow)
  assert(blind > 46 and blind < 68, "menos 35 de cegueira: " .. blind)
  equal(share({["ajuste batalha acerto_minimo"] = 0, ["ajuste batalha acerto_maximo"] = 0}), 0, "teto do acerto")
end)

teste("elemento: forte, fraco, o da arma no ataque comum e o que a roupa protege", function()
  local all = calm()
  local function hit(skill, foes, hero, level)
    local fight = turn(all, start(all, foes, level or 4), hero)
    return first(assert(rules.act(all, fight, skill and {kind = "skill", skill = skill, target = RAT} or {kind = "attack", target = RAT})), "hit")
  end
  equal(hit("labareda", "escoras", DALVA).affinity, "strong", "brasa em raiz")
  equal(hit("labareda", "ratos", DALVA).affinity, nil, "brasa em quem não tem elemento")
  equal(hit("labareda", "poco", DALVA).affinity, "weak", "brasa em água")
  equal(hit(nil, "chamine", DALVA).affinity, "strong", "a vara de cobre é de luz")
  equal(hit(nil, "chamine", DALVA, 1).affinity, nil, "a vara de acender não tem elemento")
  coroutine.yield()
  local spirit = math.floor(10 + 2.5 * 3) + 7 + 3            -- classe no nível 4, vara de cobre e couro de mina
  equal(hit("labareda", "escoras", DALVA).amount, math.floor(spirit * 1.8 * 30 / (30 + 10) * 1.5), "dano forte")
  local fight = turn(all, start(all, "farol-de-dentro", 5), RAT)
  equal(rules.affinity(all, fight, "breu", DALVA), "weak", "a capa encerada protege do breu")
  equal(rules.affinity(all, fight, "brasa", DALVA), nil, "e não da brasa")
end)

teste("veneno tira vida ao fim da vez, dura o que a ficha diz e respeita quem resiste", function()
  local all = calm({["golpe espinho chance"] = 100, ["estado veneno turnos_de"] = 2, ["estado veneno turnos_ate"] = 2, ["estado veneno vida"] = -10})
  local fight = turn(all, start(all, "escoras"), NARA)
  assert(first(assert(rules.act(all, fight, {kind = "skill", skill = "espinho", target = RAT})), "state"), "pegou")
  local hp = fight.foes[1].hp
  local notices = assert(rules.advance(all, turn(all, fight, RAT)))
  equal(first(notices, "hurt").amount, 12, "um décimo de 120")
  equal(fight.foes[1].hp, hp - 12, "vida")
  assert(first(assert(rules.advance(all, turn(all, fight, RAT))), "over"), "acaba no segundo turno")
  equal(next(fight.status[RAT].states), nil, "estados")
  fight = turn(all, start(all, "chamine"), NARA)
  assert(first(assert(rules.act(all, fight, {kind = "skill", skill = "espinho", target = RAT})), "resist"), "a aranha resiste")
  coroutine.yield()
  fight = start(all, "chamine")
  assert(party.equip(all, fight.party.heroes[TIAO], "amuleto", "dente-de-alho"))
  for _, i in ipairs({DALVA, NARA}) do fight.party.heroes[i].hp = 0 end
  local resisted = false
  for _ = 1, 20 do if first(assert(rules.advance(all, turn(all, fight, RAT))), "resist") then resisted = true end fight.party.heroes[TIAO].hp = 20 end
  assert(resisted, "o amuleto resiste")
end)

teste("sono: perde a vez, e acorda com um golpe ou com o remédio", function()
  local all = calm()
  local fight = start(all, "ratos")
  fight.status[DALVA].states.sono = 2
  turn(all, fight, DALVA)
  equal(#rules.options(all, fight), 0, "quem dorme não escolhe")
  assert(first(assert(rules.advance(all, fight)), "lost_turn"), "perde a vez")
  equal(fight.status[DALVA].states.sono, 1, "turnos que faltam")
  assert(first(assert(rules.act(all, turn(all, fight, NARA), {kind = "item", item = "folha-amarga", target = DALVA})), "over"), "o remédio acorda")
  fight.status[RAT].states.sono = 2
  assert(first(assert(rules.act(all, turn(all, fight, TIAO), {kind = "attack", target = RAT})), "over"), "o golpe acorda")
end)

teste("firmeza e alento: a força do estado entra na conta, e o de quem usa não gasta a própria vez", function()
  local all = calm()
  local fight = turn(all, start(all, "escoras", 5), TIAO)
  local before = rules.stats(all, fight, DALVA).defense
  assert(rules.act(all, fight, {kind = "skill", skill = "fincar-o-pe"}))
  equal(rules.stats(all, fight, DALVA).defense, before * 1.6, "defesa")
  equal(fight.status[TIAO].states.firmeza, fight.status[DALVA].states.firmeza, "turnos de quem usou e dos outros")
  fight.party.heroes[TIAO].hp = 10
  assert(rules.act(all, turn(all, fight, NARA), {kind = "skill", skill = "roda-de-ervas"}))
  local hp = fight.party.heroes[TIAO].hp
  assert(hp > 10, "a cura de todos")
  local heal = first(assert(rules.act(all, turn(all, fight, TIAO), {kind = "defend"})), "heal")
  equal(heal.amount, math.floor(rules.stats(all, fight, TIAO).hp * 8 / 100), "alento")
  equal(fight.party.heroes[TIAO].hp, hp + heal.amount, "vida")
end)

teste("vitória: experiência para quem está de pé, nível, golpe novo, dinheiro e item", function()
  local all = calm({["classe lanterneira xp"] = 10, ["inimigo rato-de-sal xp"] = 7, ["inimigo rato-de-sal chance"] = 100})
  local group = common.group(all, 1)
  local before = text(group)
  local fight = assert(rules.start(all, group, "ratos", 1))
  fight.foes[1].hp, fight.foes[2].hp, fight.party.heroes[NARA].hp = 1, 0, 0
  turn(all, fight, DALVA).party.heroes[DALVA].hp = 20
  local notices = assert(rules.act(all, fight, {kind = "attack", target = RAT}))
  equal(said(notices), "attack hit fallen won xp level learned xp money found found", "avisos em ordem")
  local dalva = fight.party.heroes[DALVA]
  equal(dalva.level .. " " .. dalva.xp, "2 4", "nível e sobra da experiência")
  equal(first(notices, "learned").name, "labareda", "golpe")
  equal(dalva.hp, 20 + 5, "a vida cresce o que o cheio cresceu")
  equal(fight.party.heroes[TIAO].xp, 14, "Tião")
  equal(fight.party.heroes[NARA].xp, 0, "quem caiu não aprende")
  equal(fight.party.money, 6, "dinheiro")
  equal(fight.party.bag.caldo, 5, "caldos")
  equal(text(group), before, "o grupo de fora não muda")
  equal(party.flaw(all, fight.party), nil, "o grupo que volta serve de novo")
  assert(rules.start(all, fight.party, "ratos", 2))
end)

teste("nível: mais de um de uma vez, e no último a experiência para", function()
  local all = calm({["ajuste batalha nivel_maximo"] = 6})
  local group = common.group(all, 1)
  local levels = 0
  party.gain(all, group.heroes[1], 50 + 100 + 149, function(what) if what == "level" then levels = levels + 1 end end)
  equal(levels .. " " .. group.heroes[1].level .. " " .. group.heroes[1].xp, "2 3 149", "níveis")
  party.gain(all, group.heroes[1], 99999, function() end)
  equal(group.heroes[1].level .. " " .. group.heroes[1].xp, "6 0", "o último")
end)

teste("derrota: cai o último herói, e não se ganha nada", function()
  local all = calm()
  local fight = start(all, "ratos")
  for _, hero in ipairs(fight.party.heroes) do hero.hp = 0 end
  fight.party.heroes[TIAO].hp = 1
  local notices = assert(rules.advance(all, turn(all, fight, RAT)))
  equal(said(notices):match("hit fallen lost$"), "hit fallen lost", "avisos: " .. said(notices))
  equal(fight.stage, "lost", "fim")
  equal(#rules.options(all, fight), 0, "opções depois do fim")
end)

-- Ninguém faz mais nada depois do fim: o que se fez decide, e o veneno de quem fez já não conta.
teste("envenenado que derruba o último inimigo vence, aprende e fica de pé, sozinho ou com outros", function()
  local all = calm()
  for _, alone in ipairs({true, false}) do
    for _, action in ipairs({{kind = "attack", target = RAT}, {kind = "skill", skill = "machadada", target = RAT}, {kind = "item", item = "lampiao"}}) do
      local fight = start(all, "ratos")
      fight.foes[1].hp, fight.foes[2].hp, fight.party.bag.lampiao = 1, 0, 1
      fight.party.heroes[TIAO].hp, fight.status[TIAO].states.veneno = 1, 3
      if alone then fight.party.heroes[DALVA].hp, fight.party.heroes[NARA].hp = 0, 0 end
      local notices = assert(rules.act(all, turn(all, fight, TIAO), action))
      equal(fight.stage, "won", "fim")
      equal(fight.party.heroes[TIAO].hp, 1, "vida")
      equal(fight.party.heroes[TIAO].xp, 14, "experiência")
      equal(first(notices, "hurt"), nil, "veneno depois do fim")
      equal(rules.flaw(all, fight), nil, "a luta que acabou")
    end
  end
end)

teste("inimigo envenenado que derruba o último herói vence, e nada vem depois da derrota", function()
  local all = calm()
  local fight = start(all, "ratos")
  for _, hero in ipairs(fight.party.heroes) do hero.hp = 0 end
  fight.party.heroes[TIAO].hp, fight.foes[1].hp, fight.foes[2].hp, fight.status[RAT].states.veneno = 1, 1, 0, 3
  local notices = assert(rules.advance(all, turn(all, fight, RAT)))
  equal(fight.stage, "lost", "fim")
  equal(fight.foes[1].hp, 1, "a vida do inimigo")
  equal(notices[#notices].what, "lost", "o último aviso")
end)

teste("o veneno também acaba a luta: o último inimigo que cai por ele dá a vitória, e o último herói, a derrota", function()
  local all = calm()
  local fight = start(all, "ratos")
  fight.foes[1].hp, fight.foes[2].hp, fight.status[RAT].states.veneno = 1, 0, 3
  assert(rules.advance(all, turn(all, fight, RAT)))
  equal(fight.stage, "won", "o inimigo")
  fight = start(all, "ratos")
  for _, hero in ipairs(fight.party.heroes) do hero.hp = 0 end
  fight.party.heroes[TIAO].hp, fight.status[TIAO].states.veneno = 1, 3
  assert(rules.act(all, turn(all, fight, TIAO), {kind = "defend"}))
  equal(fight.stage, "lost", "o herói")
end)

teste("quem foge envenenado foge: o veneno não conta mais", function()
  local all = calm({["ajuste batalha fuga"] = 100})
  local fight = start(all, "ratos")
  fight.party.heroes[TIAO].hp, fight.status[TIAO].states.veneno = 1, 3
  local notices = assert(rules.act(all, turn(all, fight, TIAO), {kind = "flee"}))
  equal(said(notices), "fled", "avisos")
  equal(fight.party.heroes[TIAO].hp, 1, "vida")
end)

teste("luta em que ninguém cai acaba em derrota na última rodada, e assim se guarda", function()
  local all = calm({["ajuste batalha rodadas_ate"] = 4, ["ajuste batalha dano_minimo"] = 0, ["golpe atacar forca"] = 0, ["golpe atacar soma"] = 1,
    ["inimigo rato-de-sal decisoes"] = {"morde"}, ["golpe mordida forca"] = 0, ["golpe mordida soma"] = 1})
  local fight, notices, rounds = start(all, "ratos"), nil, 1
  while fight.stage == "choose" or fight.stage == "auto" do
    equal(rules.flaw(all, fight), nil, "no meio")
    notices = fight.stage == "auto" and assert(rules.advance(all, fight)) or assert(rules.act(all, fight, {kind = "defend"}))
    if first(notices, "round") then rounds = rounds + 1 end
  end
  equal(rounds .. " " .. fight.round .. " " .. fight.stage, "4 4 lost", "rodadas e fim")
  equal(said(notices):match("exhausted lost$"), "exhausted lost", "avisos")
  equal(rules.flaw(all, fight), nil, "a que acabou")
end)

teste("o chefe muda de fase com a vida, e um golpe só pode passar por duas", function()
  local all = calm()
  local fight = turn(all, start(all, "farol-de-dentro", 6), TIAO)
  local boss = fight.foes[1]
  local quick = rules.stats(all, fight, RAT).agility
  boss.hp = math.floor(boss.hp * 0.65) + 1
  fight.status[RAT].states.cegueira = 2
  local notices = assert(rules.act(all, fight, {kind = "attack", target = RAT}))
  equal(first(notices, "phase").name, "chamas-apagadas", "fase")
  equal(next(fight.status[RAT].states), nil, "os estados de antes acabam")
  equal(rules.stats(all, fight, RAT).agility, quick * 1.2, "agilidade da fase")
  equal(text(rules.decisions(all, fight, RAT)), text(all.fase["chamas-apagadas"].decisoes), "regras da fase")
  turn(all, fight, TIAO)
  boss.phase, boss.hp = "", math.floor(all.inimigo["apaga-luz"].vida * 0.3) + 1
  notices = assert(rules.act(all, fight, {kind = "attack", target = RAT}))
  equal(boss.phase, "so-o-oco", "a última")
  equal(select(2, said(notices):gsub("phase", "")), 2, "avisos de fase")
end)

-- Quantas vezes, em cem, este inimigo faz cada golpe na situação que `set` monta.
local function habits(all, foes, i, set)
  local count, targets = {}, {}
  for seed = 1, 100 do
    coroutine.yield()
    local fight = start(all, foes, 4, seed * 7)
    set(fight)
    local notice = assert(rules.advance(all, turn(all, fight, i)))[1]
    count[notice.name] = (count[notice.name] or 0) + 1
    targets[notice.target or 0] = (targets[notice.target or 0] or 0) + 1
  end
  return count, targets
end

teste("o inimigo decide pelas fichas: peso, condição, fôlego e mira", function()
  local all = calm()
  local none = function() end
  local count = habits(all, "ratos", RAT, none)
  assert(count.mordida > 50 and count.mordida < 82 and count.mordida + count.bote == 100, "pesos 20 e 10: " .. text(count))
  count = habits(all, "escoras", RAT, none)
  equal(count.seiva, nil, "ninguém ferido, ninguém cura")
  local targets
  count, targets = habits(all, "escoras", RAT, function(fight) fight.foes[2].hp = 5 end)
  assert(count.seiva > 40 and targets[RAT + 1] == count.seiva, "cura o ferido: " .. text(count))
  equal(habits(all, "escoras", RAT, function(fight) fight.foes[2].hp, fight.foes[1].energy = 5, 4 end).seiva, nil, "sem fôlego não cura")
  count = habits(all, "poco", RAT + 1, function(fight) for i = 1, 3 do fight.status[i].states.sono = 1 end end)
  equal(count.pio, nil, "todos já dormem")
  assert(habits(all, "turno-da-noite", RAT, function(fight) fight.foes[1].hp = 20 end).bote, "com pouca vida, desespera")
  equal(habits(all, "turno-da-noite", RAT, none).bote, nil, "e antes não")
  count, targets = habits(all, "turno-da-noite", RAT, function(fight) fight.party.heroes[1].hp, fight.party.heroes[2].hp = 5, 5 end)
  assert(targets[NARA] > count.picareta, "a picareta vai em quem tem mais vida: " .. text(targets))
  count = habits(all, "farol-de-dentro", RAT, function(fight) fight.round = 2 end)
  equal(count["noite-fechada"], nil, "só de três em três rodadas")
  assert(habits(all, "farol-de-dentro", RAT, function(fight) fight.round = 3 end)["noite-fechada"] > 45, "na terceira rodada")
end)

teste("as regras de sozinho e de menos vida", function()
  local all = calm({["inimigo morcego-cego decisoes"] = {"morde-o-fraco", "pia-sozinho"}})
  equal(habits(all, "poco", RAT + 1, function() end).pio, nil, "acompanhado")
  local _, targets = habits(all, "poco", RAT + 1, function(fight) fight.party.heroes[NARA].hp = 3 end)
  equal(targets[NARA], 100, "sempre no de menos vida")
  assert(habits(all, "poco", RAT + 1, function(fight) fight.foes[1].hp = 0 end).pio > 40, "sozinho")
end)

teste("um inimigo e um golpe novos, só com ficha", function()
  local all = calm({
    ["golpe cabecada"] = "mordida", ["golpe cabecada nome"] = "Cabeçada", ["golpe cabecada forca"] = 3,
    ["decisao cabeceia"] = "morde", ["decisao cabeceia golpe"] = "cabecada",
    ["inimigo bode-da-mina"] = "rato-de-sal", ["inimigo bode-da-mina nome"] = "Bode da mina", ["inimigo bode-da-mina decisoes"] = {"cabeceia"},
    ["grupo bodes"] = "ratos", ["grupo bodes inimigos"] = {"bode-da-mina"},
  })
  local notice = assert(rules.advance(all, turn(all, start(all, "bodes"), RAT)))[1]
  equal(notice.name, "cabecada", "golpe")
end)

teste("equipar muda as forças, devolve o de antes e recusa o que não serve", function()
  local all = calm()
  local group = common.group(all, 1)
  local nara = group.heroes[NARA]
  equal(party.equip(all, nara, "amuleto", "figa"), "", "o de antes")
  equal(select(2, party.equip(all, nara, "arma", "foice-de-prata")), "foice-de-prata pede o nível 4", "nível")
  equal(select(2, party.equip(all, nara, "arma", "machado-de-lenha")), "raizeira não usa machado-de-lenha", "classe")
  equal(select(2, party.equip(all, nara, "roupa", "figa")), "figa se veste em amuleto", "lugar")
  local before = party.stats(all, nara).attack
  equal(party.equip(all, nara, "arma", ""), "foice-curta", "tirar")
  equal(party.stats(all, nara).attack, before - 3, "ataque")
end)

teste("grupo que não serve não começa luta", function()
  local all = calm()
  local group = common.group(all, 1)
  equal(select(2, rules.start(all, group, "gatos", 1)), "não há o grupo de inimigos gatos", "inimigos")
  equal(select(2, rules.start(all, group, "ratos", 1.5)), "a semente é um inteiro", "semente")
  for _, hero in ipairs(group.heroes) do hero.hp = 0 end
  equal(select(2, rules.start(all, group, "ratos", 1)), "ninguém do grupo está de pé", "caídos")
  group.bag.pedra = 1
  equal(select(2, rules.start(all, group, "ratos", 1)), "grupo: bag: não há o item pedra", "bolsa")
  equal(select(2, party.new(all, {"dalva", "dalva"}, 1)), "dalva está duas vezes no grupo", "repetido")
  equal(select(2, party.new(all, {"zeca"}, 1)), "não há o herói zeca", "herói")
end)

teste("item fora da luta: a mesma conta, em um ou em todos, e o que não muda nada não se gasta", function()
  local all = calm({
    ["golpe beber-caldo forca"] = 2, ["golpe beber-caldo soma"] = 1, ["golpe beber-caldo usa"] = "espirito",
    ["golpe rodada"] = "beber-caldo", ["golpe rodada alvo"] = "todos os aliados", ["golpe rodada soma"] = 0, ["golpe rodada forca"] = 1, ["golpe rodada usa"] = "espirito", ["item panela"] = "caldo", ["item panela golpe"] = "rodada",
  })
  local function group(hp) local g = common.group(all, 3, nil, {caldo = 2, panela = 1, ["sal-grosso"] = 1, cafe = 1}) for i, h in ipairs(g.heroes) do h.hp = hp[i] end return g end
  local one = group({5, 5, 5})
  local spirit = party.stats(all, one.heroes[2]).spirit
  local after, notices = rules.use(all, one, "caldo", 2)
  equal(after.heroes[2].hp, math.min(party.stats(all, one.heroes[2]).hp, 5 + math.floor(spirit * 2) + 1), "a força entra na conta")
  equal(one.heroes[2].hp, 5, "o grupo de fora não muda") equal(after.bag.caldo, 1, "gasta um") equal(notices[1].what, "heal", "aviso")
  after = rules.use(all, group({5, 0, 5}), "panela", 1)
  assert(after.heroes[1].hp > 5 and after.heroes[3].hp > 5, "pega todos") equal(after.heroes[2].hp, 0, "menos o caído") equal(after.bag.panela, nil, "a última some")
  after = rules.use(all, group({5, 0, 5}), "sal-grosso", 2)
  assert(after.heroes[2].hp > 0, "levanta")
  equal(select(2, rules.use(all, group({5, 0, 5}), "sal-grosso", 1)), "não muda nada", "de pé não se levanta")
  equal(select(2, rules.use(all, group({5, 0, 5}), "caldo", 2)), "não muda nada", "o caído não bebe")
  equal(select(2, rules.use(all, group({5, 5, 5}), "cafe", 1)), "não muda nada", "fôlego cheio")
  equal(select(2, rules.use(all, group({5, 5, 5}), "folha-amarga", 1)), "não há este item na bolsa", "sem ele")
end)
