-- SPDX-License-Identifier: MIT
-- A tela do xadrez: põe o estado no tabuleiro, escuta a pessoa, chama a máquina, escreve os lances e diz como acabou. As regras estão em regras/, a mesa, em
-- comum/mesa.lua, e o tabuleiro, em scripts/tabuleiro.lua.
-- O lado é 1 para as brancas e -1 para as pretas, como nas regras. A pessoa 1 é você; a 2, a máquina ou quem joga no mesmo aparelho.
local salvar = incluir("comum/partida.lua")
local mesa = incluir("comum/mesa.lua")
local tabuleiro = incluir("scripts/tabuleiro.lua")
local Chess, Machine = incluir("regras/notation.lua"), incluir("regras/machine.lua")

local PECAS = {"peao", "cavalo", "bispo", "torre", "dama", "rei"}  -- na ordem dos números das regras
local COR = {[1] = "brancas", [-1] = "pretas"}
local FATIA = 20                                             -- quantos lances do PGN cabem num passo
local GUARDADA, DE_FORA = 1, "partidas/abrir.txt"            -- o espaço da partida guardada à parte, e o arquivo que se pode trocar

local partida                                                -- {jogo, acabou, escolhas, placar}: o que se guarda, como diz comum/menu.lua. Em jogo.virando, {de, para} do peão
                                                             -- que espera a pessoa dizer em que vira: sair ali e voltar mostra a mesma pergunta
local jogo                                                   -- o estado, das regras
local escolha                                                -- a casa da peça escolhida
local pensando = false                                       -- a máquina está pensando, e nada anda
local trabalho                                               -- o PGN que se lê ou escreve, um pouco por passo: {conta, feito}
local pendente                                               -- o que fazer assim que nada andar
local em_pgn                                                 -- a partida em PGN, que a tela mostra
local trocaria                                               -- a que se abriria no lugar da que está em curso: "abrir" ou "de-fora"
local pontinhos = 0

local function contra_maquina() return partida.escolhas.adversario == 1 end
local function pessoa(lado) return (lado == 1) == (partida.jogo.brancas == 1) and 1 or 2 end
local function vez_da_maquina() return contra_maquina() and pessoa(jogo.turn) == 2 end
local function posso_desfazer()                              -- contra a máquina, só se há lance da pessoa na mesa
  return not partida.acabou and (jogo.count > 1 or jogo.count == 1 and (not contra_maquina() or pessoa(-jogo.turn) == 1))
end
local function quem_joga() return contra_maquina() and "maquina" or "pessoa" end
local function imagem(peca) return peca ~= 0 and ("arte/%s-%s.png"):format(PECAS[math.abs(peca)], peca > 0 and "branco" or "preto") or nil end
local function minha(casa) return jogo.board[Chess.square(casa)] * jogo.turn > 0 end

-- ---- mostrar ----
local function pontos()
  local placar = partida.placar
  return "@jogo.pontos_" .. quem_joga() .. "|" .. placar.vitorias[1] .. "|" .. placar.vitorias[2] .. "|" .. placar.empates
end

local function avisa(texto)                                  -- o recado do lado; sem texto, ele some
  mudar_na_tela("aviso", "texto", texto or "", "placar")
  mudar_na_tela("recado", "visivel", texto ~= nil, "placar")
end

-- O lance como se lê na língua da pessoa: as regras escrevem Nf3, e em português é Cf3. Cada letra é um texto de idiomas/.
local function escritos()
  local inicio, lista = Chess.read_position(jogo.start), {}
  local numero, vez = inicio.number, inicio.turn
  for i, lance in ipairs(partida.jogo.escritos) do
    local conta = numero .. (vez == 1 and "." or "…")
    local andou, peca_nova, sinal = lance:match("^(.-)=([NBRQ])(.*)$")  -- exd8=Q+ é exd8, Q e +
    local peca = lance:match("^[NBRQK]")
    if peca_nova then lista[i] = "@lance.vira_" .. peca_nova:lower() .. "|" .. conta .. "|" .. andou .. "|" .. sinal
    elseif peca then lista[i] = "@lance." .. peca:lower() .. "|" .. conta .. "|" .. lance:sub(2)
    else lista[i] = conta .. " " .. lance end
    if vez == -1 then numero = numero + 1 end
    vez = -vez
  end
  return lista
end

