-- SPDX-License-Identifier: MIT
-- Lutas inteiras: repetem, se guardam no meio, cabem no teto de instruções, e a estragada é recusada.
local common = incluir("testes/apoio/comum.lua")
local rules, equal, text = common.rules, common.equal, common.text
local words = incluir("batalha/words.lua")

teste("mesma semente e mesmas escolhas, mesmo fim; outra semente, outra luta", function()
  local all, different = assert(common.load()), 0
  for seed = 1, 12 do
    local once, again = text(common.fight(all, 5, "turno-da-noite", seed)), text(common.fight(all, 5, "turno-da-noite", seed))
    equal(once, again, "semente " .. seed)
    if text(common.fight(all, 5, "turno-da-noite", seed + 100)) ~= once then different = different + 1 end
  end
  equal(different, 12, "lutas diferentes")
end)

teste("guardar em qualquer pedido, abrir e seguir dá no mesmo, com o guardar do Ateliê", function()
  local all, compared = assert(common.load()), 0
  for _, case in ipairs({{"farol-de-dentro", 6}, {"escoras", 4}}) do
    local fight = assert(rules.start(all, common.group(all, case[2]), case[1], 5))
    local other, draw, twin = nil, common.random(3), common.random(3)
    while fight.stage == "choose" or fight.stage == "auto" do
      coroutine.yield()
      equal(guardar(fight), nil, "guardar")
      other = recuperar()
      equal(text(other), text(fight), "o que voltou")
      equal(rules.flaw(all, other), nil, "conferência")
      if fight.stage == "auto" then
        rules.advance(all, fight) rules.advance(all, other)
      else
        assert(rules.act(all, fight, common.play(all, fight, draw))) assert(rules.act(all, other, common.play(all, other, twin)))
      end
      equal(text(other), text(fight), "um passo depois")
      compared = compared + 1
    end
    equal(rules.flaw(all, fight), nil, "a luta que acabou")
  end
  assert(compared > 50, "poucos passos: " .. compared)
end)

teste("luta estragada é recusada, com o motivo", function()
  local all = assert(common.load())
  local fight = assert(rules.start(all, common.group(all, 6), "farol-de-dentro", 5))
  equal(rules.flaw(all, fight), nil, "a boa")
  for _, case in ipairs({
    {"fight.party.heroes[1].hp = 9999", "party: heroes[1].hp: vai de 0 a "}, {"fight.party.heroes[2].card = 'zeca'", "party: heroes[2].card: não há"},
    {"fight.party.heroes[2].level = 0", "party: heroes[2].level"},
    {"fight.party.heroes[1].xp = 300", "party: heroes[1].xp: não é a deste nível"},
    {"fight.party.heroes[1].gear.arma = 'figa'", "party: heroes[1].gear.arma: figa se veste em amuleto"},
    {"fight.party.bag.caldo = 0", "party: bag.caldo"},
    {"fight.party.money = -1", "party: money"}, {"fight.seed = 0.5", "seed"}, {"fight.seed = -1", "seed"}, {"fight.group = 'gatos'", "group"},
    {"fight.group = 'ratos'", "foes: o grupo tem 2"}, {"fight.stage = 'dormindo'", "stage: não há"},
    {"fight.stage = 'won'", "stage: é won, e por quem está de pé seria "}, {"fight.stage = 'fled'", "stage: é fled"},
    {"fight.foes[1].hp = -5", "foes[1].hp"}, {"fight.foes[1].phase = 'outra'", "foes[1].phase"}, {"fight.foes[1].card = 'rato-de-sal'", "foes[1]"},
    {"fight.order = {}", "order: falta"}, {"fight.order = {1, 1}", "order: cada um"}, {"fight.order = {1, 9}", "order: cada um"},
    {"fight.at = 9", "at: vai de 1"}, {"fight.status[1].states.gripe = 1", "status[1]: não há o estado gripe"},
    {"fight.status[1].states.sono = 50", "status[1].states.sono"}, {"fight.status[4] = nil", "status: são 4"}, {"fight.round = 0", "round"},
    {"fight.extra = 1", "não é uma luta"}, {"fight.party = nil", "party: o grupo tem"},
  }) do
    coroutine.yield()
    local broken = common.copy(fight)
    assert(load("local fight = ... " .. case[1]))(broken)
    local why = rules.flaw(all, broken)
    assert(why and why:find(case[2], 1, true) == 1, case[1] .. ": esperava \"" .. case[2] .. "\", e veio " .. tostring(why))
  end
  for _, other in ipairs({"texto", 3, true, {}}) do assert(rules.flaw(all, other), "passou o que não é luta") end
  assert(rules.flaw(all, nil), "passou o vazio")
end)

