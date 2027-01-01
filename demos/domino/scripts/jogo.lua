-- SPDX-License-Identifier: MIT
-- A tela do dominó: põe as pedras na mesa, escuta a pessoa, chama a máquina e diz como a rodada acabou. As regras estão em regras/, o caminho das
-- pedras, em scripts/caminho.lua, e a mesa, em comum/mesa.lua.
--
-- Este arquivo conhece a partida inteira, e por isso cuida de duas coisas: a pedra dos outros só ganha número quando vai à mesa ou quando a rodada
-- acaba, e a máquina recebe rules.view, e nunca o estado.
local mesa = incluir("comum/mesa.lua")
local caminho = incluir("scripts/caminho.lua")
local regras = incluir("regras/rules.lua")
local maquina_das_regras = incluir("regras/machine.lua")(regras)

local EU = 1
local NOMES = {"", "Ana", "Beto", "Caio"}                -- nomes próprios, iguais em todo idioma
local LETRAS = {false, "a", "b", "c"}
local CURTO, LONGO, BEIRA = 84, 168, 4                       -- a pedra da mão, em pontos, e a beira da imagem: como em arte/pintar.py
local MAO_Y, MESA_Y = 262, -48
local LUGARES = {false, {x = -230, y = -312}, {x = 8, y = -312}, {x = 246, y = -312}}  -- na ordem da vez, da esquerda para a direita

local partida                                                -- {jogo, acabou, escolhas}: o que se guarda, como diz comum/menu.lua
local jogo, esquerda                                         -- o estado das regras, e quantas pedras da mesa entraram pela esquerda
local escolhida                                              -- a pedra da mão que espera a ponta
local passes = {}                                            -- quem passou desde a sua última jogada, para o placar dizer: {quem, pontas}

local function em_dupla() return jogo.mode == "pairs" end
local function da_mao(numero) return numero // 10 >= numero % 10 and numero or numero % 10 * 10 + numero // 10 end  -- a mesma pedra, com o maior na frente
local function meu_lado(quem) return regras.side_of(jogo.mode, quem) == regras.side_of(jogo.mode, EU) end

-- ---- as peças ----
local feitas = {}                                            -- as pedras que já têm peça na cena
local function imagem(peca, arquivo, ordem)
  mudar(peca, "imagem.arquivo", "arte/" .. arquivo)
  mudar(peca, "imagem.lisa", true)
  mudar(peca, "imagem.ordem", ordem)
end

