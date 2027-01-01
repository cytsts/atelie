-- SPDX-License-Identifier: MIT
-- O menu de fora da luta: o grupo, a bolsa, o que cada um veste, e guardar. Cada cena em que se anda o diz em [cena], `script.arquivo`.
local cards, party, rules, words = incluir("batalha/cards.lua"), incluir("batalha/party.lua"), incluir("batalha/rules.lua"), incluir("batalha/words.lua")
local all, group
local lines, chosen, wearing = {}, nil, nil                 -- as linhas da lista à frente; o item escolhido; e de quem, e onde, se troca a roupa

local function called(kind, card) return words.of(all[kind][card].nome, texto) end
local function put(id, field, value) mudar_na_tela(id, field, value, "grupo") end
local function play(sound) tocar{arquivo = "som/" .. sound .. ".wav", volume = 0.6} end
local function list(id, about, text)
  local said = {}
  for i, line in ipairs(lines) do said[i] = line.said end
  put(id, "itens", said); put(id, "escolhido", 0); put(about, "texto", text)
end

local function show_party()
  for i = 1, 3 do
    local hero = group.heroes[i]
    put("heroi" .. i, "visivel", hero ~= nil)
    if hero then
      local stats, needed, known = party.stats(all, hero), party.needed(all, hero), {}
      for _, skill in ipairs(party.skills(all, hero)) do known[#known + 1] = called("golpe", skill) end
      local said = {texto("grupo.heroi", called("heroi", hero.card), called("classe", all.heroi[hero.card].classe), hero.level), texto("grupo.vida", hero.hp, stats.hp, hero.energy, stats.energy),
        texto("grupo.forcas", stats.attack, stats.defense, stats.spirit, stats.agility), texto("grupo.sabe", table.concat(known, ", "))}
      if needed then said[#said + 1] = texto("grupo.falta", needed - hero.xp, hero.level + 1) end
      put("heroi" .. i, "texto", table.concat(said, "\n"))
    end
  end
end

-- ---- a bolsa ----
local show_bag
-- O que um item faz fora da luta: devolve o herói mudado, ou nada se não adianta. Só cura certa, fôlego e quem se levanta; o resto é da luta.
local function useful(skill) return skill.soma > 0 and skill.tipo == "cura" or skill.folego > 0 end
local function drink(hero, skill)
  local stats, hp, energy = party.stats(all, hero), hero.hp, hero.energy
  if hp == 0 and not skill.levanta then return false end
  if skill.levanta and hp > 0 then return false end
  if skill.tipo == "cura" then hero.hp = math.min(stats.hp, hp + skill.soma) end
  hero.energy = math.min(stats.energy, energy + skill.folego)
  return hero.hp ~= hp or hero.energy ~= energy
end
local function ask_hero(item)
  chosen, lines = item, {}
  local card = all.item[item]
  for i, hero in ipairs(group.heroes) do
    local stats, who = party.stats(all, hero), called("heroi", hero.card)
    lines[i] = {said = texto("luta.forca", who, hero.hp, stats.hp, hero.energy), run = function()
      if not drink(hero, all.golpe[card.golpe]) then play("erro") return put("sobre_item", "texto", texto("grupo.nao_precisa", who)) end
      group.bag[item] = group.bag[item] > 1 and group.bag[item] - 1 or nil
      mudar_grupo(group)
      play("poder")
      show_party()
      show_bag(texto("grupo.usou", who, called("item", item)))
    end}
  end
  put("voltar", "visivel", true)
  list("itens", "sobre_item", texto("grupo.em_quem", words.of(card.sobre, texto)))
end
function show_bag(said)
  chosen, lines = nil, {}
  for _, item in ipairs(all.names.item) do
    if group.bag[item] then
      local card = all.item[item]
      lines[#lines + 1] = {said = texto("luta.tem", called("item", item), group.bag[item]), run = function()
        if useful(all.golpe[card.golpe]) then ask_hero(item) else play("erro") put("sobre_item", "texto", texto("grupo.so_na_luta", words.of(card.sobre, texto))) end
      end}
    end
  end
  put("dinheiro", "texto", texto("grupo.dinheiro", group.money))
  put("voltar", "visivel", false)
  list("itens", "sobre_item", said or texto(#lines > 0 and "grupo.escolha_item" or "grupo.vazia"))
end

-- ---- o que se veste ----
local show_gear
local function change(hero, slot, gear)
  local before = hero.gear[slot]
  assert(party.equip(all, hero, slot, gear))
  if gear ~= "" then dar_item(gear, -1) end
  if before ~= "" then dar_item(before, 1) end
  group.bag = grupo().bag
  mudar_grupo(group)
  play("escolher")
  show_party()
  local who = called("heroi", hero.card)
  show_gear(gear ~= "" and texto("grupo.vestiu", who, called("equipamento", gear)) or texto("grupo.tirou", who, called("equipamento", before)))
end
local function ask_gear(hero, slot)
  wearing, lines = slot, {}
  local class = all.heroi[hero.card].classe
  for _, name in ipairs(all.names.equipamento) do
    local card = all.equipamento[name]
    if card.lugar == slot and quantos(name) > 0 and (#card.classes == 0 or cards.has(card.classes, class)) then
      if card.nivel > hero.level then lines[#lines + 1] = {said = texto("grupo.pede_nivel", called("equipamento", name), card.nivel), run = function() play("erro") end}
      else lines[#lines + 1] = {said = called("equipamento", name), run = function() change(hero, slot, name) end} end
    end
  end
  local none = #lines == 0
  if hero.gear[slot] ~= "" then lines[#lines + 1] = {said = texto("grupo.tirar"), run = function() change(hero, slot, "") end} end
  put("voltar", "visivel", true)
  list("roupas", "sobre_roupa", none and texto("grupo.sem_troca") or texto("grupo.lugar", called("heroi", hero.card), texto("grupo." .. slot), hero.gear[slot] == "" and texto("grupo.nada") or called("equipamento", hero.gear[slot])))
end
function show_gear(said)
  wearing, lines = nil, {}
  for _, hero in ipairs(group.heroes) do
    for _, slot in ipairs(cards.slots) do
      local on = hero.gear[slot]
      lines[#lines + 1] = {said = texto("grupo.lugar", called("heroi", hero.card), texto("grupo." .. slot), on == "" and texto("grupo.nada") or called("equipamento", on)), run = function() ask_gear(hero, slot) end}
    end
  end
  put("voltar", "visivel", false)
  list("roupas", "sobre_roupa", said or texto("grupo.escolha_lugar"))
end

-- ---- o que o jogador manda ----
local function front(part)
  if part == "bolsa" then show_bag() elseif part == "vestir" then show_gear() else put("voltar", "visivel", false) end
end
local function open()
  if em_evento() or tela_aberta() == "grupo" then return end
  all, group = all or assert(cards.load(ficha, fichas)), grupo()
  abrir_tela("grupo")
  put("recado", "texto", texto("grupo.perde"))
  show_party()
  front(ler_da_tela("partes", "escolhida", "grupo"))
  play("carta")
end
function comeco() abrir_tela("andar") end
function pausa() open() end
function acionou(what, value, screen)
  if screen == "andar" and what == "grupo" then return open() end
  if screen ~= "grupo" then return end
  if what == "partes" then front(value)
  elseif (what == "itens" or what == "roupas") and lines[value] then lines[value].run()
  elseif what == "voltar" then front(chosen and "bolsa" or "vestir")
  elseif what == "fechar" then fechar_tela("grupo")
  elseif what == "guardar" then
    local why = guardar({})
    play(why and "erro" or "salvar")
    put("recado", "texto", why and texto("grupo.nao_guardou", why) or texto("grupo.guardou"))
  elseif what == "opcoes" then fechar_tela("grupo") abrir_opcoes()  -- ao voltar, os textos daqui estariam no idioma de antes
  elseif what == "sair" then abrir("cenas/inicio.cena.toml") end
end
