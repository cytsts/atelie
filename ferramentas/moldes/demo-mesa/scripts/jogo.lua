-- SPDX-License-Identifier: MIT
-- A tela do jogo: põe o estado na mesa, escuta a pessoa, chama a máquina e diz como acabou. As regras estão em regras/, e a mesa, em comum/mesa.lua.
local mesa = incluir("comum/mesa.lua")
local regras = incluir("regras/jogo.lua")

local partida                                                -- {jogo, acabou, escolhas, placar}: o que se guarda, como diz comum/menu.lua
local jogo                                                   -- o estado, das regras

local function contra_maquina() return partida.escolhas.adversario == 1 end
local function vez_da_maquina() return contra_maquina() and jogo.vez == 2 end
local function posso_desfazer() return not vez_da_maquina() and #jogo.jogadas > (contra_maquina() and 1 or 0) end  -- só com jogada da pessoa na mesa
local function x_do(palito) return (palito - (regras.palitos + 1) / 2) * 52 end

-- ---- mostrar ----
local function textos()
  local quem = contra_maquina() and {"voce", "maquina"} or {"um", "dois"}
  mudar_na_tela("vez", "texto", "@jogo.vez_" .. quem[jogo.vez], "placar")
  mudar_na_tela("pontos", "texto", "@jogo.pontos_" .. (contra_maquina() and "maquina" or "pessoa") .. "|" .. partida.placar[1] .. "|" .. partida.placar[2], "placar")
  mudar_na_tela("desfazer", "ativo", posso_desfazer(), "placar")
end

-- Onde cada palito está agora: na fila do meio ou com quem o tirou. Com `segundos`, anda até lá.
local function arruma(segundos)
  local lugar, resta, quem = {}, regras.palitos, partida.escolhas.comeca
  for _, quantos in ipairs(jogo.jogadas) do
    for palito = resta, resta - quantos + 1, -1 do lugar[palito] = {x_do(palito), quem == 1 and 230 or -230} end
    resta, quem = resta - quantos, 3 - quem
  end
  for palito = 1, regras.palitos do
    local em = lugar[palito] or {x_do(palito), 0}
    local antes = ler("palito-" .. palito, "lugar.em")
    if segundos and (antes[1] ~= em[1] or antes[2] ~= em[2]) then
      mesa.anda(deslizar, {peca = "palito-" .. palito, em = em, segundos = segundos})
    elseif not segundos then
      mover("palito-" .. palito, em)
    end
  end
end

local function lugares()                                     -- os que se podem tirar: aponta-se o primeiro deles, e saem ele e os da direita
  local lista = {}
  if not regras.ganhou(jogo) then
    for palito = math.max(1, jogo.palitos - regras.maximo + 1), jogo.palitos do
      lista[#lista + 1] = {nome = "palito-" .. palito, x = x_do(palito), y = 0, largura = 50, altura = 210}
    end
  end
  mesa.lugares(lista)
  mesa.foco("palito-" .. jogo.palitos)
end

-- ---- jogar ----
local function guarda()
  partida.jogo = jogo
  local motivo = guardar(partida)
  if motivo then dizer("não guardou: " .. motivo) end
end

local function acaba()
  local quem = regras.ganhou(jogo)
  tocar(contra_maquina() and quem == 2 and "som/derrota.wav" or "som/vitoria.wav")
  fechar_tela("placar")
  abrir_tela("fim")
  mudar_na_tela("resultado", "texto", contra_maquina() and (quem == 1 and "@fim.ganhou" or "@fim.perdeu") or "@fim.ganhou_" .. (quem == 1 and "um" or "dois"), "fim")
  mudar_na_tela("detalhe", "texto", "@jogo.pontos_" .. (contra_maquina() and "maquina" or "pessoa") .. "|" .. partida.placar[1] .. "|" .. partida.placar[2], "fim")
end

local function continua()                                    -- depois que tudo parou: acabou, é a vez da máquina ou é a da pessoa
  textos()
  lugares()
  if regras.ganhou(jogo) then
    acaba()
  elseif vez_da_maquina() then
    mesa.pensa("maquina", {jogo = jogo, nivel = partida.escolhas.nivel, semente = sortear(1, 1000000000)}, joga)
  end
end

function joga(quantos)                                       -- a da pessoa e a da máquina passam por aqui
  jogo = regras.tirar(jogo, quantos)
  local quem = regras.ganhou(jogo)
  if quem then partida.acabou, partida.placar[quem] = true, partida.placar[quem] + 1 end
  guarda()
  tocar("som/peca.wav")
  arruma(0.25)
  mesa.depois(continua)
end

local function desfaz()
  if mesa.ocupada() or not posso_desfazer() then return end
  jogo = regras.desfazer(jogo)
  if vez_da_maquina() then jogo = regras.desfazer(jogo) end  -- a dela e a sua
  guarda()
  tocar("som/voltar.wav")
  arruma(0.2)
  mesa.depois(continua)
end

function maquina(entrada)                                    -- roda ao lado do jogo: só recebe e devolve valores
  semear(entrada.semente)
  return regras.pensar(entrada.jogo, entrada.nivel, function(n) return sortear(1, n) end)
end

-- ---- o que o jogador avisa ----
function comeco()
  partida = recuperar()
  partida.placar = partida.placar or {0, 0}
  jogo = partida.jogo or regras.nova(partida.escolhas.comeca)
  for palito = 1, regras.palitos do
    criar{nome = "Palito", numero = "palito-" .. palito}
    mudar("palito-" .. palito, "imagem.arquivo", "arte/palito.png")
    mudar("palito-" .. palito, "imagem.lisa", true)
  end
  guarda()
  arruma()
  abrir_tela("placar")
  continua()
end

function passo(segundos)
  local escolhido = mesa.passo(segundos)
  if escolhido then
    joga(jogo.palitos - tonumber(escolhido:match("%d+")) + 1)
  elseif apertou("voltar") then
    desfaz()
  end
end

function acionou(nome)
  if nome == "desfazer" then desfaz() end
end
