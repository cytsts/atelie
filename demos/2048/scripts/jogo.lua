-- SPDX-License-Identifier: MIT
-- A tela do 2048: ouve o gesto, as setas e o controle, faz as peças andarem, guarda e diz como acabou. As regras estão em regras/rules.lua.
-- Da mesa do molde, comum/mesa.lua, usa o que anda e o que espera. Não há lugar para escolher: desliza-se a mesa inteira.
local mesa = incluir("comum/mesa.lua")
local rules = incluir("regras/rules.lua")

local PASSO = 154                                            -- de uma casa à outra, como em arte/pintar.py
local GESTO, CURTO = 40, 16                                  -- pontos da cena: o dedo anda isto para valer já, ou isto, se soltou antes
local LADOS = {{"esquerda", "left"}, {"direita", "right"}, {"cima", "up"}, {"baixo", "down"}}
local FILA = 3                                               -- quantos pedidos esperam a vez
local ANDA, CRESCE = 0.11, 0.08                              -- segundos

local partida                                                -- {jogo, acabou, venceu, sempre = {recorde}}: o que se guarda, como diz comum/menu.lua; `venceu`, com a tela de quem ganhou à espera
local jogo                                                   -- o estado, das regras
local pecas = {}                                             -- a peça da cena que está em cada casa
local pedidos = {}                                           -- o que a pessoa pediu enquanto as peças ainda andavam, em ordem
local inicio, ultimo, gasto = nil, nil, false                -- o gesto: onde começou, onde está, e se já valeu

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

local function larga()                                       -- o que se pediu e ainda não aconteceu. O dedo, o jogador já esquece quando uma tela prende
  pedidos = {}
end

local function mostra_fim()                                  -- ganhou ou acabou. A tela para o jogo: só se abre com tudo parado, e sem pedido na fila
  larga()
  if partida.venceu then
    tocar("som/vitoria.wav")
    abrir_tela("venceu")
    return
  end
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
end

local function desliza(direcao)
  if partida.venceu then return end                          -- a tela de quem ganhou está para abrir, e não se perde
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
  jogo, partida.venceu = volta, false
  guarda()
  tocar("som/voltar.wav")
  textos()
  poe_mesa(antes)
end

local function pede(funcao, valor)                           -- quem joga depressa não espera: o que anda chega já, e o pedido vem em seguida
  if #pedidos < FILA then pedidos[#pedidos + 1] = function() funcao(valor) end end
end

-- ---- ouvir ----
local function lado_do_gesto(minimo)
  local x, y = ultimo[1] - inicio[1], ultimo[2] - inicio[2]
  if math.max(math.abs(x), math.abs(y)) < minimo then return end
  if math.abs(x) > math.abs(y) then return x < 0 and "left" or "right" end
  return y < 0 and "up" or "down"
end

local function pelo_gesto()                                  -- o mouse apertado também é um dedo. Cada gesto vale uma vez. Devolve se houve dedo
  local ponto, lado = dedo(), nil
  if ponto then
    if not inicio then inicio, gasto = ponto, false end
    ultimo = ponto
    lado = not gasto and lado_do_gesto(GESTO)
  elseif inicio then
    lado = soltou() and not gasto and lado_do_gesto(CURTO)
  else
    return false
  end
  if lado then
    gasto = true
    pede(desliza, lado)
  end
  if not ponto then inicio = nil end
  return true
end

local function pelas_teclas()
  for _, lado in ipairs(LADOS) do
    if apertou(lado[1]) then pede(desliza, lado[2]) end
  end
  if apertou("voltar") then pede(desfaz) end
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
end

function pausa() larga() end                                 -- a tela quem abre é comum/pausa.lua

function passo(segundos)
  if not pelo_gesto() then pelas_teclas() end                -- arrastar também chega como seta, até o passo em que o dedo solta, e o gesto já foi contado
  mesa.passo(segundos)
  if mesa.ocupada() then
    if pedidos[1] then apressar_movimento() end              -- a cada passo: depois de andar, as peças ainda crescem
  elseif pedidos[1] then
    table.remove(pedidos, 1)()
  elseif partida.venceu or partida.acabou then
    mostra_fim()
  end
end

function acionou(nome, _, tela)
  if nome == "pausar" then
    larga()
  elseif nome == "desfazer" and tela == "fim" then           -- com ela aberta não há passo, e está tudo parado: vale já
    fechar_tela("fim")
    abrir_tela("placar")
    desfaz()
  elseif nome == "desfazer" then
    pede(desfaz)
  elseif nome == "continuar" and tela == "venceu" then       -- ganhou, e segue na mesma mesa
    tocar("som/clique.wav")
    fechar_tela("venceu")
    partida.venceu = false
    guarda()
  end
end
