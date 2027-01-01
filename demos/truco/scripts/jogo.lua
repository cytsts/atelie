-- SPDX-License-Identifier: MIT
-- A tela do truco: põe a partida na mesa, escuta a pessoa, chama a máquina e diz como cada mão acabou. As regras estão em regras/, a mesa, em comum/mesa.lua, e as cartas,
-- em scripts/cartas.lua.
--
-- Tudo o que aparece sai de rules.view, do lugar de quem está olhando: `olho`. A máquina recebe a mesma coisa, do lugar dela. Com mais de uma pessoa, `coberta`
-- esconde a mão até quem recebeu o aparelho dizer que está pronto.
local mesa, cartas = incluir("comum/mesa.lua"), incluir("scripts/cartas.lua")
local rules = incluir("regras/rules.lua")
local machine = incluir("regras/machine.lua")(rules)

local VARIANTES = {"regras/paulista.lua", "regras/mineiro.lua"}
local PESSOAS = {{1}, {1, 3}, {1, 2}}                        -- uma; duas, em dupla; duas, uma contra a outra. Os outros lugares são da máquina
local AZUL, VERMELHO, OURO = {0.22, 0.42, 0.72}, {0.75, 0.25, 0.25}, {0.98, 0.78, 0.3}
local VERDE, CINZA, CREME = {0.2, 0.55, 0.36}, {0.45, 0.45, 0.5}, {1, 0.94, 0.8}
local DUPLA = {AZUL, VERMELHO}

-- Os quatro lados, a partir de quem olha: embaixo, à direita, em cima e à esquerda. A mão, a carta jogada, a placa do nome e o balão.
local LADOS = {
  {mao = {16, 262}, passo = {132, 0}, escala = 0.94, jogada = {0, 28}, placa = {-268, 316}, balao = {-200, 84, "esquerda"}},
  {mao = {318, -78}, passo = {0, 52}, giro = 90, escala = 0.47, jogada = {112, -61}, placa = {270, 25}, balao = {236, -32, "direita"}},
  {mao = {0, -308}, passo = {52, 0}, escala = 0.47, jogada = {0, -150}, placa = {0, -244}, balao = {-20, -178, "esquerda", "cima"}},
  {mao = {-318, -78}, passo = {0, 52}, giro = 90, escala = 0.47, jogada = {-112, -61}, placa = {-270, 25}, balao = {-236, -32, "esquerda"}},
}
local JOGADA, BOTOES = 0.66, 125
local MONTE = {x = 180, y = -296, escala = 0.52}
local VIRA = {x = 262, y = -296, escala = 0.58}

local partida                                                -- {jogo, acabou, escolhas, placar}: o que se guarda, como diz comum/menu.lua
local jogo, variante                                         -- o estado e a variante, das regras
local pessoas, olho, coberta
local maos, jogadas, monte, vira = {{}, {}, {}, {}}, {}, nil, nil
local estrelas = {}
local continua

local function e_pessoa(jogador)
  for _, um in ipairs(pessoas) do if um == jogador then return true end end
  return false
end
local function lado(jogador) return LADOS[(jogador - olho) % 4 + 1] end
local function nome(jogador)
  if not e_pessoa(jogador) then return "jogo.nome_" .. jogador end
  return #pessoas == 1 and "jogo.voce" or "jogo.pessoa_" .. (jogador == pessoas[1] and 1 or 2)
end
local function contra() return #pessoas == 2 and rules.team(pessoas[1]) ~= rules.team(pessoas[2]) end

-- ---- mostrar ----
local function textos()
  local quais = contra() and "cores" or "nos"
  mudar_na_tela("pontos", "texto", "@jogo.pontos_" .. quais .. "|" .. jogo.score[1] .. "|" .. jogo.score[2], "placar")
  mudar_na_tela("regra", "texto", "@jogo.regra_" .. variante.name .. "|" .. variante.goal, "placar")
  cartas.escreve("vale", "@jogo.vale|" .. jogo.worth, {x = -226, y = -244, altura = 24, cor = CREME})
  cartas.escreve("vazas", "@jogo.vazas", {x = -226, y = -322, altura = 16, cor = CREME})
  for vaza = 1, 3 do
    local fechada = jogo.tricks[vaza]
    local quem = fechada and fechada.winner
    mudar("vaza-" .. vaza, "imagem.cor", quem and (DUPLA[quem] or {0.95, 0.95, 0.95}) or {0.13, 0.33, 0.24})
  end
  for jogador = 1, 4 do
    local onde, vez = lado(jogador).placa, jogo.turn == jogador
    cartas.placa("nome-" .. jogador, "@" .. nome(jogador), onde[1], onde[2], vez and OURO or DUPLA[rules.team(jogador)], vez and cartas.tinta or cartas.branco)
  end
