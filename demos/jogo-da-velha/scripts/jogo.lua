-- SPDX-License-Identifier: MIT
-- A tela do jogo da velha: põe o estado na mesa, escuta a pessoa, chama a máquina e diz como acabou. As regras estão em regras/, e a mesa, em comum/mesa.lua.
-- O xis é sempre a primeira pessoa; a bola, a segunda, ou a máquina.
local salvar = incluir("comum/partida.lua")
local mesa = incluir("comum/mesa.lua")
local rules, machine = incluir("regras/rules.lua"), incluir("regras/machine.lua")

local NIVEIS = {machine.levels.easy, machine.levels.medium, machine.levels.hard}
local IMAGEM = {"arte/xis.png", "arte/bola.png"}
local PASSO, CASA = 194, 180                                 -- de uma casa à outra, e o lado de cada uma: as medidas de arte/pintar.py
local FORA = 1360                                            -- de onde a marca entra, longe do meio: fica toda fora da tela também numa janela de 32 por 9

local partida                                                -- {jogo, acabou, escolhas, placar}: o que se guarda, como diz comum/menu.lua
local jogo                                                   -- o estado, das regras

local function contra_maquina() return partida.escolhas.adversario == 1 end
local function vez_da_maquina() return contra_maquina() and jogo.turn == 2 end
local function posso_desfazer() return not rules.result(jogo) and not vez_da_maquina() and #jogo.moves > (contra_maquina() and 1 or 0) end  -- só com lance da pessoa na mesa
local function lugar_da(casa) return {((casa - 1) % 3 - 1) * PASSO, ((casa - 1) // 3 - 1) * PASSO} end
local function de_fora(quem) return {quem == 1 and -FORA or FORA, 0} end
local function quem_joga() return contra_maquina() and "maquina" or "pessoa" end

local function peca(nome, imagem, em, ordem)
  local nova = criar{nome = nome, numero = nome, em = em}
  mudar(nova, "imagem.arquivo", imagem)
  mudar(nova, "imagem.lisa", true)
  mudar(nova, "imagem.ordem", ordem)
  return nova
end

-- ---- mostrar ----
local function pontos()
  local placar = partida.placar
  return "@jogo.pontos_" .. quem_joga() .. "|" .. placar.wins[1] .. "|" .. placar.wins[2]
end

local function textos()
  mudar_na_tela("vez", "texto", "@jogo.vez_" .. quem_joga() .. "_" .. jogo.turn, "placar")
  mudar_na_tela("pontos", "texto", pontos(), "placar")
  mudar_na_tela("velhas", "texto", "@jogo.velhas|" .. partida.placar.draws, "placar")
  mudar_na_tela("desfazer", "ativo", posso_desfazer(), "placar")
end

local function lugares()
  local lista = {}
  if not rules.result(jogo) then
    for casa = 1, 9 do
      local em = lugar_da(casa)
      lista[casa] = {nome = "casa-" .. casa, x = em[1], y = em[2], largura = CASA, altura = CASA}
    end
  end
  mesa.lugares(lista)
end

-- ---- jogar ----
local function guarda()
  partida.jogo = jogo
  local motivo = salvar.guarda(partida)
  mudar_na_tela("velhas", "visivel", not motivo, "fim")      -- ali o aviso de que não guardou fica no lugar delas, para a caixa não chegar às casas
end

local function mostra_fim(fim)
  fechar_tela("placar")
  abrir_tela("fim")
  mudar_na_tela("resultado", "texto", fim.winner == 0 and "@fim.velha" or "@fim." .. quem_joga() .. "_" .. fim.winner, "fim")
  mudar_na_tela("detalhe", "texto", pontos(), "fim")
  mudar_na_tela("velhas", "texto", "@jogo.velhas|" .. partida.placar.draws, "fim")
end

local function acaba(fim)                                    -- a linha acende, as outras marcas se apagam, e só então vem a tela: ela para o jogo
  if fim.winner ~= 0 then
    local da_linha = {}
    for _, casa in ipairs(fim.line) do
      da_linha[casa] = true
      peca("luz-" .. casa, "arte/casa-da-linha.png", lugar_da(casa), 1)
      mudar("marca-" .. casa, "lugar.escala", {0.8, 0.8})
      mesa.anda(crescer, {peca = "marca-" .. casa, escala = 1, segundos = 0.5, curva = "mola"})
    end
    for _, casa in ipairs(jogo.moves) do
      if not da_linha[casa] then mesa.anda(opacidade, {peca = "marca-" .. casa, quanto = 0.3, segundos = 0.3}) end
    end
  end
  local perdeu = contra_maquina() and fim.winner == 2
  tocar(fim.winner == 0 and "som/voltar.wav" or perdeu and "som/derrota.wav" or "som/vitoria.wav")
  mesa.depois(function() mostra_fim(fim) end)
end

local function continua()                                    -- depois que tudo parou: acabou, é a vez da máquina ou é a da pessoa
  lugares()
  local fim = rules.result(jogo)
  if fim then acaba(fim) return end
  textos()
  if vez_da_maquina() then
    mesa.pensa("maquina", {jogo = jogo, contas = NIVEIS[partida.escolhas.nivel], semente = sortear(1, 1000000000)}, joga)
  end
end

function joga(casa)                                          -- a da pessoa e a da máquina passam por aqui
  local quem, depois = jogo.turn, rules.play(jogo, casa)
  if not depois then tocar("som/erro.wav") return end       -- a casa já tem marca
  jogo = depois
  if rules.result(jogo) then partida.acabou, partida.placar = true, rules.add_result(partida.placar, jogo) end
  guarda()
  tocar("som/peca.wav")
  peca("marca-" .. casa, IMAGEM[quem], de_fora(quem), 2)
  mesa.anda(deslizar, {peca = "marca-" .. casa, em = lugar_da(casa), segundos = 0.4})
  mesa.depois(continua)
end

function desfeita(marca)                                     -- o aviso de que a marca chegou lá fora
  apagar(marca)
  mesa_chegou()
end

local function desfaz()
  if mesa.ocupada() or not posso_desfazer() then return end
  repeat                                                     -- contra a máquina, o lance dela e o seu
    local casa = jogo.moves[#jogo.moves]
    jogo = rules.undo(jogo)
    mesa.anda(deslizar, {peca = "marca-" .. casa, em = de_fora(jogo.turn), segundos = 0.35, curva = "comeco-suave"}, "desfeita")
  until not vez_da_maquina()
  guarda()
  tocar("som/voltar.wav")
  mesa.depois(continua)
end

function maquina(entrada)                                    -- roda ao lado do jogo: só recebe e devolve valores
  semear(entrada.semente)
  return machine.choose(entrada.jogo, entrada.contas, function(n) return sortear(1, n) end)
end

-- ---- o que o jogador avisa ----
function comeco()
  partida = recuperar()
  if not partida.placar then                                 -- a primeira: começa quem se escolheu; dali em diante, um de cada vez
    partida.placar = rules.new_score()
    partida.placar.first = partida.escolhas.comeca
  end
  jogo = partida.jogo or rules.new_game(partida.placar.first)
  peca("tabuleiro", "arte/tabuleiro.png", {0, 0}, 0)
  for casa = 1, 9 do
    if jogo.cells[casa] ~= 0 then peca("marca-" .. casa, IMAGEM[jogo.cells[casa]], lugar_da(casa), 2) end
  end
  guarda()
  lugares()
  mesa.foco("casa-5")
  abrir_tela("placar")
  continua()
end

function passo(segundos)
  local escolhido = mesa.passo(segundos)
  if escolhido then
    joga(tonumber(escolhido:match("%d+")))
  elseif apertou("voltar") then
    desfaz()
  end
end

function acionou(nome)
  if nome == "desfazer" then desfaz() end
end
