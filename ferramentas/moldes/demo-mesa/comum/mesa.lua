-- SPDX-License-Identifier: MIT
-- A mesa: lugares que se escolhem por toque, mouse, setas e controle; peças que andam, e se apressam; e a vez da máquina, ao lado do jogo.
-- Igual em todas as demos de mesa: não mude aqui. scripts/jogo.lua a inclui, e chama `mesa.passo` a cada passo.
--
--   mesa.lugares{{nome = "casa-1", x = 0, y = 0, largura = 90, altura = 90}, ...}   onde se pode pôr o foco; x e y são o meio. Se dois se cobrem, o último fica por cima
--   mesa.passo(segundos)         o nome do lugar que a pessoa escolheu neste passo, ou nil
--   mesa.anda(deslizar, {peca = "xis-1", em = {0, 0}, segundos = 0.2})   qualquer movimento de peça; enquanto um anda, ninguém escolhe, e um toque o apressa
--                                com um terceiro valor, o nome de uma função global deste script, ela recebe a peça que chegou, e tem de chamar mesa_chegou()
--   mesa.depois(funcao)          chama quando tudo o que anda chegar
--   mesa.pensa("maquina", {jogo = jogo}, funcao)   a função global `maquina` deste script pensa ao lado, e `funcao` recebe o que ela devolveu
--   mesa.para()                  esquece o que a máquina está pensando: use ao desfazer
--   mesa.marca({"casa-3"}, "arte/marca.png")       mostra para onde se pode ir; sem nada, tira as marcas
--   mesa.ocupada()               há peça andando, ou a máquina pensando
--   mesa.foco(nome)              põe o foco nesse lugar; sem nome, diz onde ele está
local mesa = {}

local ESPERA = 0.4                                           -- segundos: a máquina não responde antes disto, para dar tempo de ver a jogada
local PRIMEIRA, SEGUINTES = 0.35, 0.12                       -- a seta segurada anda de novo depois destes segundos
local CALADO = 6                                             -- passos: o toque também chega como `pular`, e logo depois dele as teclas não contam
local LADOS = {{"esquerda", -1, 0}, {"direita", 1, 0}, {"cima", 0, -1}, {"baixo", 0, 1}}

local lugares, foco = {}, nil
local visivel = true                                         -- o foco aparece para quem usa teclas ou mouse; com o dedo, não
local andando, fila = 0, {}
local conta, resposta, desde = nil, nil, 0
local comecou, agora, encostado, calado = nil, nil, false, 0
local rato                                                   -- onde o mouse estava
local seta, falta = nil, 0
local marcas = {}

-- ---- os lugares ----
local function lugar(nome)
  for _, um in ipairs(lugares) do
    if um.nome == nome then return um end
  end
end

local function lugar_em(ponto)
  for i = #lugares, 1, -1 do
    local um = lugares[i]
    if math.abs(ponto[1] - um.x) <= um.largura / 2 and math.abs(ponto[2] - um.y) <= um.altura / 2 then return um.nome end
  end
end

function mesa.lugares(lista)
  lugares = lista
  if not lugar(foco) then foco = lista[1] and lista[1].nome end
end

function mesa.foco(nome)
  if nome and lugar(nome) then foco = nome end
  return foco
end

-- O vizinho de um lado: o mais perto naquela direção, e o mais alinhado.
local function vizinho(x, y)
  local aqui, melhor, menor = lugar(foco), nil, math.huge
  if not aqui then return lugares[1] and lugares[1].nome end
  for _, um in ipairs(lugares) do
    local dx, dy = um.x - aqui.x, um.y - aqui.y
    local frente, lado = dx * x + dy * y, math.abs(dx * y) + math.abs(dy * x)
    if frente > 0.5 and lado <= frente * 2 and frente + lado * 2 < menor then melhor, menor = um.nome, frente + lado * 2 end
  end
  return melhor or foco
end

