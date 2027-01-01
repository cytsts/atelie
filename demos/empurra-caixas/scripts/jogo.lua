-- SPDX-License-Identifier: MIT
-- A tela do Empurra-caixas: a grade das fases e a fase que se joga, na mesma cena. As regras estão em regras/, e a mesa, em comum/mesa.lua.
-- Na grade, os cartões são lugares da mesa. Na fase não há lugar para escolher: as setas andam, e o toque num lugar do chão leva a pessoa até lá.
local mesa = incluir("comum/mesa.lua")
local rules, levels, path = incluir("regras/rules.lua"), incluir("regras/levels.lua"), incluir("regras/path.lua")

local AREA, MAIOR = 630, 96                                  -- a fase inteira cabe neste quadrado, e uma casa não passa disto
local COLUNAS, CARTAO = 5, 126                               -- os cartões das fases, e a distância entre eles
local ANDA, CAMINHA, ESPERA = 0.13, 0.08, 0.22               -- segundos: um passo, um passo do caminho tocado, e até a tecla segurada repetir
local TOQUE = 20                                             -- pontos: o dedo que andou mais que isto não tocou, arrastou
local LADOS = {{"esquerda", "left"}, {"direita", "right"}, {"cima", "up"}, {"baixo", "down"}}
local PESSOA = {left = "lado", right = "lado", up = "cima", down = "baixo"}

local partida                                                -- {jogo = {fase, partida}, acabou, sempre = {melhores}}: o que se guarda, como diz comum/menu.lua
local melhores                                               -- de cada fase, o menor número de passos; 0 é a que ainda não se fez
local fase, level, game                                      -- o número da fase aberta, o desenho dela e a partida; na grade, não há fase
local postas = {}                                            -- as peças da cena, para tirar ao trocar
local pessoa, caixas, alvo
local lado_da_casa = MAIOR
local pedido, caminho                                        -- o que se pediu com as peças ainda andando, e os passos até o lugar tocado
local encostou_em, ultimo = nil, nil                         -- o toque
local segurada, desde = nil, 0                               -- a tecla que continua apertada, e há quanto tempo
local pe = 1                                                 -- os dois sons de passo se alternam

