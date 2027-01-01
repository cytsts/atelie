-- SPDX-License-Identifier: MIT
-- As peças de uma mesa de cartas: cartas que andam e viram, textos na cena, botões e balões. Igual no truco e no pôquer: mudou num, copie para o outro.
-- A carta é uma peça da folha arte/baralho.png. Quem diz se ela mostra a face é scripts/jogo.lua, pelo que as regras dizem que a pessoa vê.
--
--   cartas.poe(peca, {x = 0, y = 0, giro = 90, escala = 0.5, face = "As", ordem = 3}, 0.3, espera)   leva até lá, e vira se a face muda; sem `face`, o verso
--   cartas.escreve("nome-1", "Ana: 20", {x = 0, y = 0, altura = 18, cor = COR, lado = "centro", largura = 150, ordem = 50})   o texto muda sozinho com o idioma
--   cartas.botao("pedir", "Truco!", x, y, cor)   desenha e devolve o lugar, para mesa.lugares
--   cartas.espera(0.8)           segura a mesa por esse tempo; um toque o encurta
local cartas = {}

local mesa = incluir("comum/mesa.lua")
local folhas = incluir("arte/letras.lua")

local LARGA, ALTA = 132, 184                                 -- uma carta na folha, como em arte/baralho.py
local VALOR = {["2"] = 0, ["3"] = 1, ["4"] = 2, ["5"] = 3, ["6"] = 4, ["7"] = 5, ["8"] = 6, ["9"] = 7, ["10"] = 8, J = 9, Q = 10, K = 11, A = 12}
local NAIPE = {p = 0, o = 1, c = 2, e = 3}
local VERSO = {0, 4 * ALTA, LARGA, ALTA}
cartas.larga, cartas.alta = LARGA, ALTA

-- ---- as peças ----
function cartas.imagem(nome, arquivo, x, y, ordem, cor)
  local nova = criar{nome = nome, em = {x, y}}
  mudar(nova, "imagem.arquivo", arquivo)
  mudar(nova, "imagem.lisa", true)
  mudar(nova, "imagem.ordem", ordem)
  if cor then mudar(nova, "imagem.cor", cor) end
  return nova
end

-- "As" e "AS" são o ás de espadas; "10c", o dez de copas.
local function pedaco(face)
  if not face then return VERSO end
  local valor, naipe = face:match("^(%w+)(%a)$")
  return {VALOR[valor] * LARGA, NAIPE[naipe:lower()] * ALTA, LARGA, ALTA}
end

function cartas.nova(onde)
  local como = {x = onde.x, y = onde.y, giro = onde.giro or 0, escala = onde.escala or 1, face = onde.face, ordem = onde.ordem or 1}
  como.peca = cartas.imagem("Carta", "arte/baralho.png", como.x, como.y, como.ordem)
  mudar(como.peca, "imagem.pedaco", pedaco(como.face))
  girar(como.peca, como.giro)
  escalar(como.peca, {como.escala, como.escala})
  return como
end

function cartas.poe(carta, onde, segundos, espera)
  local giro, escala, ordem = onde.giro or 0, onde.escala or 1, onde.ordem or 1
  local antes
  if espera and espera > 0 then                              -- parada no lugar, à espera da vez dela
    antes = mesa.anda(deslizar, {peca = carta.peca, em = {carta.x, carta.y}, segundos = espera})
  end
  if carta.ordem ~= ordem then mudar(carta.peca, "imagem.ordem", ordem) end
  if carta.x ~= onde.x or carta.y ~= onde.y then mesa.anda(deslizar, {peca = carta.peca, em = {onde.x, onde.y}, segundos = segundos, depois = antes}) end
  if carta.giro ~= giro then mesa.anda(rodar, {peca = carta.peca, giro = giro, segundos = segundos, depois = antes}) end
  if carta.escala ~= escala then mesa.anda(crescer, {peca = carta.peca, escala = escala, segundos = segundos, depois = antes}) end
  if carta.face ~= onde.face then mesa.anda(virar, {peca = carta.peca, pedaco = pedaco(onde.face), segundos = math.max(segundos, 0), depois = antes}) end
  carta.x, carta.y, carta.giro, carta.escala, carta.face, carta.ordem = onde.x, onde.y, giro, escala, onde.face, ordem
end

-- ---- os textos ----
local escritos = {}
local lingua