-- ---- o que aparece ----
local cantos                                                 -- o foco são quatro cantos da mesma imagem
local function mostra_foco(aparece)
  if not cantos then
    cantos = {}
    for i, lado in ipairs({{-1, -1, 0}, {1, -1, 90}, {1, 1, 180}, {-1, 1, 270}}) do
      local peca = criar("Foco")
      mudar(peca, "imagem.arquivo", "arte/foco.png")
      mudar(peca, "imagem.lisa", true)
      mudar(peca, "imagem.ordem", 1000)
      girar(peca, lado[3])
      cantos[i] = {peca = peca, x = lado[1], y = lado[2]}
    end
  end
  local aqui = aparece and lugar(foco)
  for _, canto in ipairs(cantos) do
    mudar(canto.peca, "imagem.visivel", aqui and true or false)
    if aqui then mover(canto.peca, {aqui.x + canto.x * aqui.largura / 2, aqui.y + canto.y * aqui.altura / 2}) end
  end
end

function mesa.marca(nomes, imagem)
  for _, peca in ipairs(marcas) do apagar(peca) end
  marcas = {}
  for _, nome in ipairs(nomes or {}) do
    local um = lugar(nome)
    if um then
      local peca = criar{nome = "Marca", em = {um.x, um.y}}
      mudar(peca, "imagem.arquivo", imagem)
      mudar(peca, "imagem.lisa", true)
      mudar(peca, "imagem.ordem", 900)
      marcas[#marcas + 1] = peca
    end
  end
end

-- ---- o que anda ----
function mesa.anda(movimento, como, aviso)
  como.aviso = aviso or "mesa_chegou"
  andando = andando + 1
  return movimento(como)
end

function mesa_chegou()                                       -- o aviso de cada movimento
  andando = math.max(0, andando - 1)
end

function mesa.depois(funcao)
  fila[#fila + 1] = funcao
end

-- ---- a máquina ----
function mesa.pensa(funcao, entrada, joga)
  mesa.para()                                                -- uma conta por vez
  desde = 0
  conta = pensar(funcao, entrada, function(lance, erro)
    conta = nil
    if erro then error(erro, 0) end
    resposta = {lance = lance, joga = joga}
  end)
end

function mesa.para()
  if conta then cancelar(conta) end
  conta, resposta = nil, nil
end

function mesa.ocupada()
  return andando > 0 or #fila > 0 or conta ~= nil or resposta ~= nil
end

-- ---- cada passo ----
local function pelo_dedo()                                   -- o mouse apertado também é um dedo
  local ponto = dedo()
  if ponto then
    agora = lugar_em(ponto)
    if not encostado then comecou = agora end
    encostado, calado = true, CALADO
    if agora and not mesa.ocupada() then foco = agora end
  elseif encostado then
    encostado = false
    if soltou() then return true, agora == comecou and agora or nil end
  end
  return false
end

local function pelas_teclas(segundos)
  local qual
  for _, lado in ipairs(LADOS) do
    if acao(lado[1]) > 0.5 then qual = lado break end
  end
  falta = falta - segundos
  if not qual then
    seta = nil
  elseif qual ~= seta or falta <= 0 then
    falta = qual == seta and SEGUINTES or PRIMEIRA
    seta, visivel = qual, true
    foco = vizinho(qual[2], qual[3])
  end
  if apertou("pular") or apertou("agir") then
    visivel = true
    return true, foco
  end
  return false
end

function mesa.passo(segundos)
  desde = desde + segundos
  local bateu, escolhido = pelo_dedo()
  if encostado or bateu then
    visivel = cursor() ~= nil and rato ~= nil                -- o dedo não precisa do foco; o mouse, sim
  elseif calado > 0 then
    calado = calado - 1
  else
    bateu, escolhido = pelas_teclas(segundos)
  end
  local ponto = not encostado and cursor()
  if ponto then
    if rato and (ponto[1] ~= rato[1] or ponto[2] ~= rato[2]) then foco, visivel = lugar_em(ponto) or foco, true end
    rato = ponto
  end

  if mesa.ocupada() then
    if bateu then apressar_movimento() desde = ESPERA end    -- quem tem pressa vê o fim logo
    if andando == 0 then
      if #fila > 0 then
        local funcoes = fila
        fila = {}
        for _, funcao in ipairs(funcoes) do funcao() end
      elseif resposta and desde >= ESPERA then
        local pronta = resposta
        resposta = nil
        pronta.joga(pronta.lance)
      end
    end
    escolhido = nil
  end
  mostra_foco(visivel and not mesa.ocupada() and #lugares > 0)
  return escolhido
end

return mesa