-- Veste a pedra com a folha grande, da mão, ou com a da mesa; `curto` é o lado curto com que ela aparece.
local function veste(peca, pedra, curto, grande)
  local u = grande and 1 or 0.6
  local largura, altura = math.floor((LONGO + 2 * BEIRA) * u + 0.5), math.floor((CURTO + 2 * BEIRA) * u + 0.5)
  imagem(peca, grande and "pedras.png" or "pedras-da-mesa.png", grande and 60 or 20)
  mudar(peca, "imagem.pedaco", {pedra % 10 * largura, pedra // 10 * altura, largura, altura})
  mudar(peca, "imagem.tamanho", {(LONGO + 2 * BEIRA) * curto / CURTO, (CURTO + 2 * BEIRA) * curto / CURTO})
end

local function pedra_em(pedra, x, y, giro)
  local peca = "pedra-" .. pedra
  if not feitas[pedra] then
    feitas[pedra] = true
    criar{nome = "Pedra", numero = peca}
    mover(peca, {x, y})
    girar(peca, giro)
  end
  return peca
end

local function vai(peca, x, y, giro, segundos)
  if not segundos then mover(peca, {x, y}) girar(peca, giro) return end
  local antes, virada = ler(peca, "lugar.em"), ler(peca, "lugar.giro") or 0
  if math.abs(antes[1] - x) + math.abs(antes[2] - y) > 0.01 then mesa.anda(deslizar, {peca = peca, em = {x, y}, segundos = segundos}) end
  if math.abs(virada - giro) > 0.01 then mesa.anda(rodar, {peca = peca, giro = giro, segundos = segundos}) end
end

-- ---- mostrar ----
local function jogaveis()                                    -- as da sua mão que servem agora: pedra -> lista das pontas
  local serve = {}
  if jogo.phase == "playing" and jogo.turn == EU then
    for _, lance in ipairs(regras.moves(jogo.hands[EU], jogo.line, jogo.round)) do
      if lance.tile then
        serve[lance.tile] = serve[lance.tile] or {}
        table.insert(serve[lance.tile], lance.side)
      end
    end
  end
  return serve
end

local function da_rodada() return jogo.phase ~= "playing" end
-- Na vez de jogar, a mão fica no meio. No fim da rodada vai para a esquerda, e encolhe se for grande: a conta abre à direita, em pé por cima da faixa da mão.
local function x_da_mao(i, quantas)
  if da_rodada() then return -352 + (i - 0.5) * math.min(92, 280 / quantas) end
  return (i - (quantas + 1) / 2) * 96
end
local function y_da_mao(serve) return MAO_Y - (serve and 12 or 0) end  -- a que serve fica um pouco mais alta

-- Do estado, onde está cada pedra. Com `segundos`, anda até lá.
local function arruma(segundos)
  local lugares, curto = caminho.lugares(jogo.line, esquerda)
  for i, numero in ipairs(jogo.line) do
    local pedra, um = da_mao(numero), lugares[i]
    local giro = pedra == numero and um.giro or um.giro + 180  -- na mesa ela pode estar virada
    local peca = pedra_em(pedra, um.x, um.y + MESA_Y, giro)
    veste(peca, pedra, curto)
    mudar(peca, "imagem.cor", {1, 1, 1})
    vai(peca, um.x, um.y + MESA_Y, giro, segundos)
  end
  local mao, serve = jogo.hands[EU], jogaveis()
  local minha_vez = jogo.phase == "playing" and jogo.turn == EU
  for i, pedra in ipairs(mao) do
    local x, y = x_da_mao(i, #mao), y_da_mao(serve[pedra]) - (pedra == escolhida and 14 or 0)
    local peca = pedra_em(pedra, x, y, 90)
    veste(peca, pedra, da_rodada() and math.min(CURTO, 280 / #mao - 6) or CURTO, true)
    mudar(peca, "imagem.cor", minha_vez and not serve[pedra] and {0.5, 0.56, 0.54} or {1, 1, 1})
    vai(peca, x, y, 90, segundos)
  end
  for quem = 2, regras.PLAYERS do                            -- dos outros, só o verso, e quantas são; no fim da rodada, abertas
    local aqui, sobram = LUGARES[quem], #jogo.hands[quem]
    local aberta = da_rodada()
    local salto = aberta and math.min(33, 160 / math.max(1, sobram - 1)) or 23
    for i = 1, regras.HAND do
      local peca = "verso-" .. quem .. "-" .. i
      mudar(peca, "imagem.visivel", i <= sobram)
      if i <= sobram then
        mover(peca, {aqui.x - 54 + (i - 1) * salto, aqui.y})
        if aberta then veste(peca, jogo.hands[quem][i], 31) end
      end
    end
  end
  mudar("vez", "imagem.visivel", jogo.phase == "playing" and jogo.turn ~= EU)
  if jogo.turn ~= EU then mover("vez", {LUGARES[jogo.turn].x - 90, LUGARES[jogo.turn].y}) end
end

local function nome(quem) return quem == EU and texto("jogo.voce") or NOMES[quem] end
local function nome_do_lado(lado)
  if not em_dupla() then return nome(lado) end
  return texto("jogo.dupla", nome(lado), nome(lado + 2))
end
local function pontos()                                      -- "Você e Beto 2", e embaixo "Ana e Caio 1"; cada um por si, dois em cada linha
  local partes = {}
  for lado, quanto in ipairs(jogo.score) do partes[lado] = nome_do_lado(lado) .. " " .. quanto end
  return em_dupla() and table.concat(partes, "\n") or partes[1] .. ", " .. partes[2] .. "\n" .. partes[3] .. ", " .. partes[4]
end
local function numeros(lista)                                -- "3", ou "3 nem 5"
  return #lista == 1 and tostring(lista[1]) or texto("jogo.nem", lista[1], lista[2])
end
local function pontas()
  local um, dois = regras.ends(jogo.line)
  return um == dois and {um} or {um, dois}
end

local function textos()
  local vez = "@jogo.vez|" .. NOMES[jogo.turn]
  if jogo.turn == EU then
    vez = escolhida and "@jogo.escolha" or not next(jogaveis()) and "@jogo.nada_serve" or "@jogo.sua_vez"
    if #jogo.line == 0 then vez = jogo.round == 1 and "@jogo.saia_seis" or "@jogo.saia" end
  end
  mudar_na_tela("vez", "texto", vez, "placar")
  local avisos = {}
  for i, um in ipairs(passes) do avisos[i] = texto("jogo.passou", nome(um.quem), #um.pontas == 1 and um.pontas[1] or texto("jogo.e", um.pontas[1], um.pontas[2])) end
  mudar_na_tela("aviso", "visivel", #avisos > 0, "placar")
  mudar_na_tela("aviso", "texto", table.concat(avisos, "\n"), "placar")
  mudar_na_tela("pontos", "texto", pontos(), "placar")
  mudar_na_tela("meta", "texto", "@jogo.meta|" .. jogo.round .. "|" .. jogo.target, "placar")
end

-- As pedras da mão e, com uma escolhida, as duas pontas da mesa.
local function lugares()
  local lista, mao, serve = {}, jogo.hands[EU], jogaveis()
  for i, pedra in ipairs(mao) do
    if next(serve) then lista[#lista + 1] = {nome = "mao-" .. pedra, x = x_da_mao(i, #mao), y = y_da_mao(serve[pedra]), largura = CURTO + 8, altura = LONGO + 8} end
  end
  if escolhida then
    for _, lado in ipairs({"left", "right"}) do              -- onde a pedra ficaria, se entrasse por ali
      local depois = table.move(jogo.line, 1, #jogo.line, lado == "left" and 2 or 1, {})
      depois[lado == "left" and 1 or #depois + 1] = escolhida
      local onde = caminho.lugares(depois, esquerda + (lado == "left" and 1 or 0))
      local um = onde[lado == "left" and 1 or #onde]
      lista[#lista + 1] = {nome = "ponta-" .. lado, x = um.x, y = um.y + MESA_Y, largura = 84, altura = 84}
    end
  end
  mesa.lugares(lista)
  mesa.marca(escolhida and {"ponta-left", "ponta-right"} or nil, "arte/ponta.png")
  if escolhida then
    mesa.foco("ponta-right")
  elseif next(serve) and not serve[tonumber((mesa.foco() or ""):match("^mao%-(%d+)$"))] then
    for _, pedra in ipairs(mao) do
      if serve[pedra] then mesa.foco("mao-" .. pedra) break end
    end
  end
end

-- ---- jogar ----
local function guarda()
  partida.jogo = {estado = jogo, esquerda = esquerda, passes = passes}
  local motivo = guardar(partida)
  if motivo then dizer("não guardou: " .. motivo) end
end

-- A rodada em palavras: que batida foi, de quem, e o que sobrou em cada mão.
local function conta_da_rodada(tela)
  local fim = jogo.result
  mudar_na_tela("rodada", "texto", fim.player and texto("rodada." .. fim.kind, nome(fim.player)) or texto("rodada.tie"), tela)
  local soma = {}
  if em_dupla() then
    for lado = 1, 2 do soma[lado] = nome_do_lado(lado) .. " " .. fim.pips[lado] + fim.pips[lado + 2] end
  else
    for quem = 1, regras.PLAYERS do soma[quem] = nome(quem) .. " " .. fim.pips[quem] end
  end
  mudar_na_tela("sobrou", "texto", texto("rodada.sobrou", table.concat(soma, ", ")), tela)
  if tela == "rodada" then mudar_na_tela("vale", "texto", fim.side and texto(fim.points == 1 and "rodada.vale_um" or "rodada.vale", nome_do_lado(fim.side), fim.points) or texto("rodada.nada"), tela) end
  mudar_na_tela("placar-da-rodada", "texto", texto("rodada.placar", (pontos():gsub("\n", ", "))), tela)
end

local function motivo_do_passe() mudar_na_tela("motivo", "texto", texto("passe.motivo", numeros(pontas())), "passe") end

local function acaba()
  fechar_tela("placar")
  if jogo.phase == "round_over" then
    tocar(jogo.result.side and (meu_lado(jogo.result.player) and "som/acerto.wav" or "som/erro.wav") or "som/aviso.wav")
    abrir_tela("rodada")
    conta_da_rodada("rodada")
  else
    local ganhei = jogo.winner == regras.side_of(jogo.mode, EU)
    tocar(ganhei and "som/vitoria.wav" or "som/derrota.wav")
    abrir_tela("fim")
    mudar_na_tela("resultado", "texto", ganhei and (em_dupla() and "@fim.ganhamos" or "@fim.ganhou") or texto("fim.perdeu", nome_do_lado(jogo.winner)), "fim")
    conta_da_rodada("fim")
  end
end

local function continua()                                    -- depois que tudo parou: acabou, é a vez da máquina ou é a da pessoa
  arruma()
  if jogo.phase ~= "playing" then mesa.lugares({}) acaba() return end
  textos()
  lugares()
  if jogo.turn ~= EU then
    mesa.pensa("maquina", {visao = regras.view(jogo, jogo.turn), nivel = partida.escolhas.nivel, semente = jogo.machine_seed}, joga_maquina)
  elseif regras.moves(jogo.hands[EU], jogo.line, jogo.round)[1].pass then
    abrir_tela("passe")
    motivo_do_passe()
  end
end

local function joga(lance)
  local quem = jogo.turn
  local antes = not lance.pass and quem ~= EU and ler("verso-" .. quem .. "-" .. #jogo.hands[quem], "lugar.em")
  if quem == EU then passes = {} end
  if lance.pass then passes[#passes + 1] = {quem = quem, pontas = pontas()} end
  assert(regras.play(jogo, lance))
  escolhida = nil
  if lance.side == "left" then esquerda = esquerda + 1 end
  partida.acabou = jogo.phase == "match_over"
  guarda()
  mesa.marca()
  if lance.pass then                                         -- bate na mesa: o balão aparece e some, com tempo de ler
    tocar("som/passo-2.wav")
    mover("passou", quem == EU and {0, MAO_Y - 130} or {LUGARES[quem].x - 62, LUGARES[quem].y + 46})
    mudar("passou", "imagem.opacidade", 1)
    mesa.anda(opacidade, {peca = "passou", quanto = 0, segundos = quem == EU and 0.5 or 1.3, curva = "comeco-suave"})
    textos()
  else
    tocar("som/pedra.wav")
    if antes then pedra_em(lance.tile, antes[1], antes[2], 90) end  -- só agora a pedra dele tem número
    arruma(0.3)
  end
  mesa.depois(continua)
end

function joga_maquina(resposta)
  jogo.machine_seed = resposta.semente
  joga(resposta.lance)
end

function maquina(entrada)                                    -- roda ao lado do jogo: só recebe e devolve valores
  local lance, semente = maquina_das_regras.decide(entrada.visao, entrada.nivel, entrada.semente)
  return {lance = lance, semente = semente}
end

local function escolhe(nome_do_lugar)
  local lado = nome_do_lugar:match("^ponta%-(%a+)$")
  if lado then joga({tile = escolhida, side = lado}) return end
  local pedra = tonumber(nome_do_lugar:match("%d+"))
  local serve = jogaveis()[pedra]
  if not serve then tocar("som/erro.wav") return end
  if #serve == 1 then joga({tile = pedra, side = serve[1]}) return end
  escolhida = pedra ~= escolhida and pedra or nil            -- de novo na mesma, desiste
  tocar("som/escolher.wav")
  arruma(0.12)
  textos()
  lugares()
end

-- ---- o que o jogador avisa ----
local function nova()
  local modo = partida.escolhas.modo == 1 and "pairs" or "single"
  return regras.new(modo, sortear(0, 1000000000000000), sortear(0, 1000000000000000))
end

function comeco()
  partida = recuperar()
  if partida.jogo then jogo, esquerda, passes = partida.jogo.estado, partida.jogo.esquerda, partida.jogo.passes end
  if not jogo then jogo, esquerda = nova(), 0 end
  for quem = 2, regras.PLAYERS do
    for i = 1, regras.HAND do
      local peca = "verso-" .. quem .. "-" .. i
      criar{nome = "Pedra virada", numero = peca}
      imagem(peca, "verso.png", 10 + i)
      mudar(peca, "imagem.tamanho", {52, 27})
      girar(peca, 90)
    end
    criar{nome = NOMES[quem], numero = "lugar-" .. quem, em = {LUGARES[quem].x - 90, LUGARES[quem].y}}
    imagem("lugar-" .. quem, "lugar-" .. LETRAS[quem] .. (meu_lado(quem) and "-nos" or "-eles") .. ".png", 10)
    mudar("lugar-" .. quem, "imagem.tamanho", {58, 58})
  end
  criar{nome = "Vez", numero = "vez"}
  imagem("vez", "vez.png", 9)
  mudar("vez", "imagem.tamanho", {72, 72})
  criar{nome = "Passou", numero = "passou"}
  imagem("passou", "passou.png", 90)
  mudar("passou", "imagem.opacidade", 0)
  guarda()
  arruma()
  if #jogo.line == 0 then                                    -- a rodada começa: as pedras saem do monte, no meio
    for i, pedra in ipairs(jogo.hands[EU]) do
      local para = ler("pedra-" .. pedra, "lugar.em")
      mover("pedra-" .. pedra, {0, MESA_Y})
      mesa.anda(deslizar, {peca = "pedra-" .. pedra, em = para, segundos = 0.25 + i * 0.05})
    end
    tocar("som/embaralhar.wav")
  end
  if jogo.phase == "playing" then abrir_tela("placar") textos() end
  mesa.depois(continua)
end

function passo(segundos)
  local escolhido = mesa.passo(segundos)
  if escolhido then
    escolhe(escolhido)
  elseif escolhida and not mesa.ocupada() and apertou("voltar") then
    escolhe("mao-" .. escolhida)
  end
end

function acionou(nome_do_botao, _, tela)
  if nome_do_botao == "passar" then
    fechar_tela("passe")
    joga({pass = true})
  elseif tela == "rodada" and nome_do_botao == "proxima" then
    tocar("som/clique.wav")
    assert(regras.next_round(jogo))
    esquerda, passes = 0, {}
    guarda()
    abrir("cenas/jogo.cena.toml")
  elseif nome_do_botao == "seguir" then                      -- na pausa, a pessoa pode ter trocado o idioma: o que este arquivo escreveu, escreve de novo
    if jogo.phase == "playing" then textos() else conta_da_rodada("rodada") end
    if #jogo.line > 0 then motivo_do_passe() end
  end
end
