-- SPDX-License-Identifier: MIT
-- As fichas que a batalha usa, lidas de uma vez e conferidas antes da luta. O Ateliê já confere cada campo com o tipo dele; aqui se confere o
-- que só a batalha sabe: o golpe que não faz nada, a fase que volta para si mesma, o inimigo que fica sem ter o que fazer.
local cards = {}

-- Os lugares em que se veste. Cada um é também o campo do herói com o que ele veste no começo.
cards.slots = {"arma", "roupa", "amuleto"}

-- O que se lê de cada tipo. Depois do nome do campo:
--   nada: número inteiro, de zero para cima     ~ número com casas, de zero para cima     - inteiro, que pode ser negativo
--   = texto, escolha ou sim     > uma ficha do tipo dito     * uma lista delas     ! no fim: não pode ficar vazia
local FIELDS = {
  ajuste = "ataque>golpe! nivel_maximo herois_ate inimigos_ate item_ate rodadas_ate defesa_metade dano_minimo variacao critico critico_forca~ forte~ fraco~ guarda~ "
    .. "guarda_folego acerto_agilidade~ acerto_minimo acerto_maximo fuga fuga_cresce",
  elemento = "nome=! forte*elemento fraco*elemento",
  estado = "nome=! pega=! passa=! turnos_de turnos_ate vida- perde_vez= acorda= ataque~ defesa~ espirito~ agilidade~ acerto-",
  golpe = "nome=! sobre= tipo= alvo= custo nivel usa= forca~ soma acerto elemento>elemento estado>estado chance tira*estado folego levanta=",
  item = "nome=! sobre= preco golpe>golpe!",
  equipamento = "nome=! sobre= preco lugar= nivel classes*classe vida folego ataque defesa espirito agilidade elemento>elemento protege*elemento "
    .. "resiste*estado",
  classe = "nome=! vida vida_cresce~ folego folego_cresce~ ataque ataque_cresce~ defesa defesa_cresce~ espirito espirito_cresce~ agilidade "
    .. "agilidade_cresce~ xp xp_cresce golpes*golpe",
  heroi = "nome=! sobre= classe>classe! " .. table.concat(cards.slots, ">equipamento ") .. ">equipamento",
  decisao = "golpe>golpe! quando= valor mira= peso",
  fase = "nome=! aviso=! vida_ate decisoes*decisao! ataque~ defesa~ espirito~ agilidade~ elemento>elemento depois>fase desenho=",
  inimigo = "nome=! sobre= vida folego ataque defesa espirito agilidade elemento>elemento resiste*estado decisoes*decisao! fase>fase xp dinheiro "
    .. "deixa>item chance desenho= folha= tamanho",
  grupo = "nome=! inimigos*inimigo! nivel foge= fundo=",
}
local TYPES = {"ajuste", "elemento", "estado", "golpe", "item", "equipamento", "classe", "heroi", "decisao", "fase", "inimigo", "grupo"}

function cards.has(list, value)
  for _, item in ipairs(list) do if item == value then return true end end
  return false
end
local has = cards.has

-- O golpe mira o próprio lado?
function cards.friendly(skill) return skill.alvo ~= "um inimigo" and skill.alvo ~= "todos os inimigos" end

-- O defeito de um valor, olhado sozinho; nada se está certo.
local function wrong(all, value, mark, points, needed)
  if value == nil then return "o tipo da ficha não tem este campo" end
  if needed and #value == 0 then return "não pode ficar vazio" end
  if mark == "=" then return end
  if mark == ">" or mark == "*" then
    for _, name in ipairs(mark == "*" and value or {value}) do
      if name ~= "" and not all[points][name] then return "não há a ficha " .. name .. " em " .. points end
    end
    return
  end
  if type(value) ~= "number" then return "não é um número" end
  if mark ~= "-" and value < 0 then return "é negativo: " .. value end
  if mark ~= "~" and math.type(value) ~= "integer" then return "não é inteiro: " .. value end
end

-- As regras de quem decide, seja o inimigo ou uma fase dele. Precisa de uma que sirva sempre e de graça: sem ela, um dia ele fica sem ter o que fazer.
local function decisions(all, list, energy, flaw)
  local always = false
  for _, name in ipairs(list) do
    local rule = all.decisao[name]
    local skill = all.golpe[rule.golpe]
    if skill.custo > energy then flaw("decisoes", name .. " usa " .. rule.golpe .. ", que custa " .. skill.custo .. ", e o fôlego cheio é " .. energy) end
    always = always or rule.quando == "sempre" and skill.custo == 0 and not skill.levanta
  end
  if not always then flaw("decisoes", "nenhuma serve sempre e sem custo: um dia ele fica sem ter o que fazer") end
end

