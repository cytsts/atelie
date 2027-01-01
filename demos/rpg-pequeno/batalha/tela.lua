-- SPDX-License-Identifier: MIT
-- A luta na tela. O evento `batalha "ratos"` cria uma peça com este script e chama `batalha`; no fim, `fim_da_batalha` devolve o grupo.
-- As regras não sabem que ele existe: cada pedido a elas devolve avisos, e aqui cada aviso vira palavra, desenho e som, um de cada vez.
-- A luta se desenha longe do mapa, na mesma cena, e a câmera vai até lá e volta.
local cards, rules, words = incluir("batalha/cards.lua"), incluir("batalha/rules.lua"), incluir("batalha/words.lua")

local FAR, VIEW = {-30000, -30000}, 92                      -- onde fica o palco, e quanto a câmera olha abaixo do meio dele
local TALL = 105                                            -- o mesmo, numa janela em pé
local HEROES = {{-95, 62}, {-180, 94}, {-262, 122}}         -- os pés de cada herói, e de cada inimigo conforme quantos são
local FOES = {{{150, 120}}, {{110, 70}, {225, 112}}, {{85, 62}, {175, 92}, {262, 122}}, {{75, 58}, {145, 80}, {215, 102}, {275, 126}}}
local TALL_HEROES = {{-40, 200}, {-115, 236}, {-185, 268}}  -- em pé, o grupo fica embaixo, perto da lista, e os inimigos em cima: assim cada um é maior
local TALL_FOES = {{{120, 70}}, {{75, 32}, {180, 84}}, {{30, 26}, {115, 52}, {195, 96}}, {{10, 24}, {75, 44}, {140, 68}, {205, 100}}}
local STRIKE = {luz = "luz", brasa = "fogo", raiz = "raiz", agua = "agua", breu = "breu"}
local POSE = {stand = 0, breathe = 1, attack = 2, call = 3, hurt = 4, down = 5}
local ROW = {dalva = 0, tiao = 1, nara = 2}
local WAIT = {round = 0.1, turn = 0.05, attack = 0.35, skill = 0.6, item = 0.6, defend = 0.5, miss = 0.5, hit = 0.6, heal = 0.6, energy = 0.5, phase = 1.6, fallen = 0.6}
local GAINS = {xp = true, level = true, learned = true, money = true, found = true}

local me, all, fight, stage
local tall = false                                          -- a janela está em pé
local queue, wait, clock = {}, 0, 0
local bodies, numbers, gains, before = {}, {}, {}, {}
local path, lines = {}, {}                                  -- o que já se escolheu nesta vez, e o que cada linha da lista faz
local strike = "corte"

function comeco(eu) me = eu end
local function name(i) return words.name(all, fight, i, texto) end
local function called(kind, card) return words.of(all[kind][card].nome, texto) end
local function set(piece, fields) for field, value in pairs(fields) do mudar(piece, field, value) end return piece end
local function play(sound, volume) tocar{arquivo = "som/" .. sound .. ".wav", volume = volume or 0.7} end

-- ---- o palco ----
local stage_piece
local function picture(title, x, y, fields)
  local piece = criar{nome = title, pai = stage_piece, em = {x, y}}
  fields["imagem.lisa"] = true
  return set(piece, fields)
end
-- A barra se lê em qualquer chão: contorno claro, fundo escuro e, dentro, a vida. Os dois primeiros passam dela isto, de cada lado.
local EDGE, BACK, HIGH = 4.5, 3, 8
local BAR_DOWN, LETTER_LEFT, LETTER_DOWN = 10, 16, 13       -- abaixo dos pés, a barra; à esquerda da barra, e abaixo dos pés, a letra
local AHEAD = 22                                            -- quanto o herói da vez fica à frente
local function bar(wide)
  local function strip(what, out, color, order)
    return picture(what, 0, 0, {["imagem.arquivo"] = "arte/branco.png", ["imagem.tamanho"] = {wide + 2 * out, HIGH + 2 * out}, ["imagem.apoio"] = {0, 0}, ["imagem.cor"] = color, ["imagem.ordem"] = order})
  end
  return {edge = strip("Vida, o contorno", EDGE, {0.96, 0.95, 0.9}, 399), back = strip("Vida, o fundo", BACK, {0.13, 0.1, 0.2}, 400), front = strip("Vida", 0, {1, 1, 1}, 401), wide = wide}
