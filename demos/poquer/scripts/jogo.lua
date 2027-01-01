-- SPDX-License-Identifier: MIT
-- A tela do pôquer: põe a mesa, escuta a pessoa, chama a máquina e diz quem ganhou cada mão, e com quê. As regras estão em regras/, a mesa, em comum/mesa.lua, e as
-- cartas, em scripts/cartas.lua.
--
-- Toda carta que aparece sai de game.view, do lugar de quem está olhando: `olho`. A máquina recebe a mesma coisa, do lugar dela. Com mais de uma pessoa, `coberta`
-- esconde a mão até quem recebeu o aparelho dizer que está pronto.
local mesa, cartas = incluir("comum/mesa.lua"), incluir("scripts/cartas.lua")
local game, bot, hands = incluir("regras/table.lua"), incluir("regras/machine.lua"), incluir("regras/hands.lua")

local FICHAS = {400, 1000, 2000}                             -- quantas cada um tem no começo: partida curta, média ou longa
local PEQUENA, GRANDE = 10, 20
local OURO, VERDE, CINZA = {0.98, 0.78, 0.3}, {0.2, 0.55, 0.36}, {0.45, 0.45, 0.5}
local AZUL, VINHO, CREME, APAGADO = {0.22, 0.36, 0.6}, {0.72, 0.26, 0.28}, {1, 0.94, 0.8}, {0.3, 0.33, 0.38}

-- Onde fica cada um, a partir de quem olha e no sentido do relógio: as cartas, a placa com o nome e as fichas, e a aposta.
local EU = {mao = {0, 140}, vao = 122, escala = 0.86, placa = {-262, 192}, aposta = {-140, 204}}
local ESQUERDA, CANTO_ESQUERDO = {mao = {-262, 54}, placa = {-262, 112}, aposta = {-150, 88}}, {mao = {-262, -290}, placa = {-262, -228}, aposta = {-262, -174}}
local CIMA = {mao = {0, -290}, placa = {0, -228}, aposta = {0, -174}}
local CANTO_DIREITO, DIREITA = {mao = {262, -290}, placa = {262, -228}, aposta = {262, -174}}, {mao = {262, 54}, placa = {262, 112}, aposta = {150, 88}}
local LUGARES = {
  [2] = {EU, CIMA}, [3] = {EU, CANTO_ESQUERDO, CANTO_DIREITO}, [4] = {EU, CANTO_ESQUERDO, CIMA, CANTO_DIREITO},
  [5] = {EU, ESQUERDA, CANTO_ESQUERDO, CANTO_DIREITO, DIREITA}, [6] = {EU, ESQUERDA, CANTO_ESQUERDO, CIMA, CANTO_DIREITO, DIREITA},
}
local GUARDADA = 0.3                                         -- o tamanho da carta que espera a vez atrás da placa de quem dá: maior, passaria da beira dela
local LINHA, LINHA_DE_CIMA = 326, 262                        -- as duas linhas de botões
local COLUNAS = {-267, -89, 89, 267}

local partida                                                -- {jogo, acabou, escolhas, placar}, como diz comum/menu.lua, e mais {aumento, ditas}: o que se guarda
local t                                                      -- a mesa das regras
local pessoas, olho, coberta                                 -- quantas pessoas: são os primeiros lugares
local maos, abertas, visto = {}, {}, {}                      -- as cartas de cada um, as da mesa, e as fichas e a aposta que já se mostraram
local aumento                                                -- a aposta que a pessoa está escolhendo, ou nada
local continua

