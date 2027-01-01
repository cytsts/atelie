-- SPDX-License-Identifier: MIT
-- Um motor de mentira: o que scripts/jogo.lua chama, sem tela, para os testes jogarem por ela. Igual em demos/damas e em demos/xadrez.
-- Como no motor: com uma tela que prende aberta, não há passos; a conta ao lado demora, e a cancelada não responde; e a peça que não existe é erro.
local motor = {texto = {}, escritos = {}}
local pecas, telas, campos, andando, contas, apertadas        -- vazios até a primeira partida
local guardado = {}
local proximo, ponto, antes = 0, nil, nil

local function numero() proximo = proximo + 1 return proximo end
local function peca(nome) return pecas[nome] or error("não há a peça " .. tostring(nome), 0) end

-- Abre uma partida guardada. O motor abriria a cena do zero; aqui o script é o mesmo, e antes se espera tudo parar.
function motor.abre(partida)
  if pecas then
    telas = {"placar"}
    motor.larga()
    motor.passos(200)
    telas = {}
  else
    pecas, telas, campos, andando, contas, apertadas = {}, {}, {}, {}, {}, {}
  end
  if partida then guardado[0] = partida end
  comeco()
end
function motor.guardada(espaco) return guardado[espaco or 0] end
function motor.campo(nome, campo) return campos[nome .. "." .. campo] end
function motor.aberta(nome) for _, uma in ipairs(telas) do if uma == nome then return true end end return false end
function motor.presa() return telas[#telas] ~= "placar" and telas[#telas] or nil end  -- a tela de cima, se prende

-- Tudo o que está na mesa, com a imagem e o lugar; `inteira` é falso se está apagada, mesmo que só um pouco.
function motor.pecas()
  local lista = {}
  for _, uma in pairs(pecas) do
    lista[#lista + 1] = {imagem = uma["imagem.arquivo"], em = uma.em, inteira = (uma["imagem.opacidade"] or 1) == 1}
  end
  return lista
end

-- ---- o que o script chama ----
function criar(o_que) local nome = "peca-" .. numero() pecas[nome] = {em = type(o_que) == "table" and o_que.em or {0, 0}} return nome end
function apagar(nome) peca(nome) pecas[nome] = nil end
function mudar(nome, campo, valor) peca(nome)[campo] = valor end
function mover(nome, em) peca(nome).em = em end
function girar(nome) peca(nome) end
local function movimento(como)
  local nome = numero()
  peca(como.peca)
  andando[#andando + 1] = {nome = nome, como = como, falta = math.ceil((como.segundos or 0.2) * 60)}
  return nome
end
deslizar, opacidade, crescer = movimento, movimento, movimento
function apressar_movimento() for _, um in ipairs(andando) do um.falta = 0 end end
function poeira() end
function tocar() end
function abrir_tela(nome) fechar_tela(nome) telas[#telas + 1] = nome end
function fechar_tela(nome) for i, uma in ipairs(telas) do if uma == nome then table.remove(telas, i) return true end end return false end
function mudar_na_tela(nome, campo, valor)
  if type(valor) == "string" and not utf8.len(valor) then error("o texto não é UTF-8", 0) end
  campos[nome .. "." .. campo] = valor
end
function guardar(valor, espaco) guardado[espaco or 0] = valor end
function recuperar(espaco) return guardado[espaco or 0] end
function ler_texto(arquivo) return motor.texto[arquivo] or error("ler_texto: " .. arquivo .. ": não existe", 0) end
function dizer(texto) motor.escritos[#motor.escritos + 1] = tostring(texto) end
function dedo() return ponto end
function soltou() return not ponto and antes ~= nil end
function cursor() end
function acao() return 0 end
function apertou(nome) return apertadas[nome] end
function sortear(de, ate) return math.random(de, ate) end
function pensar(funcao, entrada, pronto) local nome = numero() contas[nome] = {funcao = funcao, entrada = entrada, pronto = pronto, falta = math.random(1, 50)} return nome end
function cancelar(nome) contas[nome] = nil end

-- ---- o tempo e a pessoa ----
local function movimentos()
  local ficam, chegaram, vivos = {}, {}, {}
  for _, um in ipairs(andando) do vivos[um.nome] = true end
  for _, um in ipairs(andando) do
    if vivos[um.como.depois] then                            -- espera o outro chegar
      ficam[#ficam + 1] = um
    elseif um.falta > 0 then
      um.falta, ficam[#ficam + 1] = um.falta - 1, um
    else
      chegaram[#chegaram + 1] = um
    end
  end
  andando = ficam
  for _, um in ipairs(chegaram) do
    local uma = pecas[um.como.peca]
    if uma and um.como.em then uma.em = um.como.em end
    if uma and um.como.quanto then uma["imagem.opacidade"] = um.como.quanto end
    _G[um.como.aviso](um.como.peca)
  end
end

function motor.passos(quantos)
  for _ = 1, quantos or 1 do
    if motor.presa() then return end
    movimentos()
    for nome, conta in pairs(contas) do
      conta.falta = conta.falta - 1
      if conta.falta <= 0 then
        contas[nome] = nil
        coroutine.yield()                                    -- a conta tem o teto dela, à parte
        local certo = _G[conta.funcao](conta.entrada)
        coroutine.yield()
        conta.pronto(certo)
      end
    end
    passo(1 / 60)
    antes, apertadas = ponto, {}
    if restam() < 400000 then coroutine.yield() end
  end
end
function motor.dedo(em) ponto = em end
function motor.toca(em) ponto = em motor.passos(2) ponto = nil motor.passos(2) end
function motor.arrasta(de, para)
  ponto = de motor.passos(2)
  for i = 1, 4 do ponto = {de[1] + (para[1] - de[1]) * i / 4, de[2] + (para[2] - de[2]) * i / 4} motor.passos(1) end
  ponto = nil motor.passos(2)
end
function motor.aperta(nome) if not motor.presa() then apertadas[nome] = true motor.passos(1) end end

-- ---- a mão, um passo de cada vez ----
-- motor.gesto põe na fila um toque, sem `para`, ou um arrasto. Cada motor.mexe faz uma coisa só: encosta, anda um pouco, ou solta; entre uma e outra, o teste faz o que quiser.
local gestos, agora = {}, nil
function motor.anda() return #andando > 0 end                -- alguma peça se mexe?
function motor.marcada(imagem)
  for _, uma in pairs(pecas) do if uma["imagem.arquivo"] == imagem then return true end end
  return false
end
function motor.gesto(de, para) gestos[#gestos + 1] = {de = de, para = para or de, partes = math.random(2, 6), feitas = 0} end
function motor.larga() gestos, agora, ponto = {}, nil, nil end
function motor.parada() return not agora and #gestos == 0 end
function motor.mexe()
  if motor.presa() then return end
  if not agora then
    agora = table.remove(gestos, 1)
    if not agora then motor.passos(1) return end
    ponto = agora.de
    local andava = motor.anda()
    motor.passos(1)
    agora.apressou = andava and motor.anda()                 -- encostou com a peça no ar
  elseif agora.feitas < agora.partes then
    agora.feitas = agora.feitas + 1
    local quanto = agora.feitas / agora.partes
    ponto = {agora.de[1] + (agora.para[1] - agora.de[1]) * quanto, agora.de[2] + (agora.para[2] - agora.de[2]) * quanto}
    motor.passos(1)
  else
    local quieto, apressou = not motor.anda() and not motor.marcada("arte/escolhida.png"), agora.apressou
    agora, ponto = nil, nil
    motor.passos(1)
    if quieto and apressou and motor.marcada("arte/escolhida.png") then error("o toque que apressou a peça também escolheu outra", 0) end
  end
end

-- O botão de uma tela, como a pessoa o aperta: só se está aberta e ativo. A pausa de comum/pausa.lua está aqui.
function motor.botao(nome, tela)
  if telas[#telas] ~= tela and not (tela == "placar" and not motor.presa()) then error("a tela " .. tela .. " não está em cima: " .. table.concat(telas, ", "), 0) end
  if campos[nome .. ".ativo"] == false then return false end
  if nome == "pausar" then abrir_tela("pausa") elseif nome == "seguir" then fechar_tela("pausa") end
  acionou(nome, true, tela)
  return true
end
return motor
