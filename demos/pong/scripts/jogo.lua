-- SPDX-License-Identifier: MIT
-- A tela do jogo: ouve os dois lados, chama as regras a cada passo, grava as ordens, mostra, toca e guarda. As regras estão em regras/.
local salvar = incluir("comum/partida.lua")
local regras = incluir("regras/rules.lua")
local maquina = incluir("regras/machine.lua")
local gravacao = incluir("regras/recording.lua")

local PONTOS = {3, 7, 11}                                    -- as linhas da lista `pontos` de telas/nova.tela.toml
local MILESIMOS = 250                                        -- quantos milésimos das regras valem um ponto da cena: a quadra tem 1280 por 720
local CORES = {{0.95, 0.48, 0.37}, {0.96, 0.75, 0.31}}       -- as das raquetes, em arte/pintar.py
local RASTRO, ANEIS = 9, 4
local PRONTO = 60                                            -- passos parado ao voltar da pausa ou do menu, para achar a bola

local partida                                                -- {jogo, acabou, escolhas, fim}: o que se guarda, como diz comum/menu.lua
local jogo, memoria, fita, maior                             -- a partida das regras, a memória da máquina, a gravação, e a troca mais longa
local parado, ate_o_fim = 0, nil                             -- passos até andar; e até a tela do fim

local function contra_maquina() return partida.escolhas.adversario == 1 end
local function na_cena(x, y) return {x / MILESIMOS - 640, y / MILESIMOS - 360} end

-- ---- o que cada lado manda ----
local donos = {}                                             -- de que lado é cada dedo, do toque até soltar
local primeiro = {}                                          -- o dedo que vale em cada lado: o que encostou antes
local rato, rato_manda                                       -- onde o mouse estava, e se foi ele o último a mandar
local CALADO, calado = 6, 0                                  -- ao soltar, o arrasto chega também como `cima` ou `baixo`: por estes passos, não conta

local function junto(a, b) return a ~= nil and b ~= nil and a[1] == b[1] and a[2] == b[2] end

-- O mouse apertado também chega como dedo, no mesmo lugar do cursor. Por cima do botão da pausa o mouse some, e reaparece longe, às vezes já apertado: por isso não se olha de onde ele veio.
-- Sem mouse, `cursor` também é o dedo: só há mouse se ele já foi visto sem dedo nenhum. O que se afasta do cursor é dedo.
local function le_dedos()
  local seta, tocam = cursor(), false
  for numero = 1, 10 do
    local onde = dedo(numero)
    if not onde then
      donos[numero] = nil
    else
      local dele = donos[numero]
      local do_rato = rato ~= nil and junto(onde, seta) and (not dele or dele.rato)
      if not dele or dele.rato ~= do_rato then               -- em dois, o mouse é sempre da direita, onde quer que aperte
        donos[numero] = {rato = do_rato, lado = contra_maquina() and 1 or do_rato and 2 or onde[1] < 0 and 1 or 2}
      end
      donos[numero].y, tocam = onde[2], tocam or not do_rato
    end
  end
  for lado = 1, 2 do
    if primeiro[lado] and not donos[primeiro[lado]] then primeiro[lado] = nil end
    for numero = 1, 10 do
      if not primeiro[lado] and donos[numero] and donos[numero].lado == lado then primeiro[lado] = numero end
    end
  end
  if seta and not tocam then                                 -- numa tela de dedo, `cursor` é o dedo
    if rato and not junto(seta, rato) then rato_manda = true end
    rato = seta
  end
  calado = next(donos) and CALADO or math.max(0, calado - 1)
end

local function ordem(lado)
  local esquerda, direita = acao("desce_esquerda") - acao("sobe_esquerda"), acao("desce_direita") - acao("sobe_direita")
  local tecla = lado == 1 and esquerda or direita
  if contra_maquina() then                                   -- sozinho, vale tudo; arrastar o dedo também é `cima` e `baixo`, e ali quem manda é o lugar dele
    tecla = esquerda + direita
    if tecla == 0 and calado == 0 then tecla = acao("baixo") - acao("cima") end
  end
  local do_rato = contra_maquina() or lado == 2
  if do_rato and tecla ~= 0 then rato_manda = false end
  local y = primeiro[lado] and donos[primeiro[lado]].y or do_rato and rato_manda and rato[2]
  return regras.order(y and (y + 360) * MILESIMOS / regras.POINT, tecla)
end

-- ---- mostrar ----
local function peca(nome, arquivo, camada_ordem, pai)
  criar{nome = nome, numero = nome, pai = pai}
  mudar(nome, "imagem.arquivo", "arte/" .. arquivo)
  mudar(nome, "imagem.lisa", true)
  mudar(nome, "imagem.ordem", camada_ordem)
end

local passadas, anel = {}, 0                                 -- onde a bola esteve, a mais nova primeiro

