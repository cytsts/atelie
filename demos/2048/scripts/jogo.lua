-- SPDX-License-Identifier: MIT
-- A tela do 2048: ouve o gesto, as setas e o controle, faz as peças andarem, guarda e diz como acabou. As regras estão em regras/rules.lua.
-- Da mesa do molde, comum/mesa.lua, usa o que anda e o que espera. Não há lugar para escolher: desliza-se a mesa inteira.
local mesa = incluir("comum/mesa.lua")
local rules = incluir("regras/rules.lua")

local PASSO = 162                                            -- de uma casa à outra, como em arte/pintar.py
local GESTO, CURTO = 40, 16                                  -- pontos da cena: o dedo anda isto para valer já, ou isto, se soltou antes
local LADOS = {{"esquerda", "left"}, {"direita", "right"}, {"cima", "up"}, {"baixo", "down"}}
local ANDA, CRESCE = 0.11, 0.08                              -- segundos

local partida                                                -- {jogo, acabou, venceu, sempre = {recorde}}: o que se guarda, como diz comum/menu.lua; `venceu`, com a tela de quem ganhou à espera
local jogo                                                   -- o estado, das regras
local pecas = {}                                             -- a peça da cena que está em cada casa
local pedido                                                 -- o que a pessoa pediu enquanto as peças ainda andavam
local inicio, ultimo, gasto, calado = nil, nil, false, 0     -- o gesto: onde começou, onde está, se já valeu, e os passos sem ouvir tecla depois dele