local function e_pessoa(lugar) return lugar <= pessoas end
local function onde(lugar) return LUGARES[#t.seats][(lugar - olho) % #t.seats + 1] end
local function nome(lugar)
  if not e_pessoa(lugar) then return "@jogo.nome_" .. lugar end
  return pessoas == 1 and "@jogo.voce" or "@jogo.pessoa_" .. lugar
end
local function visao() return game.view(t, olho) end

-- ---- mostrar ----
local function so_as_cegas(antes)                            -- a mão acabou nas cegas, e a mesa já diz o fim dela: mostra-se antes o que era ao dar as cartas
  local grande = t.big_seat
  local pequena = grande
  repeat pequena = (pequena - 2) % #t.seats + 1 until #t.seats[pequena].hole > 0   -- quem está logo antes, com cartas
  for lugar in ipairs(t.seats) do
    local cega = math.min(antes[lugar], lugar == grande and t.big or lugar == pequena and t.small or 0)
    visto[lugar] = {fichas = antes[lugar] - cega, aposta = cega}
  end
end

local function atualiza()                                    -- o que a tela mostra passa a ser o que a mesa diz
  for lugar, um in ipairs(t.seats) do visto[lugar] = {fichas = um.chips, aposta = um.bet, fora = um.chips == 0 and t.result ~= nil} end
end

local function placas()
  for lugar, um in ipairs(t.seats) do
    local aqui, vez = onde(lugar).placa, t.turn == lugar
    local fora = visto[lugar].fora or um.folded and (t.turn > 0 or #um.hole == 0)   -- perdeu tudo, ou saiu da mão
    local cor = vez and OURO or fora and APAGADO or AZUL
    cartas.fundo("lugar-" .. lugar, "arte/lugar.png", aqui[1], aqui[2], 30, cor)
    local tinta = vez and cartas.tinta or fora and {0.75, 0.77, 0.8} or cartas.branco
    local fichas = visto[lugar].fichas
    cartas.escreve("nome-" .. lugar, nome(lugar), {x = aqui[1], y = aqui[2] - 13, altura = 16, largura = 130, ordem = 31, cor = tinta})
    cartas.escreve("fichas-" .. lugar, fichas == 0 and (fora and "@jogo.sem_fichas" or "@jogo.tudo_na_mesa") or tostring(fichas),
      {x = aqui[1], y = aqui[2] + 14, altura = 17, largura = 150, ordem = 31, cor = tinta})
    if lugar == t.button then cartas.fundo("dono", "arte/dono.png", aqui[1] + 74, aqui[2] - 28, 35) end
  end
end

local function apostas()
  for lugar in ipairs(t.seats) do
    local aqui, quanto = onde(lugar).aposta, visto[lugar].aposta
    if quanto > 0 then
      cartas.fundo("aposta-" .. lugar, "arte/ficha.png", aqui[1] - 24, aqui[2], 32)
      cartas.escreve("quanto-" .. lugar, tostring(quanto), {x = aqui[1] - 5, y = aqui[2], altura = 17, lado = "esquerda", ordem = 33, cor = CREME})
    else
      cartas.tira("aposta-" .. lugar)
      cartas.apaga("quanto-" .. lugar)
    end
  end
end

local function pote()                                        -- o total e, se alguém já pôs tudo, como ele se divide
  for linha = 1, 5 do cartas.apaga("fim-" .. linha) end
  local potes, total = game.pots(t), 0
  for _, um in ipairs(potes) do total = total + um.chips end
  if t.result then for _, um in ipairs(visto) do total = total + um.aposta end end   -- acabou nas cegas: a mesa já repartiu o pote
  cartas.escreve("pote", total > 0 and "@jogo.pote|" .. total or "", {x = 0, y = -12, altura = 24, ordem = 20, cor = CREME})
  local partes = {}
  for i, um in ipairs(potes) do partes[i] = tostring(um.chips) end
  cartas.escreve("potes", #potes > 1 and "@jogo.potes|" .. table.concat(partes, " + ") or "", {x = 0, y = 20, altura = 16, largura = 260, ordem = 20, cor = CREME})
end

local function minha_mao()                                   -- a mão de quem olha, em palavras, quando já há mesa
  local cada, frase = t.seats[olho], ""
  if not coberta and not cada.folded and #cada.hole == 2 and #abertas >= 3 then
    local todas = {cada.hole[1], cada.hole[2]}
    for i = 1, #abertas do todas[#todas + 1] = t.board[i] end
    frase = "@mao.n_" .. hands.category(hands.score(todas))
  end
  cartas.escreve("minha", frase, {x = 262, y = 192, altura = 18, largura = 180, ordem = 20, cor = CREME})
end

local function textos()
  mudar_na_tela("mao", "texto", "@jogo.mao|" .. t.hand, "placar")
  mudar_na_tela("cegas", "texto", "@jogo.cegas|" .. t.small .. "|" .. t.big, "placar")
  placas()
  apostas()
  minha_mao()
end

local function lugar_da_carta(lugar, i, face, ordem)
  local aqui = onde(lugar)
  return {x = aqui.mao[1] + (i - 1.5) * (aqui.vao or 58), y = aqui.mao[2], escala = aqui.escala or 0.42, face = face, ordem = (ordem or 10) + i}
end

-- Onde cada carta das mãos está agora, pelo que `olho` vê. `dando`: uma por vez, a partir de quem dá.
local function arruma(segundos, dando)
  local veem = visao()
  local mostradas = not dando and t.result and t.result.shown   -- no fim, a mão que se mostrou está aberta para todos, também para a dona; ao dar, nenhuma
  for lugar, mao in ipairs(maos) do
    local abre = (mostradas or lugar == olho and not coberta) and veem.seats[lugar].hole or {}
    for i, carta in ipairs(mao) do
      local vez = (lugar - t.button - 1) % #t.seats + (i - 1) * #t.seats
      cartas.poe(carta, lugar_da_carta(lugar, i, abre[i] and hands.text(abre[i])), segundos, dando and vez * 0.08 or nil)
    end
  end
end

local function lugar_aberta(i) return {x = (i - 3) * 90, y = -88, escala = 0.64, face = hands.text(t.board[i]), ordem = 10 + i} end

-- ---- escolher ----
local function guarda()
  partida.jogo, partida.aumento = t, aumento
  local motivo = guardar(partida)
  if motivo then dizer("não guardou: " .. motivo) end
end

local function escolhas()
  cartas.sem_botoes()
  local lista = {}
  if t.turn == 0 then
    lista[1] = cartas.botao("seguir", "@jogo.seguir", 0, LINHA, VERDE)
  elseif e_pessoa(t.turn) and t.turn == olho and not coberta then
    local posso = game.moves(t)
    if aumento then
      local faixa = posso.raise
      lista = {
        cartas.botao("minimo", "@jogo.minimo", COLUNAS[1], LINHA_DE_CIMA, AZUL), cartas.botao("metade", "@jogo.metade", COLUNAS[2], LINHA_DE_CIMA, AZUL),
        cartas.botao("o-pote", "@jogo.o_pote", COLUNAS[3], LINHA_DE_CIMA, AZUL), cartas.botao("tudo", "@jogo.tudo", COLUNAS[4], LINHA_DE_CIMA, VINHO),
        cartas.botao("voltar", "@jogo.voltar", COLUNAS[1], LINHA, CINZA), cartas.botao("menos", "-", COLUNAS[2] - 42, LINHA, AZUL, "arte/botao-curto.png", 80),
        cartas.botao("mais", "+", COLUNAS[2] + 46, LINHA, AZUL, "arte/botao-curto.png", 80),
        cartas.botao("apostar", (aumento == faixa.to and "@jogo.aposta_tudo|" or t.price == 0 and "@jogo.aposta|" or "@jogo.aumenta|") .. aumento, 178, LINHA, VERDE, "arte/botao-largo.png", 344),
      }
    else
      if posso.call then
        lista[#lista + 1] = cartas.botao("sair", "@jogo.sair", COLUNAS[1] + 89, LINHA, CINZA)
        lista[#lista + 1] = cartas.botao("pagar", (posso.call == t.seats[olho].chips and "@jogo.paga_tudo|" or "@jogo.paga|") .. posso.call, 0, LINHA, VERDE)
      else
        lista[#lista + 1] = cartas.botao("passar", "@jogo.passar", 0, LINHA, VERDE)
      end
      if posso.raise then lista[#lista + 1] = cartas.botao("aumentar", t.price == 0 and "@jogo.apostar" or "@jogo.aumentar", COLUNAS[4] - 89, LINHA, VINHO) end
    end
  end
  mesa.lugares(lista)
end

local function escolhe_valor(qual)
  local faixa, total = game.moves(t).raise, 0
  for _, um in ipairs(t.seats) do total = total + um.total end
  local cobre = t.price - t.seats[olho].bet
  local quanto = aumento
  if qual == "minimo" then quanto = faixa.from
  elseif qual == "metade" then quanto = t.price + (total + cobre) // 2
  elseif qual == "o-pote" then quanto = t.price + total + cobre
  elseif qual == "tudo" then quanto = faixa.to
  elseif qual == "menos" then quanto = aumento - t.big
  elseif qual == "mais" then quanto = aumento + t.big end
  aumento = math.max(faixa.from, math.min(faixa.to, quanto))
  tocar("som/escolher.wav")
  guarda()
  escolhas()
end

-- ---- jogar ----
local function leva(pecas, x, y)                             -- vão para um lugar, somem, e a peça é apagada
  for _, carta in ipairs(pecas) do
    cartas.poe(carta, {x = x, y = y, escala = 0.42, ordem = carta.ordem, face = carta.face}, 0.3)
    mesa.anda(opacidade, {peca = carta.peca, quanto = 0, segundos = 0.3, curva = "comeco-suave"}, "sumiu")
  end
end

function sumiu(peca)
  apagar(peca)
  mesa_chegou()
end

local function recolhe_apostas()                             -- as fichas de cada um vão para o pote
  local alguma = false
  for lugar in ipairs(t.seats) do
    if visto[lugar].aposta > 0 then
      local aqui = onde(lugar).aposta
      local ficha = cartas.imagem("Ficha", "arte/ficha.png", aqui[1] - 24, aqui[2], 34)
      mesa.anda(deslizar, {peca = ficha, em = {0, -12}, segundos = 0.35}, "sumiu")
      visto[lugar].aposta, alguma = 0, true
    end
  end
  apostas()
  if alguma then tocar("som/moeda.wav") end
end

local function monta()                                       -- as peças, do estado: ao abrir e a cada mão
  local de = onde(t.button).placa
  for lugar, um in ipairs(t.seats) do
    maos[lugar] = {}
    if not um.folded then
      for i = 1, #um.hole do maos[lugar][i] = cartas.nova{x = de[1], y = de[2], escala = GUARDADA, ordem = 10 + i} end
    end
  end
  abertas = {}
end

local function abre_a_mesa(rapido)                           -- as cartas da mesa que ainda não apareceram, uma por vez
  local de, espera = onde(t.button).placa, 0
  for i = #abertas + 1, #t.board do
    local carta, destino = cartas.nova{x = de[1], y = de[2], escala = GUARDADA, ordem = 10 + i}, lugar_aberta(i)
    abertas[i] = carta
    cartas.poe(carta, destino, rapido and 0 or 0.35, not rapido and espera or nil)
    espera = espera + (i >= 3 and 0.8 or 0.15)               -- a virada e o rio se fazem esperar
  end
end

local function quem_levou()                                  -- uma linha por vencedor; potes seguidos do mesmo viram um
  local linhas = {}
  for _, um in ipairs(t.result.pots) do
    local antes = linhas[#linhas]
    if antes and table.concat(antes.winners, " ") == table.concat(um.winners, " ") then antes.chips = antes.chips + um.chips
    else linhas[#linhas + 1] = {chips = um.chips, winners = um.winners, category = um.category} end
  end
  return linhas
end

local function conta_o_fim()
  cartas.escreve("pote", "", {})
  cartas.escreve("potes", "", {})
  local linhas = quem_levou()
  local vao = math.min(26, 76 // #linhas)
  for i, um in ipairs(linhas) do
    local com = um.category > 0 and "@mao.n_" .. um.category or "@jogo.todos_sairam"
    local quem = #um.winners
    local frase = quem == 1 and "@jogo.levou|" .. nome(um.winners[1]) .. "|" .. um.chips .. "|" .. com
      or quem == 2 and "@jogo.dividem|" .. nome(um.winners[1]) .. "|" .. nome(um.winners[2]) .. "|" .. um.chips .. "|" .. com
      or "@jogo.varios|" .. quem .. "|" .. um.chips .. "|" .. com
    cartas.escreve("fim-" .. i, frase, {x = 0, y = -12 + (i - 1) * vao, altura = math.min(20, vao - 4), largura = #linhas > 1 and 620 or 600, ordem = 45, cor = CREME})
  end
end

local function destaca()                                     -- as cinco cartas que ganharam ficam acesas, e o resto se apaga
  if not t.result.shown then return end
  local melhor = {}
  for _, um in ipairs(t.result.pots) do
    for _, lugar in ipairs(um.winners) do
      local todas = {t.seats[lugar].hole[1], t.seats[lugar].hole[2], table.unpack(t.board)}
      for _, carta in ipairs(hands.best(todas)) do melhor[hands.text(carta)] = true end
    end
  end
  local function olha(carta)
    if not melhor[carta.face] then mesa.anda(opacidade, {peca = carta.peca, quanto = 0.4, segundos = 0.3}) end
  end
  for _, carta in ipairs(abertas) do olha(carta) end
  for _, mao in ipairs(maos) do for _, carta in ipairs(mao) do olha(carta) end end
end

local function alguem_joga()                                 -- ainda há pessoa com fichas
  for lugar = 1, pessoas do if t.seats[lugar].chips > 0 then return true end end
  return false
end

local function ve_se_acabou()                               -- depois de todo passo da regra: as cegas também acabam uma partida. Conta no placar uma vez só
  if partida.acabou or not t.result then return end
  local ganhou = game.winner(t)
  if not ganhou and alguem_joga() then return end
  local lado = ganhou and e_pessoa(ganhou) and 1 or 2
  partida.acabou, partida.placar[lado] = true, partida.placar[lado] + 1
end

local function mostra_fim()
  local ganhou = game.winner(t)
  fechar_tela("placar")
  abrir_tela("fim")
  local frase = not (ganhou and e_pessoa(ganhou)) and "@fim.perdeu" or pessoas == 1 and "@fim.ganhou" or "@fim.ganhou_pessoa|" .. ganhou
  mudar_na_tela("resultado", "texto", frase, "fim")
  mudar_na_tela("detalhe", "texto", "@fim.detalhe|" .. t.hand .. "|" .. partida.placar[1] .. "|" .. partida.placar[2], "fim")
end

local function acaba_mao()
  cartas.cala()
  atualiza()
  textos()
  conta_o_fim()
  destaca()
  local meu = false
  for _, um in ipairs(t.result.pots) do for _, lugar in ipairs(um.winners) do meu = meu or e_pessoa(lugar) end end
  if partida.acabou then
    local ganhou = game.winner(t)
    tocar(ganhou and e_pessoa(ganhou) and "som/vitoria.wav" or "som/derrota.wav")
    cartas.espera(2)
    mesa.depois(mostra_fim)
  else
    tocar(meu and "som/acerto.wav" or "som/voltar.wav")
    cartas.espera(0.6)
    mesa.depois(escolhas)
  end
end

-- Depois de cada jogada: as fichas vão ao pote, as mãos se abrem se é o fim, e a mesa ganha as cartas que faltavam.
local function segue()
  cartas.apaga("aviso")
  if #abertas == #t.board and not t.result then continua() return end
  recolhe_apostas()
  if t.result then
    cartas.cala()                                            -- nenhum balão por cima das mãos que se abrem
    arruma(0.35)
  else
    atualiza()
  end
  mesa.depois(function()
    if #abertas < #t.board then tocar("som/carta.wav") end
    abre_a_mesa()
    mesa.depois(continua)
  end)
end

local function poe_falas(quantas)                            -- as últimas que os outros disseram desde a vez de `olho`
  cartas.cala()
  local ouve = {}
  for _, uma in ipairs(partida.ditas) do
    if uma.lugar == olho then ouve = {} else ouve[#ouve + 1] = uma end
  end
  for i = math.max(1, #ouve - quantas + 1), #ouve do
    local aqui = onde(ouve[i].lugar).mao
    cartas.fala("fala-" .. ouve[i].lugar, ouve[i].frase, aqui[1], aqui[2] > 0 and 20 or aqui[2] + 2, aqui[1] > 0 and "direita" or "esquerda")
  end
end

local function passa_a_vez()                                 -- a mesa já gira para quem recebe, com a mão coberta, e nada diz o que há nela
  olho, coberta = t.turn, true
  for lugar in ipairs(t.seats) do cartas.tira("aposta-" .. lugar) end
  poe_falas(#t.seats)                                        -- quem recebe o aparelho vê o que os outros disseram desde a vez dele
  textos()
  arruma(0)
  mesa.depois(function()
    abrir_tela("passar")
    mudar_na_tela("quem", "texto", "@passar.quem|" .. t.turn, "passar")
  end)
end

function continua()                                          -- depois que tudo parou: acabou a mão, é a vez da máquina ou é a de uma pessoa
  if t.result then acaba_mao() return end
  textos()
  pote()
  if e_pessoa(t.turn) then
    if coberta or t.turn ~= olho then passa_a_vez() return end
    escolhas()
    mesa.foco(aumento and "apostar" or game.moves(t).check and "passar" or "pagar")   -- uma tecla a mais nunca tira ninguém da mão
    return
  end
  escolhas()
  mesa.pensa("maquina", {visao = game.view(t, t.turn), nivel = partida.escolhas.nivel, semente = t.machine_seed}, function(resposta)
    t.machine_seed = resposta.semente
    joga(resposta.jogada, resposta.quanto)
  end)
end

local function o_que_diz(jogada, quanto, tudo, abriu)        -- `abriu`: é a primeira aposta da rodada, e não um aumento
  if jogada == "fold" then return "@fala.sair" end
  if jogada == "check" then return "@fala.passar" end
  if tudo then return "@fala.tudo" end
  if jogada == "call" then return "@fala.pagar" end
  return (abriu and "@fala.aposta|" or "@fala.aumenta|") .. quanto
end

local function anota(quem, frase)                            -- a última fala de cada um nesta mão, na ordem
  for i, uma in ipairs(partida.ditas) do if uma.lugar == quem then table.remove(partida.ditas, i) break end end
  table.insert(partida.ditas, {lugar = quem, frase = frase})
end

function joga(jogada, quanto)                                -- a da pessoa e a da máquina passam por aqui
  local quem, posso, um = t.turn, game.moves(t), t.seats[t.turn]
  local antes, aposta = um.chips, um.bet
  local certo, motivo = game.act(t, jogada, quanto)
  if not certo then tocar("som/erro.wav") dizer(motivo) return end
  local pos = jogada == "call" and posso.call or jogada == "raise" and quanto - aposta or 0
  anota(quem, o_que_diz(jogada, quanto, pos == antes, posso.check and aposta == 0))
  ve_se_acabou()
  aumento = nil
  guarda()
  cartas.sem_botoes()
  mesa.lugares({})
  visto[quem] = {fichas = antes - pos, aposta = aposta + pos}
  placas()
  apostas()
  poe_falas(1)
  tocar(jogada == "fold" and "som/voltar.wav" or jogada == "check" and "som/peca.wav" or "som/moeda.wav")
  if jogada == "fold" then
    leva(maos[quem], 0, -88)
    maos[quem] = {}
  end
  cartas.espera(0.7)
  mesa.depois(segue)
end

local function da_as_cartas(antes)                           -- `antes`: as fichas de cada um antes das cegas; nada na primeira mão, que as cegas não fecham
  cartas.tira("dono")
  monta()
  for linha = 1, 5 do cartas.apaga("fim-" .. linha) end
  if t.result then so_as_cegas(antes) else atualiza() end
  textos()
  pote()
  tocar("som/embaralhar.wav")
  arruma(0.25, true)
  mesa.depois(segue)
end

local function nova_mao()
  local todas = {}
  for _, mao in ipairs(maos) do for _, carta in ipairs(mao) do todas[#todas + 1] = carta end end
  for _, carta in ipairs(abertas) do todas[#todas + 1] = carta end
  maos, abertas = {}, {}
  leva(todas, 0, -88)
  cartas.cala()
  local antes = {}
  for lugar, um in ipairs(t.seats) do antes[lugar] = um.chips end
  game.start(t)
  partida.ditas = {}
  ve_se_acabou()
  coberta = pessoas > 1
  guarda()
  mesa.depois(function() da_as_cartas(antes) end)
end

function maquina(entrada)                                    -- roda ao lado do jogo: só recebe o que o jogador dela vê
  local jogada, quanto, semente = bot.decide(entrada.visao, entrada.nivel, entrada.semente)
  return {jogada = jogada, quanto = quanto, semente = semente}
end

-- ---- o que o jogador avisa ----
function comeco()
  partida = recuperar()
  partida.placar, partida.ditas = partida.placar or {0, 0}, partida.ditas or {}
  local quantos = partida.escolhas.jogadores + 1
  pessoas = math.min(partida.escolhas.pessoas, quantos)
  olho, coberta = 1, pessoas > 1
  local nova = not partida.jogo
  if nova then
    local das_cartas, da_maquina = sortear(0, 1000000000000000), nil
    repeat da_maquina = sortear(0, 1000000000000000) until da_maquina ~= das_cartas
    t = game.new{players = quantos, chips = FICHAS[partida.escolhas.fichas], small = PEQUENA, big = GRANDE, seed = das_cartas, machine_seed = da_maquina}
    t.button = sortear(1, quantos)
    game.start(t)
  else
    t, aumento = partida.jogo, partida.aumento              -- fechou ao escolher o aumento: volta a ele
  end
  ve_se_acabou()
  guarda()
  cartas.imagem("Pano", "arte/pano.png", 0, 0, 0)
  abrir_tela("placar")
  if nova then
    if partida.escolhas.pessoas > quantos then               -- pediram mais pessoas do que a mesa tem de lugares
      cartas.escreve("aviso", "@jogo.pessoas_demais|" .. quantos, {x = 0, y = -88, altura = 24, largura = 560, ordem = 45, cor = CREME})
      cartas.espera(3)
    end
    da_as_cartas()
    return
  end
  monta()
  atualiza()
  arruma(0)
  abre_a_mesa(true)
  if not t.result then poe_falas(#t.seats) end
  mesa.depois(continua)
end

function passo(segundos)
  local qual = cartas.passo(segundos)
  if aumento and not mesa.ocupada() and apertou("voltar") then qual = "voltar" end
  if not qual then return end
  if qual == "sair" then joga("fold")
  elseif qual == "passar" then joga("check")
  elseif qual == "pagar" then joga("call")
  elseif qual == "apostar" then joga("raise", aumento)
  elseif qual == "aumentar" then
    aumento = game.moves(t).raise.from
    guarda()
    tocar("som/clique.wav")
    escolhas()
    mesa.foco("apostar")
  elseif qual == "voltar" then
    aumento = nil
    guarda()
    tocar("som/clique.wav")
    escolhas()
    mesa.foco("aumentar")
  elseif qual == "seguir" then
    tocar("som/clique.wav")
    cartas.sem_botoes()
    mesa.lugares({})
    nova_mao()
  else
    escolhe_valor(qual)
  end
end

function acionou(nome_do_botao)
  if nome_do_botao ~= "pronto" then return end
  tocar("som/clique.wav")
  fechar_tela("passar")
  coberta = false
  minha_mao()
  arruma(0.25)
  mesa.depois(continua)
end
