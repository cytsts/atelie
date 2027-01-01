-- SPDX-License-Identifier: MIT
-- Um jogador de mentira: as funções do motor que a tela chama, sem desenhar nada. Assim um teste joga scripts/jogo.lua inteiro e olha cada carta na mesa.
-- Igual no truco e no pôquer.
--
--   local motor = incluir("testes/apoio/motor.lua")(partida, sementes)    a partida guardada, e quem sorteia
--   motor.passo()        um passo do jogo; todo movimento acaba no seguinte
--   motor.escolhe(nome)  a pessoa escolhe este lugar da mesa no passo que vem
--   motor.cartas()       {peça, folha = {x, y, largura, altura}, opacidade} de cada carta que aparece
return function(partida, sorteia)
  local motor = {pecas = {}, telas = {}, lugares = {}, pensadas = {}, textos = {}}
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
  fora.incluir = function(arquivo) return incluir(arquivo, fora) end

  local function peca(qual) return motor.pecas[qual] or error("não há a peça " .. tostring(qual), 3) end
  function fora.criar(como)
    if type(como) == "string" then como = {nome = como} end
    numero = numero + 1
    local qual = como.numero or "peca-" .. numero
    motor.pecas[qual] = {pai = como.pai, nome = como.nome}
    return qual
  end
  function fora.apagar(qual)
    peca(qual)
    motor.pecas[qual] = nil
    for outra, como in pairs(motor.pecas) do if como.pai == qual then motor.pecas[outra] = nil end end
  end
  function fora.mudar(qual, campo, valor) peca(qual)[campo] = valor end
  function fora.girar(qual) peca(qual) end
  function fora.escalar(qual) peca(qual) end
  function fora.mover(qual) peca(qual) end

  local function anda(campo, de)
    return function(como)
      peca(como.peca)
      if campo then motor.pecas[como.peca][campo] = como[de] end
      if como.aviso then avisos[#avisos + 1] = {como.aviso, como.peca} end
      movimento = movimento + 1
      return movimento
    end
  end
  fora.deslizar, fora.rodar, fora.crescer, fora.opacidade = anda(), anda(), anda(), anda("imagem.opacidade", "quanto")
  fora.virar = anda("imagem.pedaco", "pedaco")
  function fora.apressar_movimento() end

  function fora.abrir_tela(nome) motor.telas[#motor.telas + 1] = nome end
  function fora.fechar_tela(nome)
    for i, uma in ipairs(motor.telas) do if uma == nome then table.remove(motor.telas, i) return true end end
  end
  function fora.mudar_na_tela(nome, campo, valor, tela) motor.textos[tela .. "." .. nome .. "." .. campo] = valor end
  function fora.texto(chave, ...) return table.concat({chave, ...}, " ") end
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
  fora.comeco()
  return motor
end
