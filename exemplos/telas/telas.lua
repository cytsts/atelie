-- SPDX-License-Identifier: MIT
-- Que tela abre quando, e o que cada botão faz. As de arquivo estão em arquivos/; a de pausa é montada aqui, e a mesa ganha aqui as casas e as cartas.
local limoes = 0

local function contar(quantos)
  limoes = quantos
  mudar_na_tela{tela = "placar", nome = "pontos", campo = "texto", valor = "Limões: " .. limoes}
end

local function montar_pausa()
  criar_tela("pausa")
  por_na_tela{tela = "pausa", nome = "meio", tipo = "caixa", largura = 560}
  por_na_tela{tela = "pausa", nome = "aviso", tipo = "texto", em = "meio", texto = "Pausa", tamanho = "titulo", lado = "centro"}
  por_na_tela{tela = "pausa", nome = "continuar", tipo = "botao", em = "meio", texto = "Continuar"}
  por_na_tela{tela = "pausa", nome = "largar", tipo = "botao", em = "meio", texto = "Voltar ao começo"}
  mudar_na_tela{tela = "pausa", nome = "tela", campo = "volta", valor = "continuar"}
end

-- A mesa: um tabuleiro de três por três e uma mão de cartas. A folha tem a casa, o xis, a bola e a carta, lado a lado.
local folha = "arte/mesa.png"
local casa_vazia, xis, bola, carta = {0, 0, 128, 128}, {128, 0, 128, 128}, {256, 0, 128, 128}, {384, 0, 96, 128}
local monte, ordem = {"7", "A", "4", "R", "2", "J", "5", "D", "3", "6"}, "A234567DJR"
local vez, compradas = xis, 0

local function comprar(lugar)
  if compradas == #monte then return end
  compradas = compradas + 1
  por_na_tela{tela = "mesa", nome = "carta" .. compradas, tipo = "botao-figura", em = "mao", figura = folha, recorte = carta, largura = 135, altura = 180,
    texto = monte[compradas], posicao = lugar}
end

local function montar_mesa()
  for casa = 1, 9 do por_na_tela{tela = "mesa", nome = "casa" .. casa, tipo = "botao-figura", em = "tabuleiro", figura = folha, recorte = casa_vazia} end
  for _ = 1, 5 do comprar() end
end

local function passar_a(quem)
  vez = quem
  mudar_na_tela("vez", "texto", vez == xis and "Vez do xis" or "Vez da bola")
end

local function jogar_em(casa)
  if ler_da_tela("peca" .. casa, "casa") then return end
  por_na_tela{nome = "peca" .. casa, tipo = "imagem", em = "tabuleiro", casa = casa, figura = folha, recorte = vez}
  passar_a(vez == xis and bola or xis)
end

local function na_mao(fazer)                                -- com cada carta que ainda está na mão
  for i = 1, compradas do if ler_da_tela("carta" .. i, "texto") then fazer("carta" .. i) end end
end

local na_mesa = {
  comprar = function() comprar(1) end,
  descartar = function() na_mao(function(c) if ler_da_tela(c, "escolhido") then tirar_da_tela(c) end end) end,
  ordenar = function()
    local mao = {}
    na_mao(function(c) mao[#mao + 1] = c end)
    table.sort(mao, function(a, b) return ordem:find(ler_da_tela(a, "texto")) < ordem:find(ler_da_tela(b, "texto")) end)
    for lugar, c in ipairs(mao) do mover_na_tela(c, lugar) end
  end,
  levantar = function()
    for casa = 1, 9 do if ler_da_tela("peca" .. casa, "casa") then tirar_da_tela("peca" .. casa) end end
    passar_a(xis)
    fechar_tela("mesa")
  end,
}

function comeco()
  montar_pausa()
  montar_mesa()
  abrir_tela("inicio")
end

local fazer = {
  jogar = function() fechar_tela("inicio"); contar(0); abrir_tela("placar") end,
  mesa = function() abrir_tela("mesa") end,
  opcoes = function() abrir_tela("opcoes") end,
  voltar = function() fechar_tela("opcoes") end,
  pausa = function() abrir_tela("pausa") end,
  continuar = function() fechar_tela("pausa") end,
  largar = function() fechar_tela("pausa"); fechar_tela("placar"); abrir_tela("inicio") end,
}

function acionou(nome, valor, tela)
  if tela == "mesa" then
    local casa = nome:match("^casa(%d)$")
    if casa then jogar_em(tonumber(casa))
    elseif na_mesa[nome] then na_mesa[nome]()
    else mudar_na_tela(nome, "escolhido", not ler_da_tela(nome, "escolhido")) end
  elseif fazer[nome] then fazer[nome]()
  elseif nome == "mudo" then
    mudar_na_tela("musica", "ativo", not valor)
    mudar_na_tela("efeitos", "ativo", not valor)
  end
end

function colheu()
  contar(limoes + 1)
end