end
-- Onde ficam os pés de cada um, pela forma da janela.
local function spot(i)
  local heroes, many = #fight.party.heroes, #fight.foes
  if i <= heroes then return table.unpack((tall and TALL_HEROES or HEROES)[i]) end
  local places = (tall and TALL_FOES or FOES)[many]
  if places then return table.unpack(places[i - heroes]) end
  local k, left, right, back, front = i - heroes - 1, tall and -30 or 60, tall and 200 or 440, tall and -40 or 36, tall and 42 or 112
  return left + (right - left) * k / (many - 1), k % 2 == 0 and back or front  -- de cinco em diante, em duas fileiras, e menores
end
-- O desenho do inimigo é o que a ficha diz. Sem ele, ou com nome que a folha não tem, ele luta do mesmo jeito: aparece como uma sombra.
local SHADE, SHADE_COLOR = "limo-de-poco", {0.3, 0.27, 0.42}
local function drawn(card)
  local there, sheet = pcall(ler_texto, card.folha)
  if card.desenho ~= "" and there and sheet and ("\n" .. sheet):find("\n[" .. card.desenho .. "]", 1, true) then return card.folha, card.desenho, {1, 1, 1} end
  return "arte/inimigos.quadros.toml", SHADE, SHADE_COLOR
end
local function is_tall() local window = janela() return window[1] < window[2] end
local function aim()
  set("camera", {["camera.segue"] = stage_piece, ["camera.altura"] = tall and 620 or 580, ["camera.largura"] = tall and 500 or 620, ["camera.desvio"] = {0, tall and TALL or VIEW}})