-- Troca cada valor da luta, um por vez, por outros: ou a conferência recusa, ou a luta segue até o fim sem erro de script.
teste("qualquer valor trocado: ou é recusado, ou a luta ainda se joga", function()
  local all = assert(common.load())
  local fight = assert(rules.start(all, common.group(all, 5), "turno-da-noite", 8))
  local draw = common.random(2)
  for _ = 1, 9 do if fight.stage == "auto" then rules.advance(all, fight) else assert(rules.act(all, fight, common.play(all, fight, draw))) end end
  fight.status[2].states.veneno = 2
  local refused, played, paths = 0, 0, {}
  local function walk(value, path)
    for key, inner in pairs(value) do
      local here = table.move(path, 1, #path, 1, {})
      here[#here + 1] = key
      paths[#paths + 1] = here
      if type(inner) == "table" then walk(inner, here) end
    end
  end
  walk(fight, {})
  for _, path in ipairs(paths) do
    for _, value in ipairs({-1, 0, 1, 2, 3.5, 1 << 60, "", "x", true, {}, "nada"}) do
      coroutine.yield()
      local broken = common.copy(fight)
      local place = broken
      for i = 1, #path - 1 do place = place[path[i]] end
      if value == "nada" then place[path[#path]] = nil else place[path[#path]] = value end
      if rules.flaw(all, broken) then refused = refused + 1 else
        played = played + 1
        local ok, why = pcall(function()
          for _ = 1, 6 do
            if broken.stage == "auto" then assert(rules.advance(all, broken)) elseif broken.stage == "choose" then assert(rules.act(all, broken, common.play(all, broken, draw))) end
          end
        end)
        assert(ok, table.concat(path, ".") .. " = " .. tostring(value) .. ": " .. tostring(why))
      end
    end
  end
  dizer(refused .. " recusadas, " .. played .. " jogadas")
  assert(refused > 400 and played > 50, "a conta não olhou o bastante")
end)

teste("cada pedido gasta no máximo 800 mil instruções, até na luta maior que as fichas deixam", function()
  local whole = restam()
  local all = assert(common.load({["grupo escoras inimigos"] = {"toco-andante", "aranha-de-fuligem", "brasa-solta", "apaga-luz", "mineiro-oco"}}))
  local most, loading = 0, whole - restam()
  for seed = 1, 20 do
    common.fight(all, 20, "escoras", seed, function(fight, _, spent)
      local before = restam()
      rules.flaw(all, fight)
      most = math.max(most, spent, before - restam())
    end)
  end
  dizer("ler as fichas: " .. loading .. "; o pedido mais caro, com a escolha do jogador: " .. most)
  assert(loading > 1000 and loading < 800000 and most > 1000 and most < 800000, "instruções: " .. loading .. " e " .. most)
end)

teste("todo aviso se escreve em português, e as contas dos avisos batem com a vida", function()
  local all, seen = assert(common.load({["ajuste batalha fuga"] = 0})), {}
  for _, foes in ipairs(all.names.grupo) do
    for seed = 1, 6 do
      local hp = {}
      common.fight(all, all.grupo[foes].nivel, foes, seed, function(fight, notices)
        for _, notice in ipairs(notices) do
          seen[notice.what] = true
          local said = words.say(all, fight, notice, texto)
          assert(said and not said:find("[{}]") and not said:find("nil") or notice.what == "turn" or notice.what == "round", notice.what .. ": " .. tostring(said))
          local i, change = notice.target, ({hit = -1, hurt = -1, heal = 1})[notice.what]
          if change and hp[i] then hp[i] = math.max(0, hp[i] + change * notice.amount) end
        end
        for i = 1, #fight.status do
          local now = rules.fighter(fight, i).hp
          if hp[i] and fight.stage ~= "won" then equal(now, hp[i], "a vida de " .. i .. " pelos avisos") end
          hp[i] = now
        end
      end)
    end
  end
  local wanted = "round turn attack skill item miss hit hurt heal raised state over resist lost_turn fallen phase won lost xp level money found"
  for what in wanted:gmatch("%S+") do
    assert(seen[what], "nenhuma luta teve o aviso " .. what)
  end
  local fight = assert(rules.start(all, common.group(all, 1), "ratos", 1))
  for _, case in ipairs({                                   -- o que o jogador simulado quase não faz
    {{what = "defend", who = 2, amount = 2}, "Tião se defende."}, {{what = "trapped", who = 3}, "Nara tenta fugir, e não dá."},
    {{what = "fled", who = 3}, "O grupo foge."},
    {{what = "energy", target = 1, amount = 12}, "Dalva ganha 12 de fôlego."},
    {{what = "learned", who = 1, name = "labareda"}, "Dalva aprende: Labareda."},
  }) do equal(words.say(all, fight, case[1], texto), case[2], case[1].what) end
  equal(words.say(all, fight, {what = "hit", target = 5, amount = 7, affinity = "strong", critical = true}, texto), "Em cheio! Rato de sal B perde 7 de vida. Pegou muito bem.", "texto")
end)

teste("equilíbrio, numa conta curta: no nível esperado, os comuns caem quase sempre e o chefe em parte", function()
  local all = assert(common.load())
  for _, foes in ipairs(all.names.grupo) do
    local card, won, fights = all.grupo[foes], 0, 60
    for seed = 1, fights do if common.fight(all, card.nivel, foes, seed).stage == "won" then won = won + 1 end end
    local share = won / fights
    assert(card.foge and share >= 0.95 or not card.foge and share > 0.35 and share < 0.85, foes .. ": venceu " .. won .. " de " .. fights)
  end
end)

-- A luta contra o chefe, com cada pedido gravado: "skill fagulha 4" é o golpe e o alvo. O fim leva também o dano de cada um, somado: sem ele, um
-- dano diferente que desse na mesma vitória passaria.
repetir("chefe", function(recorded)
  local all = assert(common.load())
  local fight = assert(rules.start(all, common.group(all, recorded.level), recorded.foes, recorded.seed))
  local damage = {0, 0, 0, 0}
  local function add(notices)
    for _, notice in ipairs(notices) do if notice.what == "hit" then damage[notice.target] = damage[notice.target] + notice.amount end end
  end
  for at = 1, #recorded.actions + 1 do
    while fight.stage == "auto" do coroutine.yield() add(rules.advance(all, fight)) end
    if recorded.actions[at] then
      local kind, name, target = recorded.actions[at]:match("^(%l+) ?([%l-]*) ?(%d*)$")
      local skill, item = kind == "skill" and name or nil, kind == "item" and name or nil
      add(assert(rules.act(all, fight, {kind = kind, skill = skill, item = item, target = math.tointeger(tonumber(target))})))
    end
  end
  equal(fight.stage, "won", "fim")
  return {fight = fight, damage = damage}
end)
