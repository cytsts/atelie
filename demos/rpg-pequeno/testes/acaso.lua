-- SPDX-License-Identifier: MIT
-- Fichas sorteadas, e lutas com elas até o fim: o que cards.load aceita nunca dá erro, nunca estraga a luta e nunca deixa uma sem fim.
local common = incluir("testes/apoio/comum.lua")
local rules, cards = common.rules, common.cards
local words = incluir("batalha/words.lua")

-- Um jogo inteiro de fichas, dentro das regras de cards.load e dos limites dos tipos, com os extremos no meio dos comuns.
local function invent(draw)
  local function pick(...) return (select(draw(select("#", ...)), ...)) end
  local function yes() return draw(2) == 1 end
  local function some(prefix, many, most)                   -- até `most` nomes, sem repetir
    local list = {}
    for i = 1, many do if #list < most and yes() then list[#list + 1] = prefix .. i end end
    return list
  end
  local function one(prefix, many) return yes() and prefix .. draw(many) or "" end
  local function times() return pick(0, 0.3, 1, 1, 1.5, 5) end
  local all = {ajuste = {}, elemento = {}, estado = {}, golpe = {}, item = {}, equipamento = {}, classe = {}, heroi = {}, decisao = {}, fase = {}, inimigo = {}, grupo = {}}

  all.ajuste.batalha = {ataque = "bate", rodadas_ate = pick(1, 5, 30), defesa_metade = pick(1, 30, 999), dano_minimo = pick(0, 1, 99), variacao = pick(0, 10, 90),
    critico = pick(0, 5, 100), critico_forca = pick(1, 5), forte = pick(1, 5), fraco = pick(0, 1), guarda = pick(0, 0.5, 1), guarda_folego = pick(0, 2, 99),
    acerto_agilidade = pick(0, 1, 10), acerto_minimo = pick(0, 25), acerto_maximo = pick(25, 100), fuga = pick(0, 50), fuga_cresce = pick(0, 20), item_ate = pick(1, 99)}
  for i = 1, 3 do all.elemento["e" .. i] = {nome = "E", forte = {"e" .. i % 3 + 1}, fraco = some("e", i % 3, 1)[1] and {"e" .. (i + 1) % 3 + 1} or {}} end
  for i = 1, 5 do
    local least = pick(1, 2, 20)
    all.estado["s" .. i] = {nome = "S", pega = "tem", passa = "perdeu", turnos_de = least, turnos_ate = pick(least, 20), vida = pick(-100, -10, -1, 0, 0, 8, 100), perde_vez = draw(3) == 1,
      acorda = yes(), ataque = times(), defesa = times(), espirito = times(), agilidade = times(), acerto = pick(-100, 0, 0, 100)}
  end
  local function skill(kind, free)
    local friendly = kind == "cura" or kind == "efeito" and yes()
    local card = {nome = "G", tipo = kind, alvo = friendly and pick("um aliado", "todos os aliados", "quem usa") or pick("um inimigo", "todos os inimigos"),
      custo = free and 0 or pick(0, 3, 10, 999), nivel = pick(1, 1, 5), usa = pick("ataque", "espirito"), forca = pick(0, 0.5, 1, 1, 10), soma = pick(0, 0, 20, 9999),
      acerto = pick(1, 80, 100), elemento = one("e", 3), estado = one("s", 5), chance = pick(0, 50, 100), tira = some("s", 5, 3), folego = pick(0, 0, 10, 999)}
    if card.forca == 0 and card.soma == 0 then card.soma = 1 end
    if kind == "efeito" and card.estado == "" then card.estado = "s1" end
    card.levanta = kind == "cura" and card.alvo ~= "quem usa" and yes()
    return card
  end
  all.golpe.bate = {nome = "B", forca = pick(0.1, 1, 10)}
  for i = 1, 12 do
    all.golpe["g" .. i] = skill(pick("dano", "dano", "cura", "efeito"))
    all.golpe["u" .. i] = skill(pick("dano", "cura", "efeito"), true)
  end
  for i = 1, 6 do all.item["i" .. i] = {nome = "I", golpe = "u" .. draw(12)} end
  for i = 1, 6 do
    all.equipamento["q" .. i] = {nome = "Q", lugar = cards.slots[i % 3 + 1], nivel = i > 3 and pick(1, 5) or 1, vida = pick(0, 999), folego = pick(0, 50), ataque = pick(0, 10, 999),
      defesa = pick(0, 10, 999), agilidade = pick(0, 10, 999), elemento = one("e", 3), protege = some("e", 3, 2), resiste = some("s", 5, 2)}
  end
  for i = 1, 3 do
    all.classe["c" .. i] = {nome = "C", vida = pick(1, 30, 9999), vida_cresce = pick(0, 2.5), folego = pick(0, 20), ataque = pick(1, 10, 9999), defesa = pick(1, 10, 9999),
      espirito = pick(1, 10, 9999), agilidade = pick(1, 10, 9999), xp = pick(1, 50), xp_cresce = pick(0, 50), golpes = some("g", 12, 12)}
    all.heroi["h" .. i] = {nome = "H", classe = "c" .. i, arma = "", roupa = "", amuleto = ""}
    for at = 1, 3 do if yes() then all.heroi["h" .. i][cards.slots[at % 3 + 1]] = "q" .. at end end
  end

  -- As decisões: as n servem sempre e de graça, e as d, às vezes. O golpe que a condição pede é o primeiro que serve.
  local function fitting(fits)
    local first = draw(24)
    for i = 0, 23 do
      local at = (first + i - 1) % 24
      local name = (at < 12 and "u" or "g") .. at % 12 + 1
      if all.golpe[name].custo <= 10 and fits(all.golpe[name]) then return name end
    end
  end
  for i = 1, 3 do
    all.decisao["n" .. i] = {golpe = fitting(function(card) return not card.levanta and card.custo == 0 end) or "bate", mira = pick("qualquer", "menos vida", "mais vida"), peso = pick(1, 10, 100)}
  end
  for i = 1, 8 do
    local when = pick("sempre", "vida ate", "aliado ferido", "alvo sem estado", "de tantas em tantas rodadas", "sozinho")
    local name = when == "aliado ferido" and fitting(cards.friendly) or when == "alvo sem estado" and fitting(function(card) return card.estado ~= "" end)
    if not name and (when == "aliado ferido" or when == "alvo sem estado") then when = "sozinho" end
    all.decisao["d" .. i] = {golpe = name or fitting(function() return true end), quando = when, valor = pick(1, 3, 50, 100), mira = pick("qualquer", "menos vida", "mais vida"), peso = pick(1, 10, 100)}
  end
  local function choices()
    local list = some("d", 8, 6)
    table.insert(list, draw(#list + 1), "n" .. draw(3))
    return list
  end
  for i = 1, 3 do
    all.fase["f" .. i] = {nome = "F", aviso = "Muda.", vida_ate = 100 - 25 * i, decisoes = choices(), ataque = times(), defesa = times(), espirito = times(), agilidade = times(),
      elemento = one("e", 3), depois = i < 3 and yes() and "f" .. i + 1 or ""}
  end
  for i = 1, 4 do
    all.inimigo["m" .. i] = {nome = "M", vida = pick(1, 40, 300, 99999), folego = pick(10, 20), ataque = pick(0, 10, 999), defesa = pick(0, 10, 999), espirito = pick(0, 10, 999),
      agilidade = pick(0, 10, 999), elemento = one("e", 3), resiste = some("s", 5, 2), decisoes = choices(), fase = one("f", 3), xp = pick(0, 5, 99999), deixa = one("i", 6), chance = pick(0, 100)}
  end
  all.grupo.todos = {nome = "T", inimigos = {}, foge = yes()}
  for i = 1, draw(5) do all.grupo.todos.inimigos[i] = "m" .. draw(4) end
  return all
end

-- Quem aperta qualquer coisa: uma opção ao acaso, num alvo ao acaso. Fugir, só às vezes, para a luta andar.
local function anything(all, fight, draw)
  local open = {}
  for _, option in ipairs(rules.options(all, fight)) do
    if not option.why and (option.kind ~= "flee" or draw(3) == 1) then open[#open + 1] = option end
  end
  local option = open[draw(#open)]
  return common.request(option, option.targets and option.targets[draw(#option.targets)])
end

-- Quem derruba o último de um lado acaba a luta ali: o aviso seguinte é o do fim, e depois dele só vêm os ganhos de quem venceu.
local GAINS = {xp = true, level = true, learned = true, money = true, found = true}
local function last_blow(fight)
  local up, over = {[true] = #rules.living(fight, "heroes"), [false] = #fight.foes}, nil
  return function(notice)
    if over then return over == "won" and GAINS[notice.what] end
    if (up[true] == 0 or up[false] == 0) and notice.what ~= (up[true] == 0 and "lost" or "won") then return false end
    local change = notice.what == "fallen" and -1 or notice.what == "raised" and 1
    if change then up[rules.is_hero(fight, notice.target)] = up[rules.is_hero(fight, notice.target)] + change end
    if notice.what == "won" or notice.what == "lost" or notice.what == "fled" then over = notice.what end
    return true
  end
end

teste("com fichas sorteadas, nenhuma luta dá erro, se estraga ou fica sem fim", function()
  local ends, seen, count = {won = 0, lost = 0, fled = 0}, {}, 0
  for seed = 1, 250 do
    coroutine.yield()
    local draw = common.random(seed)
    local all, flaws = cards.load(common.reader(nil, invent(draw)))
    assert(all, "semente " .. seed .. ", fichas recusadas: " .. (flaws and table.concat(flaws, "\n") or ""))
    local team, bag = {}, {}
    for i = 1, draw(3) do team[i] = "h" .. i end
    for _, name in ipairs(all.names.item) do bag[name] = 1 end
    for _, play in ipairs({common.play, anything}) do
      coroutine.yield()
      local group = common.group(all, draw(6), team, bag)
      local at = "semente " .. seed .. (play == anything and ", ao acaso" or ", o jogador simples")
      local fight, begun = assert(rules.start(all, group, "todos", seed))
      for _, notice in ipairs(begun) do seen[notice.what] = true end
      common.equal(rules.flaw(all, fight), nil, at .. ", no começo")
      local right = last_blow(fight)
      common.finish(all, fight, draw, function(_, notices, spent)
        assert(spent < 800000, at .. ", instruções: " .. spent)
        local why = rules.flaw(all, fight)
        assert(not why, at .. ": " .. tostring(why))
        for _, notice in ipairs(notices) do
          seen[notice.what] = true
          assert(right(notice), at .. ": " .. notice.what .. " depois do fim")
          assert(not (words.say(all, fight, notice, texto) or ""):find("[{}]"), at .. ": " .. notice.what)
        end
      end, play)
      ends[fight.stage], count = ends[fight.stage] + 1, count + 1
    end
  end
  dizer(string.format("%d lutas: %d vencidas, %d perdidas, %d fugas", count, ends.won, ends.lost, ends.fled))
  assert(ends.won > 50 and ends.lost > 50 and ends.fled > 5, "as fichas sorteadas deram lutas parecidas demais")
  for what in ("round turn attack skill item defend trapped fled hit miss heal energy raised state resist hurt over lost_turn fallen phase won lost exhausted xp level learned money found"):gmatch("%S+") do
    assert(seen[what], "nenhuma luta teve o aviso " .. what)
  end
end)