-- ---- pôr na cena ----
local function imagem(arquivo, em, lado, ordem, pai)
  local nova = criar{nome = "Peça", em = em, pai = pai}
  mudar(nova, "imagem.arquivo", "arte/" .. arquivo .. ".png")
  mudar(nova, "imagem.lisa", true)
  mudar(nova, "imagem.ordem", ordem)
  if lado then mudar(nova, "imagem.tamanho", {lado, lado}) end
  postas[#postas + 1] = nova
  return nova
end

local function limpa()
  for _, peca in ipairs(postas) do apagar(peca) end
  postas, caixas, pessoa, alvo = {}, {}, nil, nil
end

-- Um número, com o meio em x, e cada algarismo com `altura`.
local function numero(valor, x, y, altura, ordem)
  local texto = tostring(valor)
  local largura = altura * 44 / 64
  for i = 1, #texto do
    local um = imagem("algarismos", {x + (i - (#texto + 1) / 2) * largura, y}, nil, ordem)
    mudar(um, "imagem.pedaco", {tonumber(texto:sub(i, i)) * 44, 0, 44, 64})
    mudar(um, "imagem.tamanho", {largura, altura})
  end
  return #texto * largura
end

local function guarda()
  partida.jogo = fase and {fase = fase, partida = game} or partida.jogo
  partida.sempre = {melhores = melhores}
  local motivo = guardar(partida)
  if motivo then dizer("não guardou: " .. motivo) end
end

local function na_pausa(aparece)                             -- estes dois só servem com uma fase aberta
  for _, nome in ipairs({"recomecar", "escolher"}) do mudar_na_tela(nome, "visivel", aparece, "pausa") end
end

-- ---- a grade das fases ----
local function abre_grade()
  limpa()
  fase, pedido, caminho = nil, nil, nil
  for _, tela in ipairs({"placar", "fim"}) do fechar_tela(tela) end
  abrir_tela("fases")
  na_pausa(false)
  local feitas, primeira, lugares = 0, nil, {}
  for n = 1, levels.COUNT do
    local linhas = (levels.COUNT + COLUNAS - 1) // COLUNAS
    local x, y = ((n - 1) % COLUNAS - (COLUNAS - 1) / 2) * CARTAO, ((n - 1) // COLUNAS - (linhas - 1) / 2) * CARTAO
    local feita = melhores[n] > 0
    imagem(feita and "cartao-feito" or "cartao", {x, y}, nil, 1)
    numero(n, x, y - (feita and 16 or 4), feita and 52 or 60, 2)
    if feita then
      feitas = feitas + 1
      imagem("feita", {x + 42, y - 42}, nil, 2)
      local largura = numero(melhores[n], x + 12, y + 34, 26, 2)
      imagem("passos", {x - largura / 2 - 6, y + 34}, 26, 2)
    end
    primeira = primeira or not feita and n
    lugares[n] = {nome = "fase-" .. n, x = x, y = y, largura = 118, altura = 118}
  end
  mesa.lugares(lugares)
  mesa.foco("fase-" .. (not partida.acabou and partida.jogo and partida.jogo.fase or primeira or 1))
  mudar_na_tela("feitas", "texto", "@fases.feitas|" .. feitas .. "|" .. levels.COUNT, "fases")
end

-- ---- a fase ----
local function lugar_da(casa)
  return {((casa - 1) % level.width - (level.width - 1) / 2) * lado_da_casa, ((casa - 1) // level.width - (level.height - 1) / 2) * lado_da_casa}
end

local function veste()                                       -- cada caixa com a cara de onde está: fora do lugar, no lugar ou presa num canto
  local presas = {}
  for _, caixa in ipairs(rules.stuck(level, game)) do presas[caixa] = true end
  for i, casa in ipairs(game.boxes) do
    mudar(caixas[i], "imagem.arquivo", level.goals[casa] and "arte/caixa-no-lugar.png" or presas[i] and "arte/caixa-presa.png" or "arte/caixa.png")
  end
  mudar_na_tela("presa", "visivel", next(presas) ~= nil, "placar")
end

local function olha(direcao)
  mudar(pessoa, "imagem.arquivo", "arte/pessoa-" .. PESSOA[direcao] .. ".png")
  mudar(pessoa, "imagem.espelhada", direcao == "left")
end

local function textos()
  mudar_na_tela("passos", "texto", "@jogo.passos|" .. rules.steps(game), "placar")
  mudar_na_tela("desfazer", "ativo", rules.steps(game) > 0, "placar")
  mudar_na_tela("recomecar", "ativo", rules.steps(game) > 0, "placar")
end

local function monta()                                       -- a fase na cena, como está na partida
  limpa()
  lado_da_casa = math.min(MAIOR, AREA // level.width, AREA // level.height)
  for casa = 1, level.width * level.height do
    local onde = lugar_da(casa)
    if level.walls[casa] then
      imagem("parede", onde, lado_da_casa + 2, 0)            -- dois pontos a mais: as vizinhas se cobrem, sem fresta
    elseif level.inside[casa] then
      imagem("chao", onde, lado_da_casa + 2, 0)
      if level.goals[casa] then imagem("lugar", onde, lado_da_casa, 1) end
    end
  end
  alvo = imagem("alvo", {0, 0}, lado_da_casa, 2)
  mudar(alvo, "imagem.visivel", false)
  for i, casa in ipairs(game.boxes) do caixas[i] = imagem("caixa", lugar_da(casa), lado_da_casa, 3) end
  pessoa = imagem("pessoa-baixo", lugar_da(game.player), lado_da_casa, 4)
end

local function abre_fase(n, guardada)
  local nova, motivo = levels.open(n)
  if not nova then error(motivo, 0) end
  fase, level, pedido, caminho = n, nova, nil, nil
  game = guardada and rules.restore(level, guardada) or rules.new_game(level)  -- a estragada, ou de uma fase que mudou, recomeça
  partida.acabou = rules.is_solved(level, game)
  guarda()
  mesa.lugares({})
  for _, tela in ipairs({"fases", "fim"}) do fechar_tela(tela) end
  abrir_tela("placar")
  na_pausa(true)
  mudar_na_tela("fase", "texto", "@jogo.fase|" .. n, "placar")
  mudar_na_tela("nome", "texto", "@fases.nome_" .. n, "placar")
  mudar_na_tela("melhor", "visivel", melhores[n] > 0, "placar")
  mudar_na_tela("melhor", "texto", "@jogo.melhor|" .. melhores[n], "placar")
  mudar_na_tela("dica", "visivel", n == 1 and melhores[1] == 0, "placar")
  monta()
  veste()
  textos()
end

local function mostra_fim(antes)
  local passos = rules.steps(game)
  fechar_tela("placar")
  abrir_tela("fim")
  mudar_na_tela("detalhe", "texto", (antes == 0 and "@fim.primeira|" or passos < antes and "@fim.recorde|" or "@fim.passos|") .. passos .. "|" .. antes, "fim")
  mudar_na_tela("seguinte", "visivel", fase < levels.COUNT, "fim")
  mudar_na_tela("tela", "comeca", fase < levels.COUNT and "seguinte" or "escolher", "fim")
end

local function acaba()                                       -- as caixas pulam, e só então vem a tela: ela para o jogo
  local antes = melhores[fase]
  local passos = rules.steps(game)
  melhores[fase] = antes == 0 and passos or math.min(antes, passos)
  partida.acabou = true
  guarda()
  tocar("som/vitoria.wav")
  for _, caixa in ipairs(caixas) do
    mudar(caixa, "lugar.escala", {0.75, 0.75})
    mesa.anda(crescer, {peca = caixa, escala = 1, segundos = 0.5, curva = "mola"})
  end
  pedido, caminho = nil, nil
  mesa.depois(function() mostra_fim(antes) end)
end

local function anda(direcao, segundos)                       -- devolve se andou
  olha(direcao)
  local depois, movimento = rules.move(level, game, direcao)
  if not depois then return false end
  game = depois
  if not movimento.solved then guarda() end                  -- a que acaba é guardada com o recorde
  mesa.anda(deslizar, {peca = pessoa, em = lugar_da(movimento.to), segundos = segundos, curva = "reta"})
  local caixa = movimento.box
  if caixa then
    mesa.anda(deslizar, {peca = caixas[caixa.index], em = lugar_da(caixa.to), segundos = segundos, curva = "reta"})
    tocar{arquivo = "som/empurrar.wav", volume = 0.7}
  else
    pe = 3 - pe
    tocar{arquivo = "som/passo-" .. pe .. ".wav", volume = 0.5}
  end
  textos()
  mesa.depois(function()
    if caixa then
      veste()
      if movimento.solved then acaba() return end
      if level.goals[caixa.to] then tocar("som/acerto.wav") elseif caixa.stuck then tocar("som/aviso.wav") end
    end
  end)
  return true
end

local function desfaz()
  local depois, movimento = rules.undo(level, game)
  if not depois then return end
  game = depois
  guarda()
  tocar{arquivo = "som/voltar.wav", volume = 0.6}
  mesa.anda(deslizar, {peca = pessoa, em = lugar_da(movimento.to), segundos = CAMINHA, curva = "reta"})
  if movimento.box then mesa.anda(deslizar, {peca = caixas[movimento.box.index], em = lugar_da(movimento.box.to), segundos = CAMINHA, curva = "reta"}) end
  textos()
  veste()
end

local function pede(funcao, ...)                             -- quem joga depressa não espera: o que anda chega já, e o pedido vem em seguida
  local valores = {...}
  if mesa.ocupada() then apressar_movimento() end
  caminho = nil
  pedido = function() funcao(table.unpack(valores)) end
end

-- ---- ouvir ----
local function tocada()                                      -- a casa do desenho em que se tocou, ao soltar
  local ponto = dedo()
  if ponto then
    encostou_em, ultimo = encostou_em or ponto, ponto
    return
  end
  local comeco, fim = encostou_em, ultimo
  encostou_em = nil
  if not comeco or not soltou() or math.abs(fim[1] - comeco[1]) + math.abs(fim[2] - comeco[2]) > TOQUE then return end
  local x, y = math.floor(fim[1] / lado_da_casa + level.width / 2), math.floor(fim[2] / lado_da_casa + level.height / 2)
  if x >= 0 and x < level.width and y >= 0 and y < level.height then return y * level.width + x + 1 end
end

local function vai(casa)                                     -- no chão livre, anda até lá; na caixa encostada na pessoa, empurra
  for _, lado in ipairs({{"left", -1}, {"right", 1}, {"up", -level.width}, {"down", level.width}}) do
    if casa == game.player + lado[2] then anda(lado[1], ANDA) return end
  end
  caminho = path(level, game, casa)
  if caminho and #caminho > 0 then
    mover(alvo, lugar_da(casa))
  else
    caminho = nil
    tocar{arquivo = "som/erro.wav", volume = 0.5}
  end
end

local function teclas(segundos)                              -- a batida vale já; segurada, repete
  local agora
  for _, lado in ipairs(LADOS) do
    if apertou(lado[1]) then pede(anda, lado[2], ANDA) end
    if acao(lado[1]) > 0.5 then agora = lado[2] end
  end
  if apertou("voltar") then pede(desfaz) end
  if acao("voltar") > 0.5 then agora = "voltar" end
  desde = agora == segurada and desde + segundos or 0
  segurada = agora
end

local function joga(segundos)
  local casa = tocada()
  if casa then pede(vai, casa) else teclas(segundos) end
  if mesa.ocupada() then return end
  if pedido then
    local agora = pedido
    pedido = nil
    agora()
  elseif caminho then
    local direcao = table.remove(caminho, 1)
    if #caminho == 0 then caminho = nil end
    anda(direcao, CAMINHA)
  elseif segurada and desde >= ESPERA then
    if segurada == "voltar" then desfaz() else anda(segurada, ANDA) end
  end
  if fase then mudar(alvo, "imagem.visivel", caminho ~= nil) end
end

-- ---- o que o jogador avisa ----
function comeco()
  partida = recuperar() or {}
  melhores = partida.sempre and partida.sempre.melhores or {}
  for n = #melhores + 1, levels.COUNT do melhores[n] = 0 end
  local antes = partida.jogo
  if antes and not partida.acabou and levels.open(antes.fase) then abre_fase(antes.fase, antes.partida) else abre_grade() end
end

function passo(segundos)
  local escolhido = mesa.passo(segundos)
  if fase then
    joga(segundos)
  elseif escolhido then
    tocar("som/clique.wav")
    local n, antes = tonumber(escolhido:match("%d+")), partida.jogo
    abre_fase(n, antes and antes.fase == n and not partida.acabou and antes.partida)  -- a que ficou no meio continua
  end
end

local BOTOES = {esquerda = "left", direita = "right", cima = "up", baixo = "down"}
local SONS = {recomecar = true, escolher = true, seguinte = true}

function acionou(nome, _, tela)
  if SONS[nome] then tocar("som/clique.wav") end
  if tela == "placar" and BOTOES[nome] then
    pede(anda, BOTOES[nome], ANDA)
  elseif nome == "desfazer" then
    pede(desfaz)
  elseif nome == "recomecar" or nome == "escolher" then      -- no placar, no fim ou na pausa, que pode estar por cima do fim
    for _, aberta in ipairs({"pausa", "fim"}) do fechar_tela(aberta) end
    if nome == "escolher" then pede(abre_grade) else pede(abre_fase, fase) end
  elseif nome == "seguinte" then
    abre_fase(fase + 1)
  end
end
