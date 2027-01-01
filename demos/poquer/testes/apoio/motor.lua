-- SPDX-License-Identifier: MIT
-- Um jogador de mentira: as funções do motor que a tela chama, sem desenhar nada. Assim um teste joga scripts/jogo.lua inteiro e olha cada carta na mesa.
-- Igual no truco e no pôquer.
--
--   local motor = incluir("testes/apoio/motor.lua")(partida, sementes)    a partida guardada, e quem sorteia
--   motor.passo()        um passo do jogo; todo movimento acaba no seguinte. Com uma tela que prende aberta, nada anda, como no motor
--   motor.escolhe(nome)  a pessoa escolhe este lugar da mesa no passo que vem
--   motor.cartas()       {peça, folha = {x, y, largura, altura}, opacidade} de cada carta que aparece
--   motor.difere(outro, ate)   a primeira peça que aparece num motor e não no outro, com `imagem.ordem` menor que `ate`; nada, se a imagem é a mesma
--   motor.fecha()        larga tudo o que este motor guarda: quem abre centenas deles num teste só fecha cada um, ou a memória do script acaba
--   motor.escritos       as chaves de texto que a cena já escreveu
return function(partida, sorteia)
  local motor = {pecas = {}, telas = {}, lugares = {}, pensadas = {}, textos = {}, escritos = {}}
  local fora, avisos, numero, movimento, escolhido = {}, {}, 0, 0, nil

  local function copia(valor)
    if type(valor) ~= "table" then return valor end
    local nova = {}
    for chave, dentro in pairs(valor) do nova[chave] = copia(dentro) end
    return nova
  end
  motor.guardada = copia(partida)

  for _, nome in ipairs{"ipairs", "pairs", "math", "table", "string", "utf8", "error", "assert", "tostring", "tonumber", "type", "select", "pcall", "setmetatable", "next", "load", "dizer"} do fora[nome] = _ENV[nome] end
  setmetatable(fora, {__index = function(_, nome) if nome ~= "passo" then error("a tela usou " .. nome .. ", que não está aqui", 2) end end})
  fora.incluir = function(arquivo)                           -- regras e dados são os mesmos para todos; a tela, uma de cada motor
    if arquivo:match("^regras/") or arquivo:match("^arte/") then return incluir(arquivo) end
    return incluir(arquivo, fora)
  end

  local function peca(qual) return motor.pecas[qual] or error("não há a peça " .. tostring(qual), 3) end
  function fora.criar(como)
    if type(como) == "string" then como = {nome = como} end
    numero = numero + 1
    local qual = como.numero or "peca-" .. numero
    motor.pecas[qual] = {pai = como.pai, nome = como.nome, em = como.em or {0, 0}, giro = 0, escala = 1}
    return qual
  end
  function fora.apagar(qual)
    peca(qual)
    motor.pecas[qual] = nil
    for outra, como in pairs(motor.pecas) do if como.pai == qual then motor.pecas[outra] = nil end end
  end
  function fora.mudar(qual, campo, valor) peca(qual)[campo] = valor end
  function fora.girar(qual, giro) peca(qual).giro = giro end
  function fora.escalar(qual, escala) peca(qual).escala = escala end
  function fora.mover(qual, em) peca(qual).em = em end

  local function anda(campo, de)                             -- o movimento já está no fim; só o aviso espera
    return function(como)
      peca(como.peca)
      if campo then motor.pecas[como.peca][campo] = como[de] end
      if como.aviso then avisos[#avisos + 1] = {como.aviso, como.peca} end
      movimento = movimento + 1
      return movimento
    end
  end
  fora.deslizar, fora.rodar, fora.crescer, fora.opacidade = anda("em", "em"), anda("giro", "giro"), anda("escala", "escala"), anda("imagem.opacidade", "quanto")
  fora.virar = anda("imagem.pedaco", "pedaco")
  function fora.apressar_movimento() end

  function fora.abrir_tela(nome) motor.telas[#motor.telas + 1] = nome end
  function fora.fechar_tela(nome)
    for i, uma in ipairs(motor.telas) do if uma == nome then table.remove(motor.telas, i) return true end end
  end
  function fora.mudar_na_tela(nome, campo, valor, tela) motor.textos[tela .. "." .. nome .. "." .. campo] = valor end
  function fora.texto(chave, ...)
    motor.escritos[chave] = true
    return table.concat({chave, ...}, " ")
  end
  function fora.tocar() end
  function fora.apertou() return false end
  function fora.acao() return 0 end
  function fora.dedo() end
  function fora.soltou() return false end
  function fora.cursor() end
  function fora.sortear(de, ate, nome)
    assert(de >= -1e15 and ate <= 1e15, "sortear passa do limite do motor")
    return sorteia(de, ate, nome)
  end
  function fora.recuperar() return copia(motor.guardada) end
  function fora.guardar(nova) motor.guardada = copia(nova) end
  function fora.pensar(funcao, entrada, depois)
    motor.pensadas[#motor.pensadas + 1] = copia(entrada)
    if motor.ao_pensar then motor.ao_pensar(copia(entrada)) end
    local resposta = fora[funcao](copia(entrada))
    avisos[#avisos + 1] = {function() depois(resposta) end}
    return 1
  end

  fora.incluir("scripts/jogo.lua")
  local mesa = fora.incluir("comum/mesa.lua")
  local lugares, passo = mesa.lugares, mesa.passo
  function mesa.lugares(lista)
    motor.lugares = lista
    lugares(lista)
  end
  function mesa.passo(segundos)
    passo(segundos)
    local qual = not mesa.ocupada() and escolhido or nil
    if qual then escolhido = nil end
    return qual
  end
  function motor.ocupada() return mesa.ocupada() end
  function motor.escolhe(nome) escolhido = nome end
  function motor.passo()
    local tela = motor.telas[#motor.telas]
    if tela and tela ~= "placar" then return end
    local agora = avisos
    avisos = {}
    for _, um in ipairs(agora) do
      if type(um[1]) == "function" then um[1]() else fora[um[1]](um[2]) end
    end
    fora.passo(0.6)
  end
  function motor.acionou(nome, tela) fora.acionou(nome, true, tela) end
  function motor.cartas()
    local lista = {}
    for qual, como in pairs(motor.pecas) do
      if como["imagem.arquivo"] == "arte/baralho.png" and como["imagem.visivel"] ~= false then lista[#lista + 1] = {peca = qual, folha = como["imagem.pedaco"], opacidade = como["imagem.opacidade"] or 1} end
    end
    return lista
  end
  function motor.retrato(ate)                                -- cada peça que aparece, numa linha
    local lista = {}
    local function escrito(valor)
      if type(valor) ~= "table" then return type(valor) == "number" and ("%.2f"):format(valor) or tostring(valor) end
      local partes = {}
      for i, dentro in ipairs(valor) do partes[i] = escrito(dentro) end
      return table.concat(partes, ",")
    end
    for _, como in pairs(motor.pecas) do
      if como["imagem.arquivo"] and como["imagem.visivel"] ~= false and como["imagem.opacidade"] ~= 0 and como["imagem.ordem"] < ate then
        local pai = motor.pecas[como.pai] or {em = {0, 0}}
        local escala = type(como.escala) == "table" and como.escala or {como.escala, como.escala}
        lista[#lista + 1] = table.concat({como["imagem.arquivo"], escrito(como["imagem.pedaco"]), escrito{como.em[1] + pai.em[1], como.em[2] + pai.em[2]}, escrito(como.giro),
          escrito(escala), escrito(como["imagem.tamanho"]), escrito(como["imagem.ordem"]), escrito(como["imagem.cor"] or {1, 1, 1}), escrito(como["imagem.opacidade"] or 1)}, " ")
      end
    end
    table.sort(lista)
    return lista
  end
  function motor.difere(outro, ate)
    local daqui, de_la = motor.retrato(ate), outro.retrato(ate)
    for i = 1, math.max(#daqui, #de_la) do
      if daqui[i] ~= de_la[i] then return (daqui[i] or "nada") .. " / " .. (de_la[i] or "nada") end
    end
  end
  function motor.fecha()
    local cartas = fora.incluir("scripts/cartas.lua")
    motor.pecas, motor.lugares, motor.pensadas, avisos = {}, {}, {}, {}
    for _, tudo in ipairs{fora, mesa, cartas} do for nome in pairs(tudo) do tudo[nome] = nil end end
  end
  motor.copia = copia
  fora.comeco()
  return motor
end
