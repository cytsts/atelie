-- SPDX-License-Identifier: MIT
-- Que tela abre quando, e o que cada botão faz. As três primeiras estão em arquivo; a de pausa é montada aqui.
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

function comeco()
  montar_pausa()
  abrir_tela("inicio")
end

local fazer = {
  jogar = function() fechar_tela("inicio"); contar(0); abrir_tela("placar") end,
  opcoes = function() abrir_tela("opcoes") end,
  voltar = function() fechar_tela("opcoes") end,
  pausa = function() abrir_tela("pausa") end,
  continuar = function() fechar_tela("pausa") end,
  largar = function() fechar_tela("pausa"); fechar_tela("placar"); abrir_tela("inicio") end,
}

function acionou(nome, valor, tela)
  if fazer[nome] then fazer[nome]()
  elseif nome == "mudo" then
    mudar_na_tela("musica", "ativo", not valor)
    mudar_na_tela("efeitos", "ativo", not valor)
  end
end

function colheu()
  contar(limoes + 1)
end
