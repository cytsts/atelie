-- SPDX-License-Identifier: MIT
-- As caixas ao lado do tabuleiro cabem ali na janela pequena? Igual em demos/damas e em demos/xadrez. Só conta: as fotos de conferir.py mostram o resto.
-- Numa janela de 640 por 360, ou de 480 por 800, tudo cresce até o botão ter 9 mm, e sobram, nas unidades de `largura`, 285 de cada lado do tabuleiro, ou 334 em cima
-- e embaixo dele. Ali a janela deitada tem 706 de altura, e as caixas do mesmo lado a dividem.
local LADO, FAIXA, ALTURA = 285, 334, 706
local BORDA, VAO, BOTAO, LETRA, PEQUENA = 28, 14, 72, 30, 23  -- as de nucleo/include/atelie/screens.h

local function ler(arquivo)                                  -- só o que estes arquivos têm: [nome], campo = valor
  local tudo, ordem, aqui = {}, {}, nil
  for linha in ler_texto(arquivo):gmatch("[^\n]+") do
    local nome = linha:match("^%[(.-)%]")
    local campo, valor = linha:match('^([%w._-]+) = "?(.-)"?$')
    if nome then aqui = {nome = nome} tudo[nome], ordem[#ordem + 1] = aqui, aqui elseif campo then aqui[campo] = valor end
  end
  return tudo, ordem
end

local function linhas(texto, letra, largura)                 -- quantas, com meia letra de largura por letra; a palavra que não cabe é erro
  local quantas = 0
  for pedaco in (texto:gsub("{%d}", "12"):gsub("\\n", "\n") .. "\n"):gmatch("(.-)\n") do
    local usado = largura + 1
    for palavra in pedaco:gmatch("%S+") do
      local quer = utf8.len(palavra) * letra / 2
      if quer * 1.2 > largura then error("a palavra não cabe na caixa: " .. palavra, 0) end
      if usado + quer > largura then quantas, usado = quantas + 1, 0 end
      usado = usado + quer + letra / 4
    end
  end
  return quantas
end

-- `textos` diz que chaves dos idiomas cada texto da tela pode mostrar, como {aviso = {"jogo.tome"}}; acabada em ponto ou _, vale toda a que começa assim. Com `false`, ele só aparece no lugar de outro.
return function(tela, textos)
  local _, controles = ler("telas/" .. tela .. ".tela.toml")
  for _, lingua in ipairs{"pt-BR", "en"} do
    local frases = ler("idiomas/" .. lingua .. ".idioma.toml").idioma
    local lados = {}
    for _, caixa in ipairs(controles) do
      if caixa.tipo == "caixa" then
        local largura, altura, tem = tonumber(caixa.largura), 2 * BORDA - VAO, 0
        if largura > LADO then error(tela .. ", " .. caixa.nome .. ": largura " .. largura .. ", e ao lado do tabuleiro cabem " .. LADO, 0) end
        for _, um in ipairs(controles) do
          if um.em == caixa.nome and textos[um.nome] ~= false then
            local alto = BOTAO * (um.tipo == "lista" and tonumber(um.linhas) or 1)
            if um.tipo == "botao" then                       -- o que não cabe no botão acaba em reticências
              local frase = frases[um.texto:sub(2)]
              if utf8.len(frase) * LETRA / 2 > largura - 2 * BORDA - 2 * BORDA then error(tela .. ", " .. um.nome .. ", " .. lingua .. ": não cabe no botão: " .. frase, 0) end
            elseif um.tipo == "texto" then
              local letra = um.tamanho == "pequeno" and PEQUENA or LETRA
              alto = 0
              for _, chave in ipairs(textos[um.nome] or error(tela .. ": falta dizer o que " .. um.nome .. " mostra", 0)) do
                local achou = chave:find(" ") ~= nil         -- com espaço, é a própria frase, a mais comprida que o script monta
                if achou then alto = math.max(alto, linhas(chave, letra, largura - 2 * BORDA) * letra * 1.42) end
                for nome, frase in pairs(frases) do
                  if nome == chave or chave:find("[._]$") and nome:sub(1, #chave) == chave then
                    achou, alto = true, math.max(alto, linhas(frase, letra, largura - 2 * BORDA) * letra * 1.42)
                  end
                end
                if not achou then error("não há o texto " .. chave, 0) end
              end
            end
            altura, tem = altura + alto + VAO, tem + 1
          end
        end
        if altura > FAIXA then error(("%s, %s, %s: %d de altura, e em cima ou embaixo do tabuleiro cabem %d"):format(tela, caixa.nome, lingua, altura // 1, FAIXA), 0) end
        local lado = caixa.ancora:match("esquerda") or caixa.ancora:match("direita") or error(tela .. ", " .. caixa.nome .. ": fica por cima do tabuleiro", 0)
        lados[lado] = (lados[lado] or -VAO) + altura + VAO
      end
    end
    for lado, altura in pairs(lados) do
      if altura > ALTURA then error(("%s, %s, à %s: %d de altura, e cabem %d"):format(tela, lingua, lado, altura // 1, ALTURA), 0) end
    end
  end
end
