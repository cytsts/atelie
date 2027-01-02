-- SPDX-License-Identifier: MIT
-- A tela das damas: põe o estado no tabuleiro, escuta a pessoa, chama a máquina e diz como acabou. As regras estão em regras/, a mesa, em comum/mesa.lua, e o
-- tabuleiro, em scripts/tabuleiro.lua.
-- O lado é 1 para as brancas e -1 para as pretas, como nas regras. A pessoa 1 é você; a 2, a máquina ou quem joga no mesmo aparelho.
local salvar = incluir("comum/partida.lua")
local mesa = incluir("comum/mesa.lua")
local tabuleiro = incluir("scripts/tabuleiro.lua")
local draughts, ways = incluir("regras/rules.lua"), incluir("regras/caminhos.lua")
local machine = incluir("regras/machine.lua")(draughts)

local IMAGEM = {[1] = "arte/pedra-branca.png", [2] = "arte/dama-branca.png", [-1] = "arte/pedra-preta.png", [-2] = "arte/dama-preta.png"}
local COR = {[1] = "brancas", [-1] = "pretas"}

local partida                                                -- {jogo, acabou, escolhas, placar}: o que se guarda, como diz comum/menu.lua
local jogo                                                   -- o estado, das regras
local lendo                                                  -- a partida guardada, que se abre aos poucos
local lances = {}                                            -- os que valem agora
local escolha                                                -- {de, em, parada, voltas}: a peça escolhida e por onde ela ainda pode ir
local pensando = false                                       -- a máquina está pensando, e nada anda
local pendente                                               -- o que fazer assim que nada andar
local pontinhos = 0

local function contra_maquina() return partida.escolhas.adversario == 1 end
local function pessoa(lado) return (lado == 1) == (partida.jogo.brancas == 1) and 1 or 2 end
local function vez_da_maquina() return contra_maquina() and pessoa(jogo.turn) == 2 end
local function posso_desfazer() return not partida.acabou and #jogo.log > (contra_maquina() and partida.jogo.brancas == 2 and 1 or 0) end  -- só com lance da pessoa na mesa
local function quem_joga() return contra_maquina() and "maquina" or "pessoa" end

-- ---- mostrar ----
local function pontos()
  local placar = partida.placar
  return "@jogo.pontos_" .. quem_joga() .. "|" .. placar.vitorias[1] .. "|" .. placar.vitorias[2] .. "|" .. placar.empates
end

local function avisa(texto)                                  -- o recado do lado; sem texto, ele some
  mudar_na_tela("aviso", "texto", texto or "", "placar")
  mudar_na_tela("recado", "visivel", texto ~= nil, "placar")
end

local function textos()
  local restam_de = {[1] = 0, [-1] = 0}
  for at = 1, 32 do
    local peca = jogo.board[at]
    if peca ~= 0 then restam_de[peca > 0 and 1 or -1] = restam_de[peca > 0 and 1 or -1] + 1 end
  end
  mudar_na_tela("vez", "texto", vez_da_maquina() and "@jogo.pensando|..." or "@jogo.vez_" .. quem_joga() .. "_" .. COR[jogo.turn], "placar")
  mudar_na_tela("pecas", "texto", "@jogo.pecas|" .. restam_de[1] .. "|" .. restam_de[-1], "placar")
  mudar_na_tela("pontos", "texto", pontos(), "pausa")                -- na mesa, seria texto a mais, e a caixa cobriria o tabuleiro em pé
  mudar_na_tela("desfazer", "ativo", posso_desfazer(), "placar")
end

local function confere()
  local posicao = {}
  for at = 1, 32 do posicao[ways.name(at)] = IMAGEM[jogo.board[at]] end
  tabuleiro.confere(posicao)
end