local function resolve(frase)
  if frase:sub(1, 1) ~= "@" then return frase end
  local partes = {}
  for parte in (frase:sub(2) .. "|"):gmatch("(.-)|") do partes[#partes + 1] = parte:sub(1, 1) == "@" and texto(parte:sub(2)) or parte end
  return texto(table.unpack(partes))
end

local function mede(frase, folha)
  local largura = 0
  for _, codigo in utf8.codes(frase) do
    local letra = folha.letras[utf8.char(codigo)]
    largura = largura + (letra and letra[3] or folha.espaco)
  end
  return largura
end

local function desenha(um)
  if um.pai then apagar(um.pai) end
  um.pai = nil
  local como, frase = um.como, resolve(um.frase)
  if frase == "" then return end
  local folha = folhas[como.altura > 20 and 2 or 1]
  local escala, largura = como.altura / folha.altura, mede(frase, folha)
  if como.largura and largura * escala > como.largura then escala = como.largura / largura end  -- o que não cabe encolhe
  local x = como.lado == "esquerda" and 0 or como.lado == "direita" and -largura * escala or -largura * escala / 2
  um.pai = criar{nome = "Texto", em = {como.x, como.y}}
  for _, codigo in utf8.codes(frase) do
    local letra = folha.letras[utf8.char(codigo)]
    if letra then
      local peca = criar{nome = "Letra", pai = um.pai, em = {x, -(folha.linha - folha.altura / 2) * escala}}  -- o meio da maiúscula fica em `y`
      mudar(peca, "imagem.arquivo", folha.arquivo)
      mudar(peca, "imagem.pedaco", {letra[1], letra[2], folha.celula[1], folha.celula[2]})
      mudar(peca, "imagem.tamanho", {folha.celula[1] * escala, folha.celula[2] * escala})
      mudar(peca, "imagem.apoio", {0, 0})
      mudar(peca, "imagem.lisa", true)
      mudar(peca, "imagem.ordem", como.ordem or 50)
      mudar(peca, "imagem.cor", como.cor or {1, 1, 1})
    end
    x = x + (letra and letra[3] or folha.espaco) * escala
  end
end

function cartas.escreve(nome, frase, como)
  local um = escritos[nome]
  if um then
    local igual = um.frase == frase
    for campo, valor in pairs(como) do igual = igual and um.como[campo] == valor end
    if igual then return end
  else
    um = {}
    escritos[nome] = um
  end
  um.frase, um.como = frase, como
  desenha(um)
end

function cartas.apaga(nome)
  local um = escritos[nome]
  if um and um.pai then apagar(um.pai) end
  escritos[nome] = nil
end

-- ---- botões, plaquinhas e balões ----
local fundos = {}

function cartas.fundo(nome, arquivo, x, y, ordem, cor)        -- uma imagem com nome: de novo com o mesmo nome, ela muda de lugar e de cor
  local antes = fundos[nome]
  if antes and antes.arquivo == arquivo then
    mover(antes.peca, {x, y})
    mudar(antes.peca, "imagem.cor", cor or cartas.branco)
    return antes.peca
  end
  if antes then apagar(antes.peca) end
  fundos[nome] = {arquivo = arquivo, peca = cartas.imagem("Fundo", arquivo, x, y, ordem, cor)}
  return fundos[nome].peca
end

function cartas.tira(nome)
  if fundos[nome] then apagar(fundos[nome].peca) end
  fundos[nome] = nil
  cartas.apaga(nome)
end

local LARGURAS = {["arte/botao.png"] = 176, ["arte/botao-curto.png"] = 80, ["arte/botao-largo.png"] = 344}
local botoes = {}
function cartas.botao(nome, frase, x, y, cor, arquivo)
  arquivo = arquivo or "arte/botao.png"
  local largura = LARGURAS[arquivo]
  cartas.fundo(nome, arquivo, x, y, 60, cor)
  cartas.escreve(nome, frase, {x = x, y = y - 3, altura = 20, largura = largura - 24, ordem = 61})
  botoes[#botoes + 1] = nome
  return {nome = nome, x = x, y = y, largura = largura, altura = 60}
end

function cartas.sem_botoes()
  for _, nome in ipairs(botoes) do cartas.tira(nome) end
  botoes = {}
end

function cartas.placa(nome, frase, x, y, cor, tinta)
  cartas.fundo(nome, "arte/placa.png", x, y, 7, cor)
  cartas.escreve(nome, frase, {x = x, y = y, altura = 16, largura = 150, ordem = 8, cor = tinta})
end

local baloes = {}
-- O bico aponta para quem fala: embaixo ou em cima, à esquerda ou à direita.
function cartas.fala(nome, frase, x, y, lado, altura)
  cartas.tira(nome)
  local peca = cartas.fundo(nome, "arte/balao.png", x, y, 80)
  escalar(peca, {lado == "direita" and -1 or 1, altura == "cima" and -1 or 1})
  cartas.escreve(nome, frase, {x = x, y = y + (altura == "cima" and 9 or -9), altura = 22, largura = 160, ordem = 81, cor = cartas.tinta})
  baloes[nome] = true
end

function cartas.cala()
  for nome in pairs(baloes) do cartas.tira(nome) end
  baloes = {}
end

-- ---- o tempo ----
local falta, esperando, passou = nil, 0, 0
function cartas.espera(segundos)
  falta, esperando, passou = math.max(falta or 0, segundos), esperando + 1, 0
  mesa.anda(function() end, {})
end

-- Chame a cada passo, no lugar de mesa.passo: conta a espera e troca os textos se o idioma mudou.
function cartas.passo(segundos)
  local agora = texto("jogo.lingua")
  if agora ~= lingua then
    for _, um in pairs(escritos) do if lingua then desenha(um) end end
    lingua = agora
  end
  if falta then
    falta, passou = falta - segundos, passou + segundos
    if falta <= 0 or passou > 0.15 and (apertou("pular") or apertou("agir") or soltou()) then  -- o toque que jogou a carta não conta
      falta = nil
      for _ = 1, esperando do mesa_chegou() end
      esperando = 0
    end
  end
  return mesa.passo(segundos)
end

cartas.branco, cartas.tinta = {1, 1, 1}, {0.16, 0.13, 0.2}
return cartas