end
-- Leva quem luta para perto do lugar dele, e guarda o número: se a janela vira no meio, o caminho velho não vale mais.
local function slide(body, far, seconds, after)
  local id = deslizar{peca = body.piece, em = {body.x + far * body.side, body.y}, segundos = seconds, depois = after}
  body.moves[#body.moves + 1] = id
  return id
end
-- Põe quem luta no lugar dele, com a barra e a letra: ao nascer, na vez de escolher e quando a janela vira. É só aqui que se diz onde fica cada parte.
local ahead                                                 -- o herói que escolhe
local function place(i)
  local body, x, y = bodies[i], spot(i)
  for _, id in ipairs(body.moves) do cancelar_movimento(id) end
  body.x, body.y, body.moves = x, y, {}
  mudar(body.piece, "lugar.em", {x + (i == ahead and AHEAD or 0), y})
  mudar(body.piece, "imagem.ordem", 100 + y)
  local left, top = x - body.bar.wide / 2, y + BAR_DOWN
  mudar(body.bar.edge, "lugar.em", {left - EDGE, top - EDGE})
  mudar(body.bar.back, "lugar.em", {left - BACK, top - BACK})
  mudar(body.bar.front, "lugar.em", {left, top})
  if body.letter then mudar(body.letter, "lugar.em", {left - LETTER_LEFT, y + LETTER_DOWN}) end
end
-- A janela mudou de tamanho. O motor avisa também com uma tela que prende aberta, quando `passo` não vem.
function virou()
  if not stage_piece or tall == is_tall() then return end
  tall = not tall
  for _, one in ipairs(numbers) do apagar(one.piece) end    -- os números que subiam ficariam no lugar de antes
  numbers = {}
  for i = 1, #bodies do place(i) end
  aim()
end
local function pose(body, which)
  if body.pose == which or not body.row then return end
  body.pose = which
  mudar(body.piece, "imagem.pedaco", {POSE[which] * 176, body.row * 192, 176, 192})
end
-- A vida que se vê é a dos avisos já mostrados, e não a de agora: a barra desce junto do golpe.
local function show_life(i)
  local body = bodies[i]
  local share = body.hp / body.most
  for _, strip in ipairs{"edge", "back", "front"} do mudar(body.bar[strip], "imagem.visivel", body.hp > 0) end
  mudar(body.bar.front, "imagem.tamanho", {math.max(1, body.bar.wide * share), HIGH})
  mudar(body.bar.front, "imagem.cor", share > 0.5 and {0.86, 1, 0.45} or share > 0.25 and {1, 0.62, 0.15} or {1, 0.3, 0.3})
end
local function build(group)
  tall = is_tall()
  stage_piece = criar{nome = "O palco da luta", em = FAR}
  local scene = all.grupo[group].fundo ~= "" and all.grupo[group].fundo or (ler("mapa", "mapa.arquivo") or ""):find("mina") and "mina" or "campo"
  local file = "arte/luta-" .. scene .. ".png"
  for side = -1, 1 do picture("Fundo", side * 640, 0, {["imagem.arquivo"] = file, ["imagem.espelhada"] = side ~= 0, ["imagem.ordem"] = 0}) end
  picture("O alto, sem fim", 0, -238, {["imagem.arquivo"] = file, ["imagem.pedaco"] = {300, 1, 2, 2}, ["imagem.tamanho"] = {2400, 900}, ["imagem.apoio"] = {0.5, 1}, ["imagem.ordem"] = -1})
  picture("O chão, sem fim", 0, 238, {["imagem.arquivo"] = file, ["imagem.pedaco"] = {300, 476, 2, 2}, ["imagem.tamanho"] = {2400, 900}, ["imagem.apoio"] = {0.5, 0}, ["imagem.ordem"] = -1})
  for i, hero in ipairs(fight.party.heroes) do
    local body = {moves = {}, side = 1, row = ROW[hero.card], hp = hero.hp, most = rules.stats(all, fight, i).hp, high = 84}
    body.piece = picture(name(i), 0, 0, {["imagem.arquivo"] = "arte/lutam.png", ["imagem.pedaco"] = {0, body.row * 192, 176, 192}, ["imagem.apoio"] = {0.45, 0.94}})
    body.bar = bar(74)
    bodies[i] = body
    place(i)
    pose(body, hero.hp > 0 and "stand" or "down")
  end
  for nth, foe in ipairs(fight.foes) do
    local i, card, many = #fight.party.heroes + nth, all.inimigo[foe.card], #fight.foes
    local sheet, figure, color = drawn(card)
    local size = math.floor(card.tamanho * (many > 4 and math.max(0.5, 1.27 - 0.084 * many) or 1))
    local wide = size >= 250 and 200 or math.min(84, size * 0.6)
    if many > 4 then wide = math.min(wide, 460 / (many - 1) - 34) end  -- com a janela em pé, entre a barra e a do vizinho de fileira cabe a letra dele
    local body = {moves = {}, side = -1, hp = foe.hp, most = all.inimigo[foe.card].vida, high = size * 0.5, color = color}
    body.piece = picture(name(i), 0, 0, {["quadros.arquivo"] = sheet, ["quadros.toca"] = figure, ["imagem.cor"] = color,
      ["imagem.tamanho"] = {size, size}, ["imagem.apoio"] = {0.5, 0.93}})
    body.bar = bar(wide)
    local letter = words.letter(fight, i)
    if letter then body.letter = picture("Letra", 0, 0, {["imagem.arquivo"] = "arte/letras.png", ["imagem.pedaco"] = {(letter - 1) * 36, 0, 36, 48}, ["imagem.tamanho"] = {18, 24}, ["imagem.ordem"] = 402}) end
    bodies[i] = body
    place(i)
  end
  for i = 1, #bodies do show_life(i) end
end
local function look()
  for _, field in ipairs{"camera.segue", "camera.limite", "camera.altura", "camera.largura", "camera.desvio"} do before[field] = ler("camera", field) end
  tirar("camera", "camera.limite")
  aim()
end
local function look_back()
  for _, field in ipairs{"camera.segue", "camera.limite", "camera.altura", "camera.largura", "camera.desvio"} do
    if before[field] ~= nil then mudar("camera", field, before[field]) elseif ler("camera", field) ~= nil then tirar("camera", field) end
  end
end

-- ---- as palavras na tela ----
local function strength(i)
  local hero, body, marks = fight.party.heroes[i], bodies[i], {}
  local said = texto("luta.forca", called("heroi", hero.card), body.hp, body.most, hero.energy)
  for _, state in ipairs(all.names.estado) do if fight.status[i].states[state] then marks[#marks + 1] = called("estado", state) end end
  return #marks > 0 and texto("luta.estado", said, table.concat(marks, ", ")) or said
end
local function write(screen)
  for i = 1, 3 do
    local there = fight.party.heroes[i] ~= nil
    mudar_na_tela("heroi" .. i, "visivel", there, screen)
    if there then mudar_na_tela("heroi" .. i, "texto", strength(i), screen) end
  end
  local after = {}
  for at = fight.at + 1, #fight.order do if rules.fighter(fight, fight.order[at]).hp > 0 then after[#after + 1] = name(fight.order[at]) end end
  mudar_na_tela("ordem", "visivel", #after > 0, screen)
  mudar_na_tela("ordem", "texto", texto("luta.ordem", table.concat(after, ", ")), screen)
end

-- ---- escolher ----
local function option(kind, card)
  for _, one in ipairs(rules.options(all, fight)) do if one.kind == kind and (one.skill or one.item) == card then return one end end
end
local function offer(question, about)
  local said = {}
  for i, line in ipairs(lines) do said[i] = line.said end
  mudar_na_tela("lista", "itens", said, "escolha")
  mudar_na_tela("lista", "escolhido", 0, "escolha")
  mudar_na_tela("pergunta", "texto", question, "escolha")
  mudar_na_tela("sobre", "texto", about or "", "escolha")
  mudar_na_tela("sobre", "visivel", about ~= nil, "escolha")
  mudar_na_tela("voltar", "visivel", #path > 0, "escolha")
  mudar_na_tela("pausar", "visivel", #path == 0, "escolha")
  mudar_na_tela("tela", "volta", #path > 0 and "voltar" or "pausar", "escolha")  -- Esc e B: voltam uma lista e, na primeira, pausam
end
local begin_turn, send
local function ask_target(one, said)
  path[#path + 1], lines = "alvo", {}
  for _, i in ipairs(one.targets) do
    local now, full = rules.fighter(fight, i).hp, rules.stats(all, fight, i).hp
    local how = rules.is_hero(fight, i) and texto("luta.vida_de", name(i), now, full)
      or texto(now >= full and "luta.inteiro" or now > full * 0.3 and "luta.ferido" or "luta.caindo", name(i))
    lines[#lines + 1] = {said = how, run = function() send{kind = one.kind, skill = one.skill, item = one.item, target = i} end}
  end
  offer(texto("luta.em_quem", said), nil)
end
local function use(one, said)
  if one.why then return play("erro") end
  if one.all then return send{kind = one.kind, skill = one.skill, item = one.item} end
  if #one.targets == 1 then return send{kind = one.kind, skill = one.skill, item = one.item, target = one.targets[1]} end
  ask_target(one, said)
end
local function ask_skill()
  path[#path + 1], lines = "golpes", {}
  for _, one in ipairs(rules.options(all, fight)) do
    if one.kind == "skill" then
      local said = called("golpe", one.skill)
      lines[#lines + 1] = {said = texto(one.why and "luta.falta" or "luta.custa", said, one.cost), run = function() use(one, said) end}
    end
  end
  offer(texto("luta.vez", name(rules.actor(fight))))
end
local function ask_item()
  path[#path + 1], lines = "itens", {}
  for _, one in ipairs(rules.options(all, fight)) do
    if one.kind == "item" then
      local said = called("item", one.item)
      lines[#lines + 1] = {said = texto("luta.tem", said, one.many), run = function() use(one, said) end}
    end
  end
  offer(#lines > 0 and texto("luta.vez", name(rules.actor(fight))) or texto("luta.nada_na_bolsa"))
end
function begin_turn()
  path = {}
  local flee = option("flee")
  lines = {
    {said = texto("luta.atacar"), run = function() use(option("attack"), texto("luta.atacar")) end},
    {said = texto("luta.golpes"), run = ask_skill}, {said = texto("luta.itens"), run = ask_item},
    {said = texto("luta.defender"), run = function() send{kind = "defend"} end},
    {said = flee.why and texto("luta.sem_fuga") or texto("luta.fugir", flee.chance), run = function() if flee.why then play("erro") else send{kind = "flee"} end end},
  }
  offer(texto("luta.vez", name(rules.actor(fight))))
end
local function ask()
  stage = "choose"
  ahead = rules.actor(fight)
  for i = 1, #bodies do place(i) end                        -- já no lugar: com esta tela aberta, nada desliza
  fechar_tela("luta")
  abrir_tela("escolha")
  write("escolha")
  begin_turn()
end
local function watch()
  stage = "show"
  fechar_tela("escolha")
  abrir_tela("luta")
  write("luta")
  mudar_na_tela("aviso", "texto", " ", "luta")
end
function send(action)
  local notices, why = rules.act(all, fight, action)
  if not notices then return dizer(why), play("erro") end
  slide(bodies[ahead], 0, 0.12)
  ahead = nil
  play("escolher", 0.5)
  queue, wait = notices, 0
  watch()
end

-- ---- mostrar os avisos ----
local function number(i, amount, color, sign)
  local said, body = sign .. amount, bodies[i]
  local top = body.y - body.high - 24
  local group = criar{nome = "Número", pai = stage_piece, em = {body.x, top}}
  for at = 1, #said do
    local digit = said:sub(at, at)
    local cell = ({["+"] = 10, ["-"] = 11})[digit] or tonumber(digit)
    set(criar{nome = digit, pai = group, em = {(at - (#said + 1) / 2) * 22, 0}}, {["imagem.arquivo"] = "arte/numeros.png", ["imagem.pedaco"] = {cell * 36, 0, 36, 48}, ["imagem.tamanho"] = {30, 40},
      ["imagem.cor"] = color, ["imagem.ordem"] = 500, ["imagem.lisa"] = true})
  end
  deslizar(group, {body.x, top - 34}, 0.5)
  numbers[#numbers + 1] = {piece = group, left = 0.9}
end
local function at(i) return {FAR[1] + bodies[i].x, FAR[2] + bodies[i].y - bodies[i].high * 0.8} end
local function blow(i, which, size) golpe{folha = "arte/golpes.quadros.toml", onde = at(i), toca = which, escala = size or 0.9} end
local function lunge(i, far)
  local body = bodies[i]
  slide(body, 0, 0.25, slide(body, far, 0.12))
end
local function element_of(notice)
  local one = rules.fighter(fight, notice.who)
  local of = all.golpe[notice.what == "item" and all.item[notice.name].golpe or notice.name].elemento
  if of == "" and notice.what == "attack" and one.gear then of = (all.equipamento[one.gear.arma] or {elemento = ""}).elemento end
  return STRIKE[of] or "corte"
end
local SHOW = {}
function SHOW.attack(n) strike = element_of(n); lunge(n.who, 46); pose(bodies[n.who], "attack"); play("golpe", 0.4) end
function SHOW.skill(n)
  strike = element_of(n)
  lunge(n.who, 24); pose(bodies[n.who], "call"); play("poder", 0.5)
end
function SHOW.item(n) strike = element_of(n); pose(bodies[n.who], "call"); play("carta") end
function SHOW.defend(n) play("pedra"); poeira(at(n.who)) end
function SHOW.miss(n)
  local body = bodies[n.target]
  slide(body, 0, 0.2, slide(body, -26, 0.1))
  play("passo-1")
end
local function lose(n, color)
  local body = bodies[n.target]
  body.hp = math.max(0, body.hp - n.amount)
  number(n.target, n.amount, color, "")
  mudar(body.piece, "imagem.cor", {1, 0.45, 0.45})
  colorir(body.piece, body.color or {1, 1, 1}, 0.35)
  pose(body, "hurt")
  show_life(n.target)
end
function SHOW.hit(n)
  blow(n.target, strike, n.critical and 1.25 or nil)
  lose(n, n.critical and {1, 0.85, 0.3} or {1, 1, 1})
  if n.critical then tremer(7) end
  play(n.critical and "explosao" or bodies[n.target].row and "machuca" or "pancada")
end
function SHOW.hurt(n) lose(n, {0.8, 0.5, 0.95}); play("machuca", 0.4) end
function SHOW.heal(n)
  local body = bodies[n.target]
  body.hp = math.min(body.most, body.hp + n.amount)
  blow(n.target, "cura"); number(n.target, n.amount, {0.55, 1, 0.55}, "+"); show_life(n.target); play("vitoria", 0.25)
end
function SHOW.energy(n) blow(n.target, "cura"); number(n.target, n.amount, {0.55, 0.8, 1}, "+"); play("poder", 0.4) end
function SHOW.raised(n) pose(bodies[n.target], "stand") end
function SHOW.state() play("aviso", 0.4) end
function SHOW.fallen(n)
  local body = bodies[n.target]
  body.hp = 0
  show_life(n.target)
  if body.row then pose(body, "down") else
    opacidade(body.piece, 0, 0.45)
    if body.letter then opacidade(body.letter, 0, 0.45) end
  end
  play("derrota", 0.25)
end
function SHOW.phase(n)
  local figure = all.fase[n.name].desenho
  if figure ~= "" and bodies[n.who].color[1] == 1 then mudar(bodies[n.who].piece, "quadros.toca", figure) end
  tremer(10)
  tom(all.fase[n.name].depois == "" and {0.72, 0.6, 0.9} or {0.72, 0.74, 0.95}, 0.6)
  play("explosao")
end
function SHOW.fled() play("passo-1") end
SHOW.trapped = function() play("erro", 0.5) end

local function finish()
  local how = ({won = "vitoria", lost = "derrota", fled = "fuga"})[fight.stage]
  stage = "closing"
  fechar_tela("resultado"); fechar_tela("luta")
  tom({1, 1, 1}, 0.3)
  escurecer{quanto = 1, segundos = 0.25, aviso = "saiu_da_luta"}
  return how
end
local function write_result()
  local said = {}
  for i, notice in ipairs(gains) do said[i] = words.say(all, fight, notice, texto) end
  mudar_na_tela("titulo", "texto", texto(fight.stage == "won" and "luta.vitoria" or "luta.derrota"), "resultado")
  mudar_na_tela("ganhos", "texto", fight.stage == "won" and table.concat(said, "\n") or texto("luta.lost"), "resultado")
end
local function result()
  if fight.stage == "fled" then return finish() end
  stage = "result"
  fechar_tela("luta")
  abrir_tela("resultado")
  write_result()
  play(fight.stage == "won" and "vitoria" or "derrota")
end
local function show(notice)
  local said = words.say(all, fight, notice, texto)
  if GAINS[notice.what] then gains[#gains + 1] = notice return end
  if SHOW[notice.what] then SHOW[notice.what](notice) end
  if said then mudar_na_tela("aviso", "texto", said, "luta") end
  write("luta")
  wait = WAIT[notice.what] or 0.7
end
local function next_notice()
  while wait <= 0 do
    local notice = table.remove(queue, 1)
    if notice then show(notice)
    elseif fight.stage == "choose" then return ask()
    elseif fight.stage == "auto" then queue = rules.advance(all, fight)
    else return result() end
  end
end

-- ---- o que o jogador manda ----
function batalha(group, seed)
  all = assert(cards.load(ficha, fichas))
  local why
  fight, why = rules.start(all, grupo(), group, seed)
  if not fight then return dizer("batalha: " .. why), fim_da_batalha("fuga") end
  queue, stage = why, "opening"
  play("aviso")
  escurecer{quanto = 1, segundos = 0.3, aviso = "entrou_na_luta"}
end
function entrou_na_luta()
  fechar_tela("andar")
  build(fight.group)
  look()
  escurecer(0, 0.3)
  watch()
end
function saiu_da_luta()
  apagar(stage_piece)
  stage_piece = nil
  look_back()
  abrir_tela("andar")
  escurecer(0, 0.3)
  fim_da_batalha(({won = "vitoria", lost = "derrota", fled = "fuga"})[fight.stage], fight.party)
end
function passo(seconds)
  for i = #numbers, 1, -1 do
    numbers[i].left = numbers[i].left - seconds
    if numbers[i].left <= 0 then apagar(numbers[i].piece); table.remove(numbers, i) end
  end
  if stage ~= "show" then return end
  clock = clock + seconds
  if apertou("agir") or apertou("pular") or soltou(1) then wait = 0; return apressar_movimento() end  -- tudo chega ao fim ainda neste passo, e o aviso seguinte vem no outro
  wait = wait - seconds
  if wait > 0 then return end
  for i, body in ipairs(bodies) do if body.row then pose(body, body.hp <= 0 and "down" or clock % 1.2 < 0.6 and "stand" or "breathe") end end
  next_notice()
end
-- Com uma tela que prende à frente, Esc chega pelo `volta` dela; aqui, só enquanto os golpes andam.
function pausa() if stage == "show" and tela_aberta() ~= "pausa" then abrir_tela("pausa") end end
local function paused(what)
  if what == "opcoes" then return abrir_opcoes() end
  if what == "sair" then return abrir("cenas/inicio.cena.toml") end
  fechar_tela("pausa")
  if stage == "choose" then write("escolha"); begin_turn()  -- o idioma pode ter mudado
  elseif stage == "result" then write_result()
  else write("luta") end
end
function acionou(what, value, screen)
  if screen == "pausa" then return paused(what) end
  if what == "pausar" then return abrir_tela("pausa") end
  if screen == "resultado" then return finish() end
  if screen ~= "escolha" or stage ~= "choose" then return end
  if what == "voltar" then
    local came = path[#path - 1]
    play("carta", 0.4)
    begin_turn()
    if came == "golpes" then ask_skill() elseif came == "itens" then ask_item() end
  elseif what == "lista" and lines[value] then
    lines[value].run()
  end
end
