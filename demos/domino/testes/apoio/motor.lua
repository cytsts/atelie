-- SPDX-License-Identifier: MIT
-- Um motor de mentira: o que scripts/jogo.lua chama, sem tela, para os testes jogarem por ela. Igual em demos/domino e em demos/pong.
-- Como no motor: com uma tela que prende aberta não há passos; a conta ao lado demora, e some quando a cena fecha; a peça que não existe é erro; e o que se guarda é cópia.
local motor = {entradas = {}, idioma = nil, janela = {1280, 720}}  -- `idioma`, de letra.lua: sem ele, `texto` devolve a chave
local pecas, telas, campos, andando, contas, apertadas, seguradas, proxima_cena
local dedos, antes, rato = {}, {}, nil
local guardado
local proximo = 0

local function numero() proximo = proximo + 1 return proximo end
local function peca(nome) return pecas[nome] or error("não há a peça " .. tostring(nome), 0) end
local function copia(valor)
  if type(valor) ~= "table" then return valor end
  local outra = {}
  for nome, um in pairs(valor) do outra[nome] = copia(um) end
  return outra
end

-- ---- abrir, e o que o teste pergunta ----
-- O incluir de verdade roda cada arquivo uma vez só. A cena nova começa com tudo limpo, e por isso o que tem memória se abre de novo.
local incluir_de_verdade = incluir
function incluir(arquivo, ...)
  if not arquivo:find("^scripts/") and arquivo ~= "comum/mesa.lua" then return incluir_de_verdade(arquivo, ...) end
  return assert(load(ler_texto(arquivo), "@" .. arquivo))()
end

-- Abre a cena do jogo do zero, com o que está guardado ou com `partida`: é também sair e reabrir, em qualquer passo.
function motor.abre(partida)
  if partida then guardado = copia(partida) end
  pecas, telas, campos, andando, contas, apertadas, seguradas, dedos, antes, rato, proxima_cena = {}, {}, {}, {}, {}, {}, {}, {}, {}, nil, nil
  incluir("scripts/jogo.lua")
  comeco()
end
function motor.guardada() return copia(guardado) end
function motor.campo(nome, campo, tela) return campos[tela .. "/" .. nome .. "." .. campo] end
function motor.pecas() return pecas end
function motor.presa() return telas[#telas] ~= "placar" and telas[#telas] or nil end  -- a tela de cima, se prende

-- ---- o que o script chama ----
function criar(como) local nome = type(como) == "table" and como.numero or "peca-" .. numero() pecas[nome] = {em = type(como) == "table" and como.em or {0, 0}, giro = 0} return nome end
function apagar(nome) peca(nome) pecas[nome] = nil end
function mudar(nome, campo, valor) peca(nome)[campo] = valor end
function ler(nome, campo) local uma = peca(nome) return campo == "lugar.em" and {uma.em[1], uma.em[2]} or campo == "lugar.giro" and uma.giro or uma[campo] end
function mover(nome, em) peca(nome).em = {em[1], em[2]} end
function girar(nome, giro) peca(nome).giro = giro end
function escalar(nome) peca(nome) end
local function movimento(o_que)
  return function(como, para, segundos)
    if type(como) ~= "table" then como = {peca = como, segundos = segundos, [o_que] = para} end
    peca(como.peca)
    local nome = numero()
    andando[#andando + 1] = {nome = nome, como = como, falta = math.ceil((como.segundos or 0.2) * 60)}
    return nome
  end
end
deslizar, rodar, opacidade, crescer = movimento("em"), movimento("giro"), movimento("quanto"), movimento("escala")
function apressar_movimento() for _, um in ipairs(andando) do um.falta = 0 end end
function poeira() end
function tremer() end
function tocar() end
function dizer() end
function opcao(nome) return nome ~= "efeitos.reduzido" end
function texto(chave, ...) return motor.idioma and motor.idioma.texto(chave, ...) or table.concat({chave, ...}, "|") end
function abrir_tela(nome) fechar_tela(nome) telas[#telas + 1] = nome end
function fechar_tela(nome) for i, uma in ipairs(telas) do if uma == nome then table.remove(telas, i) return true end end return false end
function mudar_na_tela(nome, campo, valor, tela) campos[tela .. "/" .. nome .. "." .. campo] = valor end
function abrir(cena) proxima_cena = cena end
function guardar(valor) guardado = copia(valor) end
function recuperar() return copia(guardado) end
function dedo(qual) return dedos[qual or 1] end
function soltou(qual) return not dedos[qual or 1] and antes[qual or 1] ~= nil end
function cursor() return rato or dedos[1] end
function janela() return copia(motor.janela) end
-- A conta do motor: a tela tem 1920 por 1080 medidas, e a linha de 72 nunca fica com menos de 9 mm. `mm`: quantos pontos da janela num milímetro.
function motor.medida(largura, altura, mm) return math.max(math.min(largura / 1920, altura / 1080), 9 * (mm or 96 / 25.4) / 72) end
function medida_da_tela() return motor.medida(motor.janela[1], motor.janela[2]) end
function acao(nome) return seguradas[nome] or 0 end
function apertou(nome) return apertadas[nome] or false end
function sortear(de, ate) return math.random(de, ate) end
function pensar(funcao, entrada, pronto)
  local nome = numero()
  motor.entradas[#motor.entradas + 1] = copia(entrada)
  contas[nome] = {funcao = funcao, entrada = copia(entrada), pronto = pronto, falta = math.random(1, 50)}
  return nome
end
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
    if uma and um.como.giro then uma.giro = um.como.giro end
    if um.como.aviso then _G[um.como.aviso](um.como.peca) end
  end
end

function motor.passos(quantos)
  for _ = 1, quantos or 1 do
    if motor.presa() or proxima_cena then return end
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
    antes, apertadas = copia(dedos), {}
    if restam() < 400000 then coroutine.yield() end
  end
end
function motor.dedo(em, qual) dedos[qual or 1] = em end
function motor.rato(em, apertado) rato, dedos[1] = em, apertado and em or nil end  -- o mouse apertado também é um dedo; por cima de um botão ele some: motor.rato(nil)
function motor.segura(nome, quanto) seguradas[nome] = quanto end
function motor.toca(em) dedos[1] = em motor.passos(2) dedos[1] = nil motor.passos(2) end
function motor.aperta(nome) if not motor.presa() then apertadas[nome] = true motor.passos(1) end end

-- O botão de uma tela, como a pessoa o aperta: só se ela está em cima. O que comum/pausa.lua faz está aqui; `menu` é sair, e volta-se com motor.abre().
function motor.botao(nome, tela)
  if telas[#telas] ~= tela then error("a tela " .. tela .. " não está em cima: " .. table.concat(telas, ", "), 0) end
  if nome == "pausar" then
    if pausa then pausa() end
    abrir_tela("pausa")
  elseif nome == "seguir" then
    fechar_tela("pausa")
  end
  if acionou then acionou(nome, true, tela) end
  if proxima_cena then motor.abre() end
end
return motor