local function ultimo()
  local passo_dado = jogo.log[#jogo.log]
  tabuleiro.ultimo(passo_dado and ways.name(passo_dado.move.from), passo_dado and ways.name(passo_dado.move.to))
end

local function marca()                                       -- sem peça escolhida, as que podem jogar; com ela, para onde vai
  local lista, ja = {}, {}
  if escolha then
    lista[1] = {escolha.em, "arte/escolhida.png"}
    for _, volta in ipairs(escolha.voltas) do
      local casa = volta.paradas[escolha.parada + 1]
      if not ja[casa] then lista[#lista + 1] = {casa, "arte/destino.png", 50} end
      ja[casa] = true
    end
  elseif not vez_da_maquina() and not partida.acabou then
    for _, lance in ipairs(lances) do
      local casa = ways.name(lance.from)
      if not ja[casa] then lista[#lista + 1] = {casa, "arte/pode.png"} end
      ja[casa] = true
    end
  end
  tabuleiro.marca(lista)
end

-- ---- jogar ----
local function guarda()
  partida.jogo.lances = draughts.record(jogo)
  local motivo = salvar.guarda(partida)                      -- o aviso de que não guardou fica no lugar da conta das peças: a caixa não cresce para cima do tabuleiro
  mudar_na_tela("pecas", "visivel", not motivo, "placar")
  mudar_na_tela("detalhe", "visivel", not motivo, "fim")
end

local function acaba(calado)                                -- calado: ao virar o tabuleiro no fim, o som não toca de novo
  local quem, por_que = draughts.outcome(jogo)
  if not calado then tocar(quem == 0 and "som/voltar.wav" or contra_maquina() and pessoa(quem) == 2 and "som/derrota.wav" or "som/vitoria.wav") end
  fechar_tela("placar")
  abrir_tela("fim")
  local resultado = quem == 0 and "@fim.empate" or contra_maquina() and "@fim.maquina_" .. pessoa(quem) or "@fim.pessoa_" .. COR[quem]
  mudar_na_tela("resultado", "texto", resultado, "fim")
  mudar_na_tela("motivo", "texto", "@fim.motivo_" .. por_que .. (quem ~= 0 and "_" .. COR[-quem] or ""), "fim")
  mudar_na_tela("detalhe", "texto", pontos(), "fim")
end

local function convida()                                    -- a vez é da pessoa: se há o que tomar, diz
  avisa(lances.most > 1 and "@jogo.tome_mais|" .. lances.most or lances.most == 1 and "@jogo.tome" or nil)
end

local joga
local function para()                                       -- a máquina esquece o que pensava
  mesa.para()
  pensando = false
end

local function continua(calado)                                  -- depois que tudo parou: acabou, é a vez da máquina ou é a da pessoa
  escolha = nil
  tabuleiro.solta()
  confere()
  ultimo()
  lances = partida.acabou and {} or draughts.moves(jogo)
  textos()
  marca()
  if partida.acabou then
    acaba(calado)
  elseif vez_da_maquina() then
    pensando = true
    local entrada = {board = jogo.board, turn = jogo.turn, contas = machine.LEVELS[partida.escolhas.nivel], semente = jogo.machine_seed}
    mesa.pensa("maquina", entrada, function(resposta)
      pensando = false
      jogo.machine_seed = resposta.semente
      joga(resposta.lance)
    end)
  else
    convida()
  end
end

-- A peça vai de parada em parada, e a tomada se apaga quando se passa por ela: só sai do tabuleiro no fim do lance, como na regra.
local function anda(de, paradas)
  local antes
  for _, casa in ipairs(paradas) do
    local no_meio = ways.between(jogo.board, ways.number(de), ways.number(casa))
    antes = tabuleiro.leva(de, casa, 0.28, antes)
    for _, at in ipairs(no_meio) do
      local tomada = ways.name(at)
      if jogo.board[at] * jogo.turn < 0 then tabuleiro.desbota(tomada, antes) end
    end
    de = casa
  end
  tocar("som/peca.wav")
end

-- Aplica o lance depois de a peça já ter andado. `lance` é das regras.
local function conclui(lance)
  local antes = jogo.board[lance.from]
  local certo, motivo = draughts.play(jogo, lance)
  if not certo then error(motivo, 0) end
  local quem = draughts.outcome(jogo)
  if quem then
    local placar = partida.placar
    partida.acabou = true
    if quem == 0 then placar.empates = placar.empates + 1 else placar.vitorias[pessoa(quem)] = placar.vitorias[pessoa(quem)] + 1 end
  end
  guarda()
  mesa.depois(function()
    if lance.taken then
      tocar("som/captura.wav")
      for _, at in ipairs(lance.taken) do tabuleiro.tira(ways.name(at)) end
    end
    if jogo.board[lance.to] ~= antes then
      tocar("som/poder.wav")
      tabuleiro.coroa(ways.name(lance.to), IMAGEM[jogo.board[lance.to]])
    end
    mesa.depois(continua)
  end)
end

function joga(lance)                                         -- um lance inteiro de uma vez: o da máquina
  local paradas = {}
  for i, at in ipairs(lance.path or {lance.to}) do paradas[i] = ways.name(at) end
  tabuleiro.marca()
  anda(ways.name(lance.from), paradas)
  conclui(lance)
end

-- ---- escolher ----
local function voltas_de(casa)
  local lista, at = {}, ways.number(casa)
  for _, lance in ipairs(lances) do
    if lance.from == at then
      for _, caminho in ipairs(ways.all(jogo.board, lance)) do
        local paradas = {}
        for i, parada in ipairs(caminho) do paradas[i] = ways.name(parada) end
        lista[#lista + 1] = {lance = lance, paradas = paradas}
      end
    end
  end
  return lista
end

local function larga()                                       -- desiste da peça; no meio de uma tomada, ela volta para onde estava
  escolha = nil
  confere()
  marca()
end

local function pega(casa)
  local voltas = voltas_de(casa)
  if #voltas == 0 then return false end
  if escolha and escolha.parada > 0 then larga() end
  escolha = {de = casa, em = casa, parada = 0, voltas = voltas}
  marca()
  avisa(lances.most > 1 and "@jogo.siga|" .. lances.most or nil)
  return true
end

local function explica(de, para)                             -- o lance que a pessoa tentou e não vale
  tocar("som/erro.wav")
  if escolha and escolha.parada > 0 then avisa("@jogo.escolha") return end  -- no meio da tomada só falta dizer por onde
  local para_onde = para and ways.number(para)
  if para and not para_onde then avisa("@jogo.porque_far") return end  -- casa clara
  local motivo, quantas = ways.why(jogo.board, jogo.turn, lances, ways.number(de), para_onde)
  avisa("@jogo.porque_" .. motivo .. "|" .. quantas)
end

-- A peça escolhida vai para esta casa, a próxima parada ou uma mais adiante. Enquanto só há um caminho, ela segue; havendo mais, a pessoa escolhe.
-- Devolve se foi, e, se a casa serve mas há mais de um caminho até ela, "qual".
local function vai(casa)
  local seguem, ate = {}, escolha.parada + 1
  for _, volta in ipairs(escolha.voltas) do
    if volta.paradas[ate] == casa then seguem[#seguem + 1] = volta end
  end
  if #seguem == 0 then
    for _, volta in ipairs(escolha.voltas) do
      local passa = false
      for i = ate + 1, #volta.paradas do passa = passa or volta.paradas[i] == casa end
      if passa then seguem[#seguem + 1] = volta end
    end
    if #seguem == 0 then return false end
    if #seguem > 1 then
      tocar("som/erro.wav")
      avisa("@jogo.escolha")
      return "qual"
    end
  end
  local passos = {}
  repeat                                                     -- até acabar, ou até os caminhos se separarem
    local proxima, so_uma = seguem[1].paradas[ate], true
    for _, volta in ipairs(seguem) do so_uma = so_uma and volta.paradas[ate] == proxima end
    if not so_uma then break end
    passos[#passos + 1], ate = proxima, ate + 1
  until ate > #seguem[1].paradas
  tabuleiro.marca()
  anda(escolha.em, passos)
  escolha.em, escolha.parada, escolha.voltas = passos[#passos], ate - 1, seguem
  if escolha.parada == #seguem[1].paradas then
    conclui(seguem[1].lance)
  else
    mesa.depois(function() marca() avisa("@jogo.escolha") end)
  end
  return true
end

local function minha(casa)
  local at = ways.number(casa)
  return at and jogo.board[at] * jogo.turn > 0
end

local function toca(casa)
  if escolha and casa == escolha.em then
    if escolha.parada == 0 then larga() end                  -- tocar de novo na escolhida a solta
  elseif escolha and vai(casa) then
    return
  elseif minha(casa) and not (escolha and escolha.parada > 0) then
    if not pega(casa) then explica(casa) end
  elseif escolha then
    explica(escolha.em, casa)
  else
    tocar("som/erro.wav")
    avisa("@jogo.escolha_uma")
  end
end

local function escuta(fez, casa)
  if fez == "toca" then
    toca(casa)
  elseif fez == "pega" then                                  -- começou a arrastar
    if minha(casa) and not (escolha and escolha.em == casa) and not pega(casa) then explica(casa) end
  elseif not escolha then                                    -- a peça do dedo já não é a escolhida
    confere()
  elseif fez == "larga" or fez == "desiste" then
    if fez == "larga" and casa and casa ~= escolha.em then
      local foi = vai(casa)
      if foi == true then return end
      if not foi then explica(escolha.em, casa) end
    end
    tabuleiro.devolve(escolha.em)
  end
end

local function arrasta(casa) return not vez_da_maquina() and (escolha and escolha.em == casa or minha(casa) and not (escolha and escolha.parada > 0) and #voltas_de(casa) > 0) end

local function desfaz()
  if mesa.ocupada() and not pensando then return end
  tabuleiro.solta()                                          -- o dedo que já está na tela não escolhe entre os lances de antes
  if escolha then                                            -- primeiro, solta a peça escolhida, também a que está no dedo
    larga()
    convida()
    return
  end
  if not posso_desfazer() then return end
  para()                                                     -- a resposta que a máquina preparava não vale mais
  tabuleiro.marca()
  repeat                                                     -- contra a máquina, o lance dela e o seu
    local feito = jogo.log[#jogo.log]
    draughts.undo(jogo)
    tabuleiro.leva(ways.name(feito.move.to), ways.name(feito.move.from), 0.25)
    for i, at in ipairs(feito.move.taken or {}) do tabuleiro.volta(ways.name(at), IMAGEM[feito.out[i]]) end
  until not vez_da_maquina()
  guarda()
  tocar("som/voltar.wav")
  mesa.depois(continua)
end

function maquina(entrada)                                    -- roda ao lado do jogo: só recebe e devolve valores
  local lance, semente = machine.choose(entrada, entrada.contas, entrada.semente)
  return {lance = lance, semente = semente}
end

local function vira()
  para()
  partida.jogo.virado = not partida.jogo.virado
  guarda()
  tabuleiro.abre(mesa, partida.jogo.virado)
  continua(true)
end

-- ---- o que o jogador avisa ----
local function abriu()                                       -- a partida está inteira na memória
  guarda()
  tabuleiro.abre(mesa, partida.jogo.virado)
  continua()
  mesa.foco(ways.name(lances[1] and lances[1].from or 1))
end

function comeco()
  partida = recuperar()
  local placar = partida.placar or {vitorias = {0, 0}, empates = 0, brancas = 3 - partida.escolhas.comeca}
  partida.placar = placar
  tabuleiro.abre(mesa, false)
  abrir_tela("placar")
  if partida.jogo then
    tabuleiro.abre(mesa, partida.jogo.virado)
    lendo = draughts.replaying(partida.jogo.lances)
    return
  end
  placar.brancas = 3 - placar.brancas                        -- na primeira, quem se escolheu; dali em diante, um de cada vez
  partida.jogo = {brancas = placar.brancas, virado = placar.brancas == 2}
  jogo = draughts.new(nil, sortear(0, 1000000000000000))
  abriu()
end

function passo(segundos)
  if lendo then                                              -- a partida comprida não cabe numa chamada só
    local pronta, motivo = lendo(draughts.SLICE)
    if pronta == false then error(motivo, 0) end
    if pronta then jogo, lendo = pronta, nil abriu() end
    return
  end
  local fez, casa = tabuleiro.passo(segundos, arrasta)
  if pendente and (pensando or not mesa.ocupada()) then
    local fazer = pendente
    pendente = nil
    fazer()
    return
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

function acionou(nome)
  if nome == "desfazer" and jogo then
    desfaz()
  elseif nome == "virar" then
    tocar("som/clique.wav")
    fechar_tela("pausa")
    fechar_tela("fim")                                       -- se estava embaixo, volta com o tabuleiro virado
    pendente = vira
  end
end