local function textos()
  mudar_na_tela("vez", "texto", vez_da_maquina() and "@jogo.pensando|..." or "@jogo.vez_" .. quem_joga() .. "_" .. COR[jogo.turn], "placar")
  mudar_na_tela("pontos", "texto", pontos(), "placar")
  mudar_na_tela("desfazer", "ativo", posso_desfazer(), "placar")
  local lista = escritos()
  mudar_na_tela("historico", "visivel", #lista > 0, "placar")
  mudar_na_tela("lances", "escolhido", 0, "placar")
  mudar_na_tela("lances", "itens", lista, "placar")
  mudar_na_tela("lances", "escolhido", #lista, "placar")     -- o último fica à vista
end

local function confere()
  local posicao = {}
  for _, at in ipairs(Chess.squares) do posicao[Chess.name(at)] = imagem(jogo.board[at]) end
  tabuleiro.confere(posicao)
end

local function ultimo()
  if jogo.count == 0 then tabuleiro.ultimo() return end
  local from, to = Chess.parts(jogo.moves[jogo.count])
  tabuleiro.ultimo(Chess.name(from), Chess.name(to))
end

local function marca()                                       -- o rei em xeque; e, sem peça escolhida, as que podem jogar; com ela, para onde vai
  local lista, ja = {}, {}
  if Chess.in_check(jogo) then lista[1] = {Chess.name(jogo.kings[jogo.turn == 1 and 1 or 2]), "arte/xeque.png"} end
  if escolha then lista[#lista + 1] = {escolha, "arte/escolhida.png", 3} end
  if not vez_da_maquina() and not partida.acabou then
    for _, lance in ipairs(Chess.moves(jogo, escolha and Chess.square(escolha))) do
      local from, to = Chess.parts(lance)
      local casa = Chess.name(escolha and to or from)
      if not ja[casa] then
        local toma = jogo.board[to] ~= 0 or to == jogo.passing and math.abs(jogo.board[from]) == 1
        if escolha then lista[#lista + 1] = {casa, toma and "arte/tomada.png" or "arte/destino.png", 50} else lista[#lista + 1] = {casa, "arte/pode.png", 3} end
      end
      ja[casa] = true
    end
  end
  tabuleiro.marca(lista)
end

-- ---- jogar ----
local function guarda()
  partida.jogo.salvo = Chess.save(jogo)
  local motivo = salvar.guarda(partida)                      -- o aviso de que não guardou fica no lugar das vitórias: a caixa não cresce para cima do tabuleiro
  mudar_na_tela("pontos", "visivel", not motivo, "placar")
  mudar_na_tela("detalhe", "visivel", not motivo, "fim")
end

local function mostra_fim()
  local como = Chess.status(jogo)
  local quem = como == "mate" and -jogo.turn or 0
  fechar_tela("placar")
  abrir_tela("fim")
  mudar_na_tela("resultado", "texto", quem == 0 and "@fim.empate" or contra_maquina() and "@fim.maquina_" .. pessoa(quem) or "@fim.pessoa_" .. COR[quem], "fim")
  mudar_na_tela("motivo", "texto", "@fim.motivo_" .. como, "fim")
  mudar_na_tela("detalhe", "texto", pontos(), "fim")
end

local function acaba()
  local mate = Chess.status(jogo) == "mate"
  tocar(not mate and "som/voltar.wav" or contra_maquina() and pessoa(-jogo.turn) == 2 and "som/derrota.wav" or "som/vitoria.wav")
  mostra_fim()
end

local joga
local function continua(calado)                                  -- depois que tudo parou: acabou, é a vez da máquina ou é a da pessoa
  escolha = nil
  tabuleiro.solta()
  confere()
  ultimo()
  textos()
  marca()
  if partida.acabou then
    if not calado then acaba() else mostra_fim() end
    return
  end
  avisa(Chess.in_check(jogo) and "@jogo.xeque" or nil)
end

local function para()                                       -- a máquina esquece o que pensava
  mesa.para()
  pensando = false
end

local function pede()                                       -- a máquina pensa ao lado, e a resposta chega quando estiver pronta
  pensando = true
  mesa.pensa("maquina", {salvo = Chess.save(jogo), contas = Machine.Levels[partida.escolhas.nivel]}, function(lance)
    pensando = false
    joga(lance)
  end)
end

function joga(lance)                                         -- o da pessoa e o da máquina passam por aqui; quem diz se vale são as regras
  local from, to = Chess.parts(lance)
  local de, para, peca = Chess.name(from), Chess.name(to), jogo.board[from]
  local peao, rei = math.abs(peca) == 1, math.abs(peca) == 6
  local tomada = jogo.board[to] ~= 0 and para or peao and (to - from) % 10 ~= 0 and Chess.name(to - 10 * jogo.turn) or nil  -- de passagem, está ao lado
  local escrito = Chess.write_move(jogo, lance)
  local certo, motivo = Chess.play(jogo, lance)
  if not certo then error(motivo, 0) end
  local escrita = partida.jogo.escritos
  escrita[#escrita + 1] = escrito
  local como = Chess.status(jogo)
  if como ~= "playing" then
    local placar = partida.placar
    partida.acabou = true
    if como == "mate" then placar.vitorias[pessoa(-jogo.turn)] = placar.vitorias[pessoa(-jogo.turn)] + 1 else placar.empates = placar.empates + 1 end
  end
  guarda()
  escolha = nil
  tabuleiro.marca()
  if tomada then tabuleiro.tira(tomada) end
  tabuleiro.leva(de, para, 0.28)
  if rei and math.abs(to - from) == 2 then                   -- o roque: a torre pula o rei
    tabuleiro.leva(Chess.name(to > from and to + 1 or to - 2), Chess.name((from + to) // 2), 0.28)
  end
  tocar(tomada and "som/captura.wav" or "som/peca.wav")
  mesa.depois(function()
    if peao and jogo.board[to] ~= peca then
      tocar("som/poder.wav")
      tabuleiro.coroa(para, imagem(jogo.board[to]))
    elseif como == "playing" and Chess.in_check(jogo) then
      tocar("som/aviso.wav")
    end
    mesa.depois(continua)
  end)
end

-- ---- escolher ----
local function lances_para(casa)                             -- os da peça escolhida que param ali: mais de um só na promoção
  local lista = {}
  for _, lance in ipairs(Chess.moves(jogo, Chess.square(escolha))) do
    local _, to = Chess.parts(lance)
    if Chess.name(to) == casa then lista[#lista + 1] = lance end
  end
  return lista
end

local function larga()
  escolha = nil
  confere()
  marca()
end

local function pega(casa)
  if #Chess.moves(jogo, Chess.square(casa)) == 0 then return false end
  escolha = casa
  marca()
  avisa(Chess.in_check(jogo) and "@jogo.xeque" or nil)
  return true
end

local function recusa(texto)
  tocar("som/erro.wav")
  avisa(Chess.in_check(jogo) and "@jogo.saia_do_xeque" or texto)
end

local function vai(casa)
  local lista = lances_para(casa)
  if #lista == 0 then return false end
  if #lista == 1 then joga(lista[1]) return true end
  partida.jogo.virando = {de = escolha, para = casa}         -- o peão chegou ao fim: a tela pergunta, e o jogo espera
  guarda()
  return true
end

local function pergunta()                                   -- em que o peão vira
  escolha = partida.jogo.virando.de
  marca()
  abrir_tela("promocao")
  for i = 2, 5 do mudar_na_tela(PECAS[i], "figura", imagem(i * jogo.turn), "promocao") end
end

local function vira_em(qual)                                 -- a resposta da tela; sem ela, o peão volta
  fechar_tela("promocao")
  local pedido = partida.jogo.virando
  partida.jogo.virando = nil
  for _, lance in ipairs(Chess.moves(jogo, Chess.square(pedido.de))) do
    local _, to, peca = Chess.parts(lance)
    if Chess.name(to) == pedido.para and PECAS[peca] == qual then joga(lance) return end
  end
  guarda()
  larga()
end

local function toca(casa)
  if casa == escolha then
    larga()
  elseif escolha and vai(casa) then
    return
  elseif minha(casa) then
    if not pega(casa) then recusa("@jogo.presa") end
  else
    recusa(escolha and "@jogo.nao_vale" or "@jogo.escolha_uma")
  end
end

local function escuta(fez, casa)
  if fez == "toca" then
    toca(casa)
  elseif fez == "pega" then                                  -- começou a arrastar
    if minha(casa) and escolha ~= casa and not pega(casa) then recusa("@jogo.presa") end
  elseif not escolha then                                    -- a peça do dedo já não é a escolhida
    confere()
  elseif fez == "larga" or fez == "desiste" then
    if fez == "larga" and casa and casa ~= escolha then
      if vai(casa) then return end
      recusa("@jogo.nao_vale")
    end
    tabuleiro.devolve(escolha)
  end
end

local function arrasta(casa) return not vez_da_maquina() and minha(casa) and #Chess.moves(jogo, Chess.square(casa)) > 0 end

local function desfaz()
  if mesa.ocupada() and not pensando then return end
  tabuleiro.solta()                                          -- o dedo que já está na tela não escolhe entre os lances de antes
  if escolha then                                            -- primeiro, solta a peça escolhida, também a que está no dedo
    larga()
    avisa(Chess.in_check(jogo) and "@jogo.xeque" or nil)
    return
  end
  if not posso_desfazer() then return end
  para()                                                     -- a resposta que a máquina preparava não vale mais
  tabuleiro.marca()
  repeat                                                     -- contra a máquina, o lance dela e o seu
    local antes = table.move(jogo.board, 1, #jogo.board, 1, {})
    local from, to = Chess.parts(Chess.unmake(jogo))
    table.remove(partida.jogo.escritos)
    tabuleiro.leva(Chess.name(to), Chess.name(from), 0.25)
    if math.abs(jogo.board[from]) == 6 and math.abs(to - from) == 2 then
      tabuleiro.leva(Chess.name((from + to) // 2), Chess.name(to > from and to + 1 or to - 2), 0.25)
    else
      for _, at in ipairs(Chess.squares) do                  -- a tomada volta, também a de passagem, que não estava na casa do lance
        if at ~= from and jogo.board[at] ~= 0 and jogo.board[at] ~= antes[at] then tabuleiro.volta(Chess.name(at), imagem(jogo.board[at])) end
      end
    end
  until not vez_da_maquina()
  guarda()
  tocar("som/voltar.wav")
  mesa.depois(continua)
end

function maquina(entrada)                                    -- roda ao lado do jogo: só recebe e devolve valores
  return Machine.think(Chess.load(entrada.salvo), entrada.contas)
end

-- ---- a partida em texto ----
-- O motivo pode trazer um pedaço do arquivo que se leu: curto, numa linha, e sem byte solto de letra com acento.
local function nao_deu_por(motivo)
  motivo = motivo:gsub("[%c|]", " "):gsub("[\x80-\xFF]+", function(letras) return utf8.len(letras) and letras or "?" end)
  if utf8.len(motivo) > 60 then                             -- o que cabe ao lado do tabuleiro; o resto sai no terminal
    dizer(motivo)
    motivo = motivo:sub(1, utf8.offset(motivo, 61) - 1) .. "…"
  end
  return "@partida.nao_deu|" .. motivo
end

local function abre_texto()                                  -- a tela com a posição, os lances e o que fazer com eles
  local quem = {"Pessoa", contra_maquina() and "Máquina" or "Outra pessoa"}
  local brancas = partida.jogo.brancas
  local conta = Chess.write_game(jogo, {{"Event", "Xadrez do Ateliê"}, {"White", quem[brancas]}, {"Black", quem[3 - brancas]}})
  trabalho = {conta = conta, feito = function(texto, motivo)
    em_pgn = texto or nil
    abrir_tela("partida")
    mudar_na_tela("posicao", "texto", Chess.write_position(jogo), "partida")
    mudar_na_tela("todos", "itens", escritos(), "partida")
    mudar_na_tela("todos", "escolhido", jogo.count, "partida")
    mudar_na_tela("todos", "visivel", jogo.count > 0, "partida")
    mudar_na_tela("feito", "texto", texto and "" or nao_deu_por(motivo), "partida")
    mudar_na_tela("guardar", "ativo", em_pgn ~= nil, "partida")
    mudar_na_tela("abrir", "ativo", recuperar(GUARDADA) ~= nil, "partida")
  end}
end

local function guarda_texto()
  local motivo = guardar({fen = Chess.write_position(jogo), pgn = em_pgn}, GUARDADA, "Xadrez em PGN")
  dizer(em_pgn)                                              -- quem abriu pelo terminal copia daqui
  mudar_na_tela("feito", "texto", motivo and nao_deu_por(motivo) or "@partida.guardada", "partida")
  mudar_na_tela("abrir", "ativo", not motivo, "partida")
end

-- Troca a partida da mesa por outra, lida de um texto: PGN, ou só a posição, em FEN. O placar fica.
local function abre_outra(qual)
  local function pronta(outra)
    trabalho = {conta = Chess.write_moves(outra), feito = function(escritos_dela)
      jogo = outra
      partida.jogo.escritos, partida.jogo.virando, partida.acabou = escritos_dela, nil, Chess.status(jogo) ~= "playing"
      guarda()
      if partida.acabou then abrir_tela("placar") end
      continua()
      if not partida.acabou then avisa("@jogo.aberta|" .. jogo.count) end
    end}
  end
  local function nao_deu(motivo)                             -- a que estava na mesa continua
    local texto_dele = nao_deu_por(motivo)
    avisa(texto_dele)
    if partida.acabou then
      mostra_fim()
      mudar_na_tela("detalhe", "texto", texto_dele, "fim")
    end
  end
  local texto
  if qual == "abrir" then
    local guardada = recuperar(GUARDADA)
    texto = guardada and guardada.pgn or ""
  else
    local leu, lido = pcall(ler_texto, DE_FORA)              -- o arquivo é da pessoa: pode faltar, ser grande demais ou não ser UTF-8
    if not leu then nao_deu(tostring(lido):match("ler_texto: (.*)") or tostring(lido)) return end
    texto = lido
  end
  if texto:find("^%s*[1-8pnbrqkPNBRQK]+/") then
    local outra, motivo = Chess.read_position(texto)
    if outra then pronta(outra) else nao_deu(motivo) end
    return
  end
  trabalho = {conta = Chess.read_game(texto), feito = function(outra, motivo)
    if outra then pronta(outra) else nao_deu(motivo) end
  end}
end

local function vira()
  partida.jogo.virado = not partida.jogo.virado
  guarda()
  tabuleiro.abre(mesa, partida.jogo.virado)
  continua(true)
end

-- ---- o que o jogador avisa ----
function comeco()
  partida = recuperar()
  partida.placar = partida.placar or {vitorias = {0, 0}, empates = 0, brancas = 3 - partida.escolhas.comeca}
  if partida.jogo then
    local motivo
    jogo, motivo = Chess.load(partida.jogo.salvo)
    if not jogo then error(motivo, 0) end
  else
    partida.placar.brancas = 3 - partida.placar.brancas      -- na primeira, quem se escolheu; dali em diante, um de cada vez
    partida.jogo = {brancas = partida.placar.brancas, virado = partida.placar.brancas == 2, escritos = {}}
    jogo = Chess.read_position()
  end
  guarda()
  tabuleiro.abre(mesa, partida.jogo.virado)
  mesa.foco(partida.jogo.virado and "d7" or "e2")
  abrir_tela("placar")
  continua()
end

function passo(segundos)
  if trabalho then
    local feito = trabalho.feito
    local texto, motivo = Chess.continue(trabalho.conta, FATIA)
    if texto ~= nil then
      trabalho = nil
      feito(texto, motivo)
    end
    return
  end
  local fez, casa = tabuleiro.passo(segundos, arrasta)
  if pendente and (pensando or not mesa.ocupada()) then
    local fazer = pendente
    pendente = nil
    para()
    fazer()
    return
  end
  if not mesa.ocupada() and not partida.acabou then
    if partida.jogo.virando then pergunta() return end
    if vez_da_maquina() then pede() end
  end
  if fez then
    escuta(fez, casa)
  elseif apertou("voltar") then
    desfaz()
  end
  if pensando then                                           -- o sinal de que ela pensa: os pontos andam
    local antes = pontinhos // 0.25
    pontinhos = (pontinhos + segundos) % 1
    if pontinhos // 0.25 ~= antes then mudar_na_tela("vez", "texto", "@jogo.pensando|" .. ("."):rep(pontinhos // 0.25), "placar") end
  end
end

local function troca(qual)                                   -- a partida da mesa pela guardada, "abrir", ou pela do arquivo, "de-fora"
  fechar_tela("partida")
  abrir_tela("placar")
  pendente = function() abre_outra(qual) end
end

function acionou(nome, _, tela)
  if nome == "desfazer" then
    desfaz()
  elseif nome == "pausar" then                               -- é de comum/pausa.lua, em qualquer tela
    return
  elseif tela == "promocao" then
    vira_em(nome)
  elseif nome == "virar" or nome == "texto" then             -- da pausa; a que estava embaixo sai, e volta quando isto acabar
    tocar("som/clique.wav")
    for _, uma in ipairs{"pausa", "trocar", "partida", "promocao", "fim"} do fechar_tela(uma) end
    pendente = nome == "virar" and vira or abre_texto
  elseif tela == "partida" and nome ~= "todos" then
    tocar("som/clique.wav")
    if nome == "guardar" then
      guarda_texto()
    elseif nome == "fechar" then
      fechar_tela("partida")
      if partida.acabou then mostra_fim() end
    elseif partida.acabou or jogo.count == 0 then
      troca(nome)
    else                                                     -- há uma partida em curso, e a outra toma o lugar dela
      trocaria = nome
      abrir_tela("trocar")
    end
  elseif tela == "trocar" then
    tocar("som/clique.wav")
    fechar_tela("trocar")
    if nome == "trocar" then troca(trocaria) end
  end
end