local function numero(lado)                                  -- os algarismos pintados na quadra, grandes e claros, dos dois lados da linha do meio
  local texto = tostring(jogo.score[lado])
  for casa = 1, 2 do
    local nome, qual = "numero-" .. lado .. "-" .. casa, texto:sub(casa, casa)
    mudar(nome, "imagem.visivel", qual ~= "")
    if qual ~= "" then mudar(nome, "imagem.pedaco", {tonumber(qual) * 100, 0, 100, 140}) end
    mover(nome, {(lado == 1 and -1 or 1) * 130 + (casa - (#texto + 1) / 2) * 92, -262})
  end
end

local function monta()
  for lado = 1, 2 do
    for casa = 1, 2 do
      peca("numero-" .. lado .. "-" .. casa, "numeros.png", 1)
      mudar("numero-" .. lado .. "-" .. casa, "imagem.opacidade", 0.62)
    end
    numero(lado)
    peca("luz-" .. lado, "luz.png", 2)
    mudar("luz-" .. lado, "imagem.opacidade", 0)
    criar{nome = "Raquete", numero = "raquete-" .. lado}     -- a peça anda com as regras; a imagem dela, com a batida
    peca("imagem-" .. lado, "raquete-" .. lado .. ".png", 10, "raquete-" .. lado)
  end
  for i = 1, RASTRO do
    peca("rastro-" .. i, "bola.png", 8)
    escalar("rastro-" .. i, 0.95 - i * 0.075)
    mudar("rastro-" .. i, "imagem.opacidade", 0.42 - i * 0.04)
  end
  for i = 1, ANEIS do
    peca("anel-" .. i, "anel.png", 9)
    mudar("anel-" .. i, "imagem.opacidade", 0)
  end
  peca("bola", "bola.png", 12)
  peca("seta", "seta.png", 11)
end

local function enfeita() return opcao("efeitos.poeira") and not opcao("efeitos.reduzido") end  -- o rastro e o anel da batida

local function mostra()
  for lado = 1, 2 do
    local frente = lado == 1 and regras.FACE - regras.THICK / 2 or regras.WIDTH - regras.FACE + regras.THICK / 2
    mover("raquete-" .. lado, na_cena(frente, jogo.paddles[lado]))
  end
  local aqui = na_cena(jogo.ball.x, jogo.ball.y)
  mover("bola", aqui)
  mudar("bola", "imagem.visivel", jogo.winner == 0)

  local anda = jogo.wait == 0 and jogo.winner == 0
  if parado == 0 and anda then table.insert(passadas, 1, aqui) else passadas = {} end
  local rastro = enfeita()
  for i = 1, RASTRO do
    local la = rastro and passadas[i + 1]
    mudar("rastro-" .. i, "imagem.visivel", la and true or false)
    if la then mover("rastro-" .. i, la) end
  end
  passadas[RASTRO + 2] = nil

  local falta = anda and parado or jogo.winner == 0 and jogo.wait or 0  -- a seta diz para onde a bola vai sair
  mudar("seta", "imagem.visivel", falta > 0)
  if falta > 0 then
    local vx, vy = jogo.ball.vx, jogo.ball.vy
    if not anda then vx, vy = jogo.receiver == 1 and -1 or 1, 0 end
    local longe, perto = math.sqrt(vx * vx + vy * vy), 46 + falta % 30 / 3
    girar("seta", math.deg(math.atan(vy, vx)))
    mover("seta", {aqui[1] + vx / longe * perto, aqui[2] + vy / longe * perto})
  end
end

local function textos()
  mudar_na_tela("esquerda", "texto", contra_maquina() and "@jogo.voce" or "@jogo.um", "placar")
  mudar_na_tela("direita", "texto", contra_maquina() and "@jogo.maquina_" .. partida.escolhas.nivel or "@jogo.dois", "placar")
  mudar_na_tela("meio", "texto", (fita.full and "@jogo.cheia|" or "@jogo.ate|") .. jogo.goal, "placar")
end

-- ---- o que aconteceu no passo: som e batida ----
local acontece = {}

function acontece.paddle(aviso)
  local forca = regras.pace(jogo.hits) / regras.TOP          -- de meia força, no saque, a inteira
  tocar{arquivo = "som/pancada.wav", volume = 0.5 + 0.5 * forca}
  maior = math.max(maior, jogo.hits)
  local onde, lado, imagem = na_cena(aviso.x, aviso.y), aviso.side, "imagem-" .. aviso.side
  local recua = deslizar(imagem, {(lado == 1 and -1 or 1) * (6 + 8 * forca), 0}, 0.03)
  deslizar{peca = imagem, em = {0, 0}, segundos = 0.16, curva = "mola", depois = recua}
  local engorda = crescer(imagem, {1.5, 0.94}, 0.03)
  crescer{peca = imagem, escala = 1, segundos = 0.16, depois = engorda}
  poeira(onde, math.floor(4 + 8 * forca), CORES[lado])
  if not enfeita() then return end
  anel = anel % ANEIS + 1
  local este = "anel-" .. anel
  mover(este, onde)
  mudar(este, "imagem.cor", CORES[lado])
  mudar(este, "imagem.opacidade", 1)
  escalar(este, 0.2)
  crescer(este, 0.7 + 0.6 * forca, 0.34)
  opacidade{peca = este, quanto = 0, segundos = 0.34, curva = "comeco-suave"}
end

function acontece.wall(aviso)
  tocar{arquivo = "som/peca.wav", volume = 0.55}
  local luz = aviso.side == "top" and "luz-1" or "luz-2"
  mover(luz, {aviso.x / MILESIMOS - 640, aviso.side == "top" and -366 or 366})
  mudar(luz, "imagem.opacidade", 0.9)
  opacidade(luz, 0, 0.3)
end

function acontece.point(aviso)
  numero(aviso.side)
  for casa = 1, 2 do                                         -- o número de quem fez o ponto acende, e volta
    local nome = "numero-" .. aviso.side .. "-" .. casa
    local acende = opacidade(nome, 1, 0.05)
    opacidade{peca = nome, quanto = 0.62, segundos = 0.7, depois = acende}
  end
  poeira({aviso.side == 1 and 634 or -634, aviso.y / MILESIMOS - 360}, 26, CORES[aviso.side])
  tremer(5, 0.25)
  if jogo.winner == 0 then tocar(contra_maquina() and aviso.side == 2 and "som/erro.wav" or "som/acerto.wav") end
end

function acontece.over() ate_o_fim = 50 end                  -- deixa ver o ponto

-- ---- guardar e acabar ----
local function guarda()
  partida.jogo = {partida = jogo, maquina = memoria, fita = gravacao.save(fita), maior = maior}
  local motivo = salvar.guarda(partida)
  mudar_na_tela("meio", "visivel", not motivo, "placar")     -- o aviso de que não guardou fica no lugar dele
end

local function acaba()
  local quem = jogo.winner
  tocar(contra_maquina() and quem == 2 and "som/derrota.wav" or "som/vitoria.wav")
  fechar_tela("placar")
  abrir_tela("fim")
  mudar_na_tela("resultado", "texto", contra_maquina() and (quem == 1 and "@fim.ganhou" or "@fim.perdeu") or "@fim.ganhou_" .. quem, "fim")
  mudar_na_tela("detalhe", "texto", "@fim.detalhe|" .. jogo.score[1] .. "|" .. jogo.score[2] .. "|" .. maior, "fim")
end

-- ---- o que o jogador avisa ----
function comeco()
  partida = recuperar()
  local guardado = partida.jogo or {}
  jogo, fita = regras.restore(guardado.partida), gravacao.open(guardado.fita)
  memoria = contra_maquina() and maquina.restore(guardado.maquina) or nil
  maior = guardado.maior or 0
  if not jogo or not fita or contra_maquina() and not memoria then  -- nova, ou a guardada não serve
    local semente, pontos = sortear(0, 1000000000000000), PONTOS[partida.escolhas.pontos]
    jogo, fita, maior = regras.new_game(semente, pontos), gravacao.new(semente, pontos), 0
    memoria = contra_maquina() and maquina.new(maquina.order[partida.escolhas.nivel], sortear(0, 1000000000000000)) or nil
  elseif jogo.wait == 0 then
    parado = PRONTO
  end
  for _, som in ipairs({"pancada", "peca", "acerto", "erro"}) do tocar{arquivo = "som/" .. som .. ".wav", volume = 0} end  -- lê do disco agora, e não na primeira batida
  monta()
  mostra()
  abrir_tela("placar")
  textos()
  guarda()
end

function passo()
  if jogo.winner ~= 0 then
    if ate_o_fim then ate_o_fim = ate_o_fim - 1 end
    if ate_o_fim == 0 then ate_o_fim = nil acaba() end
    return
  end
  le_dedos()
  if parado > 0 then parado = parado - 1 mostra() return end

  local esquerda, direita = ordem(1), nil
  if contra_maquina() then
    memoria, direita = maquina.play(memoria, regras.view(jogo, 2))
  else
    direita = ordem(2)
  end
  local depois, avisos = regras.step(jogo, esquerda, direita)
  jogo = depois
  if not fita.full and not gravacao.add(fita, esquerda, direita) then textos() end
  for _, aviso in ipairs(avisos) do
    if acontece[aviso.kind] then acontece[aviso.kind](aviso) end
    if aviso.kind == "point" then
      partida.acabou = jogo.winner ~= 0
      partida.fim = partida.acabou and jogo.score or nil     -- o que testes/recording.lua espera de quem repete a gravação
      guarda()
    end
  end
  mostra()
end

function pausa()                                             -- Esc e Start; a tela quem abre é comum/pausa.lua
  if jogo.winner ~= 0 then return end
  guarda()
  if jogo.wait == 0 then parado = PRONTO end
end

function acionou(nome)
  if nome == "pausar" then pausa() end
end