-- O que só se vê olhando a ficha inteira, ou a que ela aponta. Só roda se cada campo, sozinho, está certo.
local CHECK = {
  ajuste = function(all, card, flaw)
    local skill = all.golpe[card.ataque]
    if skill.tipo ~= "dano" or skill.alvo ~= "um inimigo" or skill.custo > 0 then flaw("ataque", card.ataque .. " precisa ser de dano, em um inimigo e sem custo") end
    if card.acerto_minimo > card.acerto_maximo then flaw("acerto_minimo", "passa de acerto_maximo") end
    if card.rodadas_ate < 1 then flaw("rodadas_ate", "é de 1 para cima") end
    if card.defesa_metade == 0 then flaw("defesa_metade", "é de 1 para cima") end
  end,
  elemento = function(_, card, flaw)
    for _, name in ipairs(card.forte) do if has(card.fraco, name) then flaw("fraco", name .. " também está em forte") end end
  end,
  estado = function(_, card, flaw)
    if card.turnos_de < 1 then flaw("turnos_de", "é de 1 para cima") end
    if card.turnos_de > card.turnos_ate then flaw("turnos_de", "passa de turnos_ate") end
  end,
  golpe = function(_, card, flaw)
    local friendly, power = cards.friendly(card), card.forca > 0 or card.soma > 0
    if card.tipo == "dano" and friendly then flaw("alvo", "golpe de dano mira o outro lado") end
    if card.tipo == "cura" and not friendly then flaw("alvo", "golpe de cura mira o próprio lado") end
    if card.tipo ~= "efeito" and not power then flaw("forca", "com força e soma zero, o golpe não faz nada") end
    if card.tipo == "efeito" and card.estado == "" and #card.tira == 0 and card.folego == 0 then flaw("tipo", "de efeito, e não põe nem tira estado, nem dá fôlego") end
    if card.levanta and (card.tipo ~= "cura" or card.alvo == "quem usa") then flaw("levanta", "só serve em golpe de cura que mira um aliado, ou todos") end
  end,
  item = function(all, card, flaw)
    if all.golpe[card.golpe].custo > 0 then flaw("golpe", card.golpe .. " tem custo, e o item não gasta fôlego") end
  end,
  classe = function(_, card, flaw)
    if card.vida < 1 then flaw("vida", "é de 1 para cima") end
    if card.xp < 1 then flaw("xp", "é de 1 para cima") end
  end,
  heroi = function(all, card, flaw)
    for _, slot in ipairs(cards.slots) do
      local gear = all.equipamento[card[slot]]
      if gear then
        if gear.lugar ~= slot then flaw(slot, card[slot] .. " se veste em " .. gear.lugar) end
        if gear.nivel > 1 then flaw(slot, card[slot] .. " pede o nível " .. gear.nivel .. ", e é do começo") end
        if #gear.classes > 0 and not has(gear.classes, card.classe) then flaw(slot, card.classe .. " não usa " .. card[slot]) end
      end
    end
  end,
  decisao = function(all, card, flaw)
    local skill, when = all.golpe[card.golpe], card.quando
    if card.peso < 1 then flaw("peso", "é de 1 para cima") end
    if (when == "vida ate" or when == "aliado ferido" or when == "de tantas em tantas rodadas") and card.valor < 1 then flaw("valor", "falta dizer quanto, em " .. when) end
    if when == "aliado ferido" and not cards.friendly(skill) then flaw("golpe", card.golpe .. " mira o outro lado, e a regra é de aliado ferido") end
    if when == "alvo sem estado" and skill.estado == "" then flaw("golpe", card.golpe .. " não põe estado nenhum") end
  end,
  inimigo = function(all, card, flaw)
    if card.vida < 1 then flaw("vida", "é de 1 para cima") end
    decisions(all, card.decisoes, card.folego, flaw)
    local seen, name, last, trail = {}, card.fase, 100, {}
    while name ~= "" do
      trail[#trail + 1] = name
      if seen[name] then return flaw("fase", "as fases dão a volta: " .. table.concat(trail, ", ")) end
      seen[name] = true
      local phase = all.fase[name]
      if phase.vida_ate >= last then flaw("fase", name .. " começa com " .. phase.vida_ate .. "% da vida, e precisa ser menos que " .. last .. "%") end
      decisions(all, phase.decisoes, card.folego, function(_, why) flaw("fase", name .. ": " .. why) end)
      last, name = phase.vida_ate, phase.depois
    end
  end,
  grupo = function(all, card, flaw)
    local most = all.rules.inimigos_ate
    if #card.inimigos > most then flaw("inimigos", "são " .. #card.inimigos .. ", e cabem " .. most) end
    if card.nivel < 1 or card.nivel > all.rules.nivel_maximo then flaw("nivel", "vai de 1 a " .. all.rules.nivel_maximo) end
  end,
}

-- Lê tudo. `value` e `names` são as funções ficha e fichas do Ateliê, ou outras iguais. Devolve as fichas por tipo e nome, como
-- all.golpe["fagulha"].custo, com all.names.golpe na ordem do nome e all.rules, a ficha de ajustes. Com defeito, devolve nada e a lista deles.
function cards.load(value, names)
  local all, flaws = {names = {}}, {}
  for _, kind in ipairs(TYPES) do
    all[kind], all.names[kind] = {}, names(kind)
    for _, name in ipairs(all.names[kind]) do all[kind][name] = {} end
  end
  local function flaw(kind, name, field, why) flaws[#flaws + 1] = kind .. " " .. name .. ", " .. field .. ": " .. why end
  for _, kind in ipairs(TYPES) do
    local fields = {}
    for field, mark, points, needed in FIELDS[kind]:gmatch("([%w_]+)([~=>*-]?)(%a*)(!?)") do fields[#fields + 1] = {field, mark, points, needed == "!"} end
    for _, name in ipairs(all.names[kind]) do
      local card = all[kind][name]
      for _, f in ipairs(fields) do
        card[f[1]] = value(kind, name, f[1])
        local why = wrong(all, card[f[1]], f[2], f[3], f[4])
        if why then flaw(kind, name, f[1], why) end
      end
    end
  end
  all.rules = all.ajuste.batalha
  if not all.rules then flaws[#flaws + 1] = "ajuste batalha: falta esta ficha, que tem os números da conta" end
  if #flaws == 0 then
    for _, kind in ipairs(TYPES) do
      for _, name in ipairs(CHECK[kind] and all.names[kind] or {}) do
        CHECK[kind](all, all[kind][name], function(field, why) flaw(kind, name, field, why) end)
      end
    end
  end
  if #flaws > 0 then return nil, flaws end
  return all
end

return cards
