-- SPDX-License-Identifier: MIT
-- Quanto um texto ocupa numa tela, sem janela: a largura de cada letra de motor/fonts/NotoSans-Regular.ttf, e a mesma quebra de linha do motor. Igual em demos/domino e em demos/pong.
-- As medidas são as de telas/*.tela.toml: unidades, e não pontos da janela.
local letra = {ALTURAS = {corpo = 30, titulo = 54, pequeno = 23}, LINHA = 1.37, BOTAO = 72, VAO = 14, BEIRA = 28}

local LARGURAS = {                                           -- em milésimos da altura da letra, e quais têm aquela largura
  [225] = "'", [258] = "ijlí", [260] = " ", [268] = ",.:;", [269] = "!", [273] = "J", [281] = "`", [300] = "()", [322] = "-", [329] = "[]",
  [339] = "IÍ", [344] = "f", [361] = "t", [372] = "/\\", [380] = "{}", [408] = "\"", [413] = "r", [434] = "?", [444] = "_", [470] = "z", [479] = "s",
  [480] = "cç", [508] = "v", [510] = "y", [519] = "F", [524] = "L", [529] = "x", [534] = "k", [549] = "S", [551] = "*|", [556] = "ETÉÊ",
  [561] = "aáâãà", [564] = "eéê", [566] = "Y", [572] = "$+0123456789<=>Z^~", [586] = "X", [600] = "V", [605] = "Poóôõ", [615] = "bdgpq",
  [618] = "hnuú", [619] = "K", [622] = "R", [632] = "CÇ", [639] = "AÁÂÃÀ", [646] = "#", [650] = "B", [728] = "G", [730] = "D", [731] = "UÚ",
  [732] = "&", [741] = "H", [760] = "N", [781] = "OQÓÔÕ", [786] = "w", [831] = "%", [899] = "@", [907] = "M", [930] = "W", [935] = "m",
}
local de_cada = {}
for largura, letras in pairs(LARGURAS) do
  for _, codigo in utf8.codes(letras) do de_cada[codigo] = largura end
end

function letra.largura(texto, altura)
  local soma = 0
  for _, codigo in utf8.codes(texto) do soma = soma + (de_cada[codigo] or error("falta a largura de " .. utf8.char(codigo) .. " em testes/apoio/letra.lua", 0)) end
  return soma * altura / 1000
end

-- As linhas de um texto naquela largura. Erro se uma palavra não cabe inteira, ou se sobra na última linha um pedaço de até quatro letras: "!", "6." ou "vai?" sozinho.
local function linhas(onde, texto, altura, largura)
  local todas = {}
  for paragrafo in (texto .. "\n"):gmatch("([^\n]*)\n") do
    local aqui, linha = 0, nil
    for palavra in paragrafo:gmatch("%S+") do
      if letra.largura(palavra, altura) > largura then error(onde .. ": a palavra \"" .. palavra .. "\" não cabe, e se parte", 0) end
      local junta = linha and linha .. " " .. palavra or palavra
      if linha and letra.largura(junta, altura) > largura then todas[#todas + 1], aqui, linha = linha, aqui + 1, palavra else linha = junta end
    end
    if aqui > 0 and utf8.len(linha) <= 4 then error(onde .. ": em \"" .. paragrafo .. "\", \"" .. linha .. "\" fica sozinho na última linha", 0) end
    todas[#todas + 1] = linha or ""
  end
  return #todas
end

-- Confere um texto e devolve a altura dele. O motor arredonda cada letra para os pontos da janela: por isso se confere também com 3% a menos.
function letra.texto(onde, texto, tamanho, largura)
  local altura = letra.ALTURAS[tamanho or "corpo"]
  linhas(onde, texto, altura, largura)
  return linhas(onde, texto, altura, largura * 0.97) * altura * letra.LINHA
end

-- O texto de um botão, ou de uma linha de lista, fica numa linha só; o que não cabe, o motor corta.
function letra.botao(onde, texto, largura, beira)
  if letra.largura(texto, letra.ALTURAS.corpo) > (largura - 2 * (beira or 20)) * 0.97 then error(onde .. ": \"" .. texto .. "\" não cabe no botão", 0) end
end

-- ---- as telas da demo, com os textos que elas têm agora ----
local function le(arquivo)                                   -- o TOML simples das telas: uma lista de coisas, na ordem do arquivo
  local coisas, agora = {}, nil
  for linha in ler_texto(arquivo):gmatch("[^\n]+") do
    local nome, campo, valor = linha:match("^%[([%w-]+)%]"), linha:match("^([%w_]+) = (.+)$")
    if nome then
      agora = {nome = nome}
      coisas[#coisas + 1] = agora
    elseif campo then
      agora[campo] = valor:match('^"(.*)"$') or tonumber(valor) or valor
    end
  end
  return coisas
end

-- Confere a tela inteira, e devolve a altura de cada caixa. `mostra(nome, campo)` dá o que o script escreveu ali, ou nil; `diz` traduz; `largura(caixa)` muda a de uma caixa em linha.
function letra.tela(nome, mostra, diz, largura)
  local caixas, alturas, deitadas = {}, {}, {}
  for _, um in ipairs(le("telas/" .. nome .. ".tela.toml")) do
    local onde = nome .. ", " .. um.nome
    if um.tipo == "caixa" then
      local beira = um.moldura == "false" and 0 or letra.BEIRA
      caixas[um.nome], alturas[um.nome] = largura and largura(um) or (um.largura or caixas[um.em]) - 2 * beira, 2 * beira - letra.VAO
      deitadas[um.nome] = um.linha == "true"
      if deitadas[um.nome] and not um.largura then caixas[um.nome] = (caixas[um.nome] - letra.VAO) / 2 end  -- a de dentro tem dois lado a lado
    elseif um.tipo and mostra(um.nome, "visivel", um.visivel) ~= false then
      local cabe, alto = caixas[um.em], letra.BOTAO
      if um.tipo == "texto" then
        local escrito = mostra(um.nome, "texto") or um.texto
        if escrito == "" then error(onde .. ": ninguém escreveu nada ali", 0) end
        alto = letra.texto(onde, diz(escrito), um.tamanho, cabe)
      elseif um.tipo == "botao" then
        letra.botao(onde, diz(mostra(um.nome, "texto") or um.texto), cabe)
      elseif um.tipo == "lista" then
        for item in um.itens:gmatch('"([^"]*)"') do letra.botao(onde, diz(item), cabe, 24) end
        alto = letra.BOTAO * um.linhas
      end
      if deitadas[um.em] then                                -- lado a lado: vale a coisa mais alta
        alturas[um.em] = math.max(alturas[um.em], 2 * letra.BEIRA + alto)
      else
        alturas[um.em] = alturas[um.em] + alto + letra.VAO
      end
    end
  end
  return alturas
end

-- ---- os idiomas ----
-- Um idioma da demo: `diz("@jogo.vez|Ana")` é o texto como aparece. `ditas` guarda cada chave usada, para o teste cobrar que nenhuma ficou de fora.
function letra.idioma(codigo)
  local chaves, ditas = {["opcoes.titulo"] = codigo == "en" and "Options" or "Opções", ["opcoes.voltar"] = codigo == "en" and "Back" or "Voltar"}, {}
  for linha in ler_texto("idiomas/" .. codigo .. ".idioma.toml"):gmatch("[^\n]+") do
    local chave, valor = linha:match('^([%w_]+%.[%w_]+) = "(.*)"$')
    if chave then chaves[chave] = valor end
  end
  local idioma = {ditas = ditas}
  function idioma.texto(chave, ...)
    local partes = {...}
    ditas[chave] = true
    return ((chaves[chave] or error("não há o texto " .. chave .. " em " .. codigo, 0)):gsub("{(%d)}", function(qual) return tostring(partes[tonumber(qual)]) end))
  end
  function idioma.diz(escrito)
    if escrito:sub(1, 1) ~= "@" then return escrito end
    local partes = {}
    for parte in (escrito:sub(2) .. "|"):gmatch("([^|]*)|") do partes[#partes + 1] = parte end
    return idioma.texto(table.unpack(partes))
  end
  function idioma.falta()                                    -- as chaves que nenhuma tela mostrou
    local faltam = {}
    for chave in pairs(chaves) do if not ditas[chave] then faltam[#faltam + 1] = chave end end
    table.sort(faltam)
    return table.concat(faltam, ", ")
  end
  return idioma
end

return letra