end

local NAIPES = {O = "♦", E = "♠", C = "♥", P = "♣"}
local function manilhas()                                    -- da mais forte à mais fraca
  local forca, lista = rules.strengths(variante, jogo.vira), {}
  for carta, valor in pairs(forca) do
    if valor > #variante.order then lista[valor - #variante.order] = carta:sub(1, 1) .. NAIPES[carta:sub(2)] end
  end
  return lista[4] .. " " .. lista[3] .. " " .. lista[2] .. " " .. lista[1], forca
end

-- Uma estrela em cada manilha que se vê. Some quando algo vai andar.
local function sem_estrelas()
  for _, peca in ipairs(estrelas) do apagar(peca) end
  estrelas = {}
end
local function poe_estrelas()
  sem_estrelas()
  local _, forca = manilhas()
  local function olha(carta)
    if carta.face and forca[carta.face] > #variante.order then
      estrelas[#estrelas + 1] = cartas.imagem("Manilha", "arte/estrela.png", carta.x, carta.y - 90 * carta.escala, 40)
    end
  end
  for _, mao in ipairs(maos) do for _, carta in ipairs(mao) do olha(carta) end end
  for _, carta in ipairs(jogadas) do olha(carta) end
end

-- Onde cada carta está agora, pelo que `olho` vê. `dando`: uma por vez, a partir do monte.
local function arruma(segundos, dando)
  local visao, parceiro = rules.view(variante, jogo, olho), (olho + 1) % 4 + 1
  for jogador, mao in ipairs(maos) do
    local aqui, vistas = lado(jogador), nil
    if not coberta then vistas = jogador == olho and visao.hand or jogador == parceiro and visao.partner or nil end
    local aberta = jogador == parceiro and vistas and jogo.stage == "last"      -- na mão de onze, as do parceiro vêm para o meio
    for i, carta in ipairs(mao) do
      local fora = i - (#mao + 1) / 2
      local onde = {x = aqui.mao[1] + aqui.passo[1] * fora, y = aqui.mao[2] + aqui.passo[2] * fora, giro = aqui.giro, escala = aqui.escala, ordem = 10 + i, face = vistas and vistas[i]}
      if aberta then onde.x, onde.y, onde.escala = 96 * fora, -130, 0.68 end
      local vez = (jogador - jogo.first) % 4 + (i - 1) * 4
      cartas.poe(carta, onde, segundos, dando and vez * 0.07 or nil)
    end
  end
  for _, carta in ipairs(jogadas) do
    local aqui = lado(carta.jogador).jogada
    cartas.poe(carta, {x = aqui[1], y = aqui[2], escala = JOGADA, face = carta.face, ordem = carta.ordem}, segundos)
  end
  if vira then cartas.poe(vira, {x = VIRA.x, y = VIRA.y, escala = VIRA.escala, ordem = 5, face = jogo.vira}, segundos, dando and 0.9 or nil) end
end

local function escolhas()
  cartas.sem_botoes()
  local lista = {}
  if jogo.stage == "scored" then lista[1] = cartas.botao("seguir", "@jogo.seguir", 0, BOTOES, VERDE) end
  if jogo.turn == olho and e_pessoa(olho) and not coberta then
    local acoes = rules.actions(variante, jogo)
    for i, acao in ipairs(acoes) do
      if acao.kind == "play" then
        local carta = maos[olho][i]
        lista[#lista + 1] = {nome = "carta-" .. i, x = carta.x, y = carta.y, largura = 124, altura = 173}
      elseif acao.kind == "accept" then
        lista[#lista + 1] = cartas.botao("aceitar", jogo.stage == "last" and "@jogo.jogar" or "@jogo.aceitar", -190, BOTOES, VERDE)
      elseif acao.kind == "run" then
        lista[#lista + 1] = cartas.botao("correr", "@jogo.correr", 0, BOTOES, CINZA)
      elseif acao.kind == "raise" then
        lista[#lista + 1] = cartas.botao("pedir", "@jogo.pede_" .. variante.stakes[(jogo.asked or jogo.level) + 1], jogo.stage == "play" and 0 or 190, BOTOES, VERMELHO)
      end
    end
  end
  mesa.lugares(lista)
end

local function aviso(grande, pequeno)
  cartas.escreve("aviso", grande or "", {x = 0, y = -49, altura = 28, largura = 420, ordem = 45, cor = CREME})
  cartas.escreve("aviso-2", pequeno or "", {x = 0, y = -11, altura = 18, largura = 440, ordem = 45, cor = CREME})
end

local dita                                                   -- a fala que está à vista: {de quem, qual}
local function poe_fala()
  cartas.cala()
  if not dita then return end
  local onde = lado(dita[1]).balao
  cartas.fala("fala-" .. dita[1], "@" .. dita[2], onde[1], onde[2], onde[3], onde[4])
end
local function fala(jogador, frase)
  dita = {jogador, frase}
  poe_fala()
  tocar("som/aviso.wav")
end
local function cala()
  dita = nil
  cartas.cala()
end

-- ---- jogar ----
local function guarda()
  partida.jogo = jogo
  local motivo = guardar(partida)
  if motivo then dizer("não guardou: " .. motivo) end
end

local function leva(pecas, onde, escala)                     -- vão para um lugar, somem, e a peça é apagada
  for _, carta in ipairs(pecas) do
    cartas.poe(carta, {x = onde[1], y = onde[2], giro = carta.giro, escala = escala, ordem = carta.ordem, face = carta.face}, 0.3)
    mesa.anda(opacidade, {peca = carta.peca, quanto = 0, segundos = 0.3, curva = "comeco-suave"}, "sumiu")
  end
end

function sumiu(peca)
  apagar(peca)
  mesa_chegou()
end

local function monta()                                       -- as peças, do estado: ao abrir e a cada mão
  for jogador = 1, 4 do
    maos[jogador] = {}
    for i = 1, #jogo.hands[jogador] do maos[jogador][i] = cartas.nova{x = MONTE.x, y = MONTE.y, escala = MONTE.escala, ordem = 10 + i} end
  end
  jogadas = {}
  local vaza = jogo.tricks[#jogo.tricks]
  if not vaza.winner and jogo.turn then
    for i, uma in ipairs(vaza.plays) do
      jogadas[i] = cartas.nova{x = 0, y = 0, escala = JOGADA, face = uma.card, ordem = 20 + i}
      jogadas[i].jogador = uma.player
    end
  end
  vira = jogo.vira and cartas.nova{x = MONTE.x, y = MONTE.y, escala = MONTE.escala, ordem = 5} or nil
end

local function resultado()
  local fim = jogo.result
  if fim.team == 0 then return "@jogo.ninguem", "@jogo.porque_empate" end
  return "@jogo.fez_" .. (contra() and "cores_" or "nos_") .. fim.team .. "|" .. fim.points, "@jogo.porque_" .. fim.why .. (fim.why == "run" and not contra() and fim.team == 2 and "_nos" or "")
end

local function mostra_fim()
  local ganhou = jogo.result.team
  fechar_tela("placar")
  abrir_tela("fim")
  mudar_na_tela("resultado", "texto", contra() and "@fim.dupla_" .. ganhou or ganhou == 1 and "@fim.ganhou" or "@fim.perdeu", "fim")
  mudar_na_tela("detalhe", "texto", "@fim.detalhe|" .. jogo.score[1] .. "|" .. jogo.score[2] .. "|" .. partida.placar[1] .. "|" .. partida.placar[2], "fim")
end

local function acaba_mao()                                   -- a mão acabou: recolhe tudo, e diz quem fez quantos tentos
  local todas = {}
  for _, mao in ipairs(maos) do for _, carta in ipairs(mao) do todas[#todas + 1] = carta end end
  for _, carta in ipairs(jogadas) do todas[#todas + 1] = carta end
  if vira then todas[#todas + 1] = vira end
  maos, jogadas, vira = {{}, {}, {}, {}}, {}, nil
  leva(todas, {MONTE.x, MONTE.y}, MONTE.escala)
  cartas.apaga("manilhas")
  aviso(resultado())
  if jogo.stage == "over" then
    local perdeu = not contra() and jogo.result.team == 2
    tocar(perdeu and "som/derrota.wav" or "som/vitoria.wav")
    cartas.espera(0.8)
    mesa.depois(mostra_fim)
  else
    tocar("som/voltar.wav")
    mesa.depois(escolhas)
  end
end

local function da_as_cartas()
  monta()
  aviso()
  textos()
  tocar("som/embaralhar.wav")
  arruma(0.25, true)
  mesa.depois(continua)
end

local function passa_a_vez()                                 -- a mesa já gira para quem recebe, com a mão coberta, e nada diz o que há nela
  olho, coberta = jogo.turn, true
  sem_estrelas()
  poe_fala()                                                 -- quem falou mudou de lado na mesa
  textos()
  arruma(0)
  mesa.depois(function()
    abrir_tela("passar")
    mudar_na_tela("quem", "texto", "@passar.quem|" .. (jogo.turn == pessoas[1] and 1 or 2), "passar")
  end)
end

local function pensa()
  local entrada = {visao = rules.view(variante, jogo, jogo.turn), variante = partida.escolhas.variante, nivel = machine.order[partida.escolhas.nivel], semente = jogo.machine_seed}
  mesa.pensa("maquina", entrada, function(resposta)
    jogo.machine_seed = resposta.semente
    joga(resposta.acao)
  end)
end

function continua()                                          -- depois que tudo parou: acabou a mão, é a vez da máquina ou é a de uma pessoa
  textos()
  if jogo.stage == "scored" or jogo.stage == "over" then
    sem_estrelas()
    acaba_mao()
    return
  end
  if jogo.stage == "last" then aviso("@jogo.ultima_" .. variante.last.score, "@jogo.ultima_conta|" .. variante.last.worth .. "|" .. variante.last.run)
  elseif jogo.blind and #jogo.tricks == 1 and #jogadas == 0 then aviso("@jogo.ferro", "@jogo.ferro_conta")
  else aviso() end
  cartas.escreve("manilhas", "@jogo.manilhas|" .. manilhas(), {x = 226, y = -226, altura = 16, largura = 250, cor = CREME})
  if e_pessoa(jogo.turn) and (coberta or jogo.turn ~= olho) then passa_a_vez() return end
  poe_estrelas()
  escolhas()
  if not e_pessoa(jogo.turn) then pensa() end
end

local function fecha_vaza(vaza)                              -- a carta que ganhou cresce, e as quatro vão para quem a jogou
  local melhor
  for _, carta in ipairs(jogadas) do if carta.jogador == vaza.best then melhor = carta end end
  if vaza.winner > 0 then
    mesa.anda(crescer, {peca = melhor.peca, escala = JOGADA * 1.25, segundos = 0.25, curva = "mola"})
    mudar(melhor.peca, "imagem.ordem", 30)
  else
    aviso("@jogo.empatou")
  end
  textos()
  cartas.espera(1.1)
  mesa.depois(function()
    sem_estrelas()
    aviso()
    leva(jogadas, vaza.winner > 0 and lado(melhor.jogador).mao or {-226, -286}, 0.3)
    jogadas = {}
    tocar("som/carta.wav")
    mesa.depois(continua)
  end)
end

local FALAS = {accept = "fala.aceito_", run = "fala.corro_"}
function joga(acao)                                          -- a da pessoa e a da máquina passam por aqui
  local quem, etapa, vaza = jogo.turn, jogo.stage, jogo.tricks[#jogo.tricks]
  local lugar = acao.place
  for i, carta in ipairs(jogo.hands[quem]) do if acao.card == carta then lugar = i end end
  local certo, motivo = rules.apply(variante, jogo, acao)
  if not certo then tocar("som/erro.wav") dizer(motivo) return end
  if jogo.stage == "over" then
    partida.acabou = true
    partida.placar[jogo.result.team] = partida.placar[jogo.result.team] + 1
  end
  guarda()
  cala()
  cartas.sem_botoes()
  mesa.lugares({})
  sem_estrelas()
  aviso()
  if acao.kind ~= "play" then
    if acao.kind == "raise" then fala(quem, "fala.pede_" .. variante.stakes[jogo.asked])
    else fala(quem, etapa == "last" and acao.kind == "accept" and "fala.vamos" or FALAS[acao.kind] .. sortear(1, 2, "falas")) end
    textos()
    if etapa == "last" then arruma(0.3) end
    cartas.espera(1)
    mesa.depois(continua)
    return
  end
  local carta = table.remove(maos[quem], lugar)
  carta.jogador = quem
  jogadas[#jogadas + 1] = carta
  local onde = lado(quem).jogada
  tocar("som/carta.wav")
  cartas.poe(carta, {x = onde[1], y = onde[2], escala = JOGADA, face = vaza.plays[#vaza.plays].card, ordem = 20 + #jogadas}, 0.28)
  if jogo.turn then arruma(0.28) end
  mesa.depois(function()
    poe_estrelas()
    if vaza.winner then fecha_vaza(vaza) else continua() end
  end)
end

function maquina(entrada)                                    -- roda ao lado do jogo: só recebe o que o jogador dela vê
  local acao, semente = machine.choose(entrada.visao, incluir(VARIANTES[entrada.variante]), entrada.nivel, entrada.semente)
  return {acao = acao, semente = semente}
end

-- ---- o que o jogador avisa ----
function comeco()
  partida = recuperar()
  partida.placar = partida.placar or {0, 0}
  variante, pessoas = incluir(VARIANTES[partida.escolhas.variante]), PESSOAS[partida.escolhas.pessoas]
  olho, coberta = pessoas[1], #pessoas > 1
  local nova = not partida.jogo
  if nova then
    local das_cartas, da_maquina = sortear(0, 1000000000000000), nil
    repeat da_maquina = sortear(0, 1000000000000000) until da_maquina ~= das_cartas
    jogo = rules.new_game(variante, das_cartas, da_maquina)
  else
    jogo = partida.jogo
  end
  guarda()
  cartas.imagem("Pano", "arte/pano.png", 0, 0, 0)
  monte = cartas.nova{x = MONTE.x, y = MONTE.y, escala = MONTE.escala, ordem = 4}
  for vaza = 1, 3 do
    local disco = criar{nome = "Vaza", numero = "vaza-" .. vaza, em = {-226 + (vaza - 2) * 46, -286}}
    mudar(disco, "imagem.arquivo", "arte/vaza.png")
    mudar(disco, "imagem.lisa", true)
    mudar(disco, "imagem.ordem", 3)
  end
  abrir_tela("placar")
  if nova then da_as_cartas() return end
  textos()
  if jogo.stage == "scored" then
    aviso(resultado())
    escolhas()
  else
    monta()
    arruma(0)
    if jogo.stage == "reply" then                           -- fechou com um pedido à espera: quem pediu torna a falar
      dita = {jogo.caller, "fala.pede_" .. variante.stakes[jogo.asked]}
      poe_fala()
    end
    mesa.depois(continua)
  end
end

function passo(segundos)
  local escolhido = cartas.passo(segundos)
  if not escolhido then return end
  local carta = tonumber(escolhido:match("^carta%-(%d)$"))
  if carta then joga(jogo.blind and {kind = "play", place = carta} or {kind = "play", card = jogo.hands[olho][carta]})
  elseif escolhido == "aceitar" then joga{kind = "accept"}
  elseif escolhido == "correr" then joga{kind = "run"}
  elseif escolhido == "pedir" then joga{kind = "raise"}
  elseif escolhido == "seguir" then
    tocar("som/clique.wav")
    cala()
    cartas.sem_botoes()
    mesa.lugares({})
    rules.next_hand(variante, jogo)
    coberta = #pessoas > 1
    guarda()
    da_as_cartas()
  end
end

function acionou(nome_do_botao)
  if nome_do_botao ~= "pronto" then return end
  tocar("som/clique.wav")
  fechar_tela("passar")
  coberta = false
  arruma(0.25)
  mesa.depois(continua)
end