-- ---- mostrar ----
local function lugar_da(casa) return {((casa - 1) % 4 - 1.5) * PASSO, ((casa - 1) // 4 - 1.5) * PASSO} end

local function imagem(arquivo, em, ordem)
  local nova = criar{nome = "Peça", em = em}
  mudar(nova, "imagem.arquivo", arquivo)
  mudar(nova, "imagem.lisa", true)
  mudar(nova, "imagem.ordem", ordem)
  return nova
end

local function peca(casa, valor) pecas[casa] = imagem("arte/peca-" .. valor .. ".png", lugar_da(casa), 2) end

local function cresce(casa, de)                              -- de um tamanho até o dela
  mudar(pecas[casa], "lugar.escala", {de, de})
  mesa.anda(crescer, {peca = pecas[casa], escala = 1, segundos = CRESCE})
end

local function textos()
  mudar_na_tela("pontos", "texto", tostring(jogo.score), "placar")
  mudar_na_tela("recorde", "texto", tostring(jogo.best), "placar")
  mudar_na_tela("desfazer", "ativo", #jogo.past > 0, "placar")
end

local function poe_mesa(antes)                               -- a mesa toda, do estado. Com a de antes, o que mudou cresce
  for casa = 1, 16 do
    if pecas[casa] then apagar(pecas[casa]) end
    pecas[casa] = nil
    if jogo.cells[casa] ~= 0 then
      peca(casa, jogo.cells[casa])
      if antes and antes[casa] ~= jogo.cells[casa] then cresce(casa, 0.7) end
    end
  end
end

-- ---- jogar ----
local function guarda()
  partida.jogo, partida.acabou, partida.sempre = jogo, rules.is_over(jogo), {recorde = jogo.best}
  local motivo = guardar(partida)
  if motivo then dizer("não guardou: " .. motivo) end
end

local function mostra_fim()                                  -- ganhou ou acabou. A tela para o jogo: só se abre com tudo parado
  if partida.venceu then
    pedido = nil
    tocar("som/vitoria.wav")
    abrir_tela("venceu")
    mudar_na_tela("detalhe", "texto", "@venceu.detalhe|" .. rules.GOAL, "venceu")
    return
  end
  if not partida.acabou then return end
  pedido = nil
  tocar("som/derrota.wav")
  fechar_tela("placar")
  abrir_tela("fim")
  mudar_na_tela("detalhe", "texto", "@fim.pontos|" .. jogo.score .. "|" .. jogo.best, "fim")
end

local function chegaram(movimento)                           -- as peças encostaram: as iguais viram uma, e nasce a nova
  for _, junta in ipairs(movimento.merges) do
    apagar(junta.some)
    mudar(pecas[junta.at], "imagem.arquivo", "arte/peca-" .. junta.value .. ".png")
    cresce(junta.at, 1.18)
  end
  peca(movimento.born.at, movimento.born.value)
  cresce(movimento.born.at, 0.3)
  if #movimento.merges > 0 then tocar{arquivo = "som/acerto.wav", volume = 0.5} end
  textos()
  mesa.depois(mostra_fim)
end

local function desliza(direcao)
  local depois, movimento = rules.slide(jogo, direcao)
  if not depois then return end                              -- nada anda para esse lado
  jogo = depois
  partida.venceu = movimento.won
  guarda()
  tocar{arquivo = "som/peca.wav", volume = 0.6}
  mudar_na_tela("dica", "visivel", false, "placar")
  local antes = pecas
  pecas = {}
  for _, anda in ipairs(movimento.moves) do
    local quem = antes[anda.from]
    if anda.from ~= anda.to then mesa.anda(deslizar, {peca = quem, em = lugar_da(anda.to), segundos = ANDA}) end
    pecas[anda.to] = pecas[anda.to] or quem                  -- das duas que se juntam, a primeira fica
  end
  for _, junta in ipairs(movimento.merges) do junta.some = antes[junta.from[2]] end
  mesa.depois(function() chegaram(movimento) end)
end

local function desfaz()
  local antes, volta = jogo.cells, rules.undo(jogo)
  if not volta then return end
  jogo = volta
  guarda()
  tocar("som/voltar.wav")
  textos()
  poe_mesa(antes)
end

local function pede(funcao, valor)                           -- quem joga depressa não espera: o que anda chega já, e o pedido vem em seguida
  pedido = function() funcao(valor) end
end

-- ---- ouvir ----
local function lado_do_gesto(minimo)
  local x, y = ultimo[1] - inicio[1], ultimo[2] - inicio[2]
  if math.max(math.abs(x), math.abs(y)) < minimo then return end
  if math.abs(x) > math.abs(y) then return x < 0 and "left" or "right" end
  return y < 0 and "up" or "down"
end

local function pelo_gesto()                                  -- o mouse apertado também é um dedo. Cada gesto vale uma vez
  local lado
  ultimo = dedo()
  if ultimo then
    if not inicio then inicio, gasto = ultimo, false end
    lado = not gasto and lado_do_gesto(GESTO)
    inicio.fim = ultimo
  elseif inicio then
    ultimo = inicio.fim
    lado = soltou() and not gasto and lado_do_gesto(CURTO)
    inicio, calado = nil, 6
  end
  if lado then gasto = true end
  return lado
end

local function pelas_teclas()                                -- arrastar também chega como seta, e o gesto já foi contado
  if inicio then return end
  if calado > 0 then calado = calado - 1 return end
  for _, lado in ipairs(LADOS) do
    if apertou(lado[1]) then return lado[2] end
  end
end

-- ---- o que o jogador avisa ----
function comeco()
  partida = recuperar() or {}
  jogo = partida.jogo or rules.new_game(sortear(1, 1000000000), partida.sempre and partida.sempre.recorde)
  imagem("arte/mesa.png", {0, 0}, 0)
  poe_mesa()
  guarda()
  abrir_tela("placar")
  mudar_na_tela("dica", "visivel", #jogo.past == 0, "placar")
  textos()
  mesa.depois(mostra_fim)
end

function passo(segundos)
  local lado = pelo_gesto() or pelas_teclas()
  mesa.passo(segundos)
  if lado then
    pede(desliza, lado)
  elseif apertou("voltar") then
    pede(desfaz)
  end
  if pedido and mesa.ocupada() then
    apressar_movimento()                                     -- a cada passo: depois de andar, as peças ainda crescem
  elseif pedido then
    local agora = pedido
    pedido = nil
    agora()
  end
end

function acionou(nome, _, tela)
  if nome == "desfazer" then
    if tela == "fim" then
      fechar_tela("fim")
      abrir_tela("placar")
    end
    pede(desfaz)
  elseif nome == "continuar" and tela == "venceu" then       -- ganhou, e segue na mesma mesa
    tocar("som/clique.wav")
    fechar_tela("venceu")
    partida.venceu = false
    guarda()
    mostra_fim()
  end
end
