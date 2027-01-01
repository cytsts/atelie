-- SPDX-License-Identifier: MIT
-- A tela sem janela: o jogador é de mentira, e o que anda chega em oito passos, ou no seguinte, se apressado. Confere o que se faz com o dedo e com as teclas.
local help = incluir("testes/apoio/comum.lua")
local rules, same = help.rules, help.same

-- A tela aberta numa partida guardada. `mundo` tem o dedo, as teclas, os textos e as telas abertas.
local function abre(partida)
  local mundo = {relogio = 0, abertas = {}, textos = {}, teclas = {}, avisos = {}, pecas = {}, conta = 0}
  local nada = function() end
  local env = {math = math, table = table, ipairs = ipairs, pairs = pairs, tostring = tostring, error = error, sortear = function() return 5 end}
  env._G = env
  env.incluir = function(arquivo) return incluir(arquivo, env) end
  env.criar = function(como) mundo.conta = mundo.conta + 1 mundo.pecas[mundo.conta] = {em = como.em} return mundo.conta end
  env.mudar = function(peca, campo, valor) assert(mundo.pecas[peca], "peça apagada")[campo] = valor end
  env.apagar = function(peca) assert(mundo.pecas[peca], "peça apagada duas vezes") mundo.pecas[peca] = nil end
  env.girar, env.tocar, env.cancelar, env.dizer = nada, nada, nada, error
  local function avisa(nome) mundo.avisos[#mundo.avisos + 1] = {nome = nome, quando = mundo.relogio + 8} end
  env.apressar_movimento = function()
    for _, aviso in ipairs(mundo.avisos) do aviso.quando = 0 end
  end
  env.deslizar = function(como) mundo.pecas[como.peca].em = como.em avisa(como.aviso) end
  env.crescer = function(como) assert(mundo.pecas[como.peca]) avisa(como.aviso) end
  env.abrir_tela = function(nome) mundo.abertas[nome] = true end
  env.fechar_tela = function(nome) mundo.abertas[nome] = nil end
  env.mudar_na_tela = function(nome, campo, valor, tela) mundo.textos[tela .. "." .. nome .. "." .. campo] = valor end
  env.acao = function() return 0 end
  env.apertou = function(nome) return mundo.teclas[nome] or false end
  env.dedo = function() return mundo.dedo end
  env.soltou = function() return mundo.soltou or false end
  env.cursor = nada
  env.guardar = guardar
  env.recuperar = recuperar
  assert(not guardar(partida))
  incluir("scripts/jogo.lua", env)
  env.comeco()

  local function parado()                                     -- com uma tela que prende aberta, o jogador não dá passo nem move nada
    for nome in pairs(mundo.abertas) do
      if not ler_texto("telas/" .. nome .. ".tela.toml"):find("\nprende = false\n", 1, true) then return true end
    end
  end
  function mundo.passos(quantos)
    for _ = 1, quantos do
      if parado() then return end
      local avisos = mundo.avisos
      mundo.avisos, mundo.relogio = {}, mundo.relogio + 1
      for _, aviso in ipairs(avisos) do
        if aviso.quando <= mundo.relogio then env[aviso.nome]() else mundo.avisos[#mundo.avisos + 1] = aviso end
      end
      env.passo(1 / 60)
      mundo.teclas, mundo.soltou = {}, false
    end
  end
  function mundo.tecla(nome) mundo.teclas[nome] = true mundo.passos(1) end
  function mundo.arrasta(...)                                -- os pontos por onde o dedo passa
    for _, ponto in ipairs({...}) do mundo.dedo = ponto mundo.passos(1) end
    mundo.dedo, mundo.soltou = nil, true
    mundo.passos(1)
  end
  function mundo.aciona(nome, tela) env.acionou(nome, true, tela) mundo.passos(20) end
  -- O que se vê na mesa: a imagem que está em cada casa.
  function mundo.mesa()
    local casas = {}
    for casa = 1, 16 do casas[casa] = 0 end
    for _, peca in pairs(mundo.pecas) do
      local valor = (peca["imagem.arquivo"] or ""):match("peca%-(%d+)")
      if valor then
        local casa = math.tointeger((peca.em[2] / 154 + 1.5) * 4 + peca.em[1] / 154 + 2.5)
        assert(casa and casas[casa] == 0, "duas peças na mesma casa, ou uma fora do lugar")
        casas[casa] = math.tointeger(valor)
      end
    end
    return casas
  end
  return mundo
end

local function guardada(casas, pontos, recorde) return {jogo = help.at(casas, pontos, recorde), sempre = {recorde = recorde}} end
local DUAS = {0, 2, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}

teste("o dedo, as setas e a partida guardada dão a mesma mesa que as regras", function()
  for lado, caminho in pairs({left = {{0, 0}, {-50, 5}}, right = {{0, 0}, {50, 5}}, down = {{0, 0}, {5, 50}}}) do
    local mundo = abre(guardada(DUAS))
    local certo = rules.slide(help.at(DUAS), lado)
    mundo.arrasta(table.unpack(caminho))
    mundo.passos(20)
    same(recuperar().jogo.cells, certo.cells, lado)
    same(mundo.mesa(), certo.cells, lado .. ", o que se vê")
    local tecla = abre(guardada(DUAS))
    tecla.tecla(({left = "esquerda", right = "direita", down = "baixo"})[lado])
    tecla.passos(20)
    same(tecla.mesa(), certo.cells, lado .. ", pela seta")
  end
end)

teste("um gesto vale um lance só, e o curto, só ao soltar", function()
  local mundo = abre(guardada(DUAS))
  mundo.arrasta({0, 0}, {-60, 0}, {-120, 0}, {-120, 90}, {-120, 200})
  mundo.passos(20)
  same(#recuperar().jogo.past, 1, "o gesto comprido")
  mundo.arrasta({0, 0}, {0, 20})
  mundo.passos(20)
  same(#recuperar().jogo.past, 2, "o gesto curto")
  mundo.arrasta({0, 0}, {5, 5})
  mundo.passos(20)
  same(#recuperar().jogo.past, 2, "um toque parado")
end)

teste("quem pede depressa não perde o lance, e a mesa que se vê é a das regras", function()
  local mundo = abre(guardada(DUAS))
  local jogo = help.at(DUAS)
  for _ = 1, 10 do                                           -- uma tecla a cada seis passos: dez por segundo
    for _, par in ipairs({{"esquerda", "left"}, {"baixo", "down"}, {"direita", "right"}, {"cima", "up"}}) do
      mundo.tecla(par[1])
      mundo.passos(5)
      jogo = rules.slide(jogo, par[2]) or jogo
    end
  end
  mundo.passos(20)
  same(mundo.mesa(), jogo.cells)
end)

teste("três teclas em três passos valem as três, em ordem", function()
  local mundo = abre(guardada(DUAS))
  local jogo = help.at(DUAS)
  for _, par in ipairs({{"esquerda", "left"}, {"baixo", "down"}, {"direita", "right"}}) do
    mundo.tecla(par[1])
    jogo = assert(rules.slide(jogo, par[2]))
  end
  mundo.passos(30)
  same(recuperar().jogo, jogo)
end)

teste("a seta que o arrasto manda não conta, e a tecla logo depois dele conta", function()
  local mundo = abre(guardada(DUAS))
  mundo.teclas.baixo = true
  mundo.dedo = {0, 0}
  mundo.passos(1)
  mundo.dedo = {-60, 30}
  mundo.passos(1)
  mundo.dedo, mundo.soltou, mundo.teclas.baixo = nil, true, true
  mundo.passos(1)
  mundo.tecla("baixo")
  mundo.passos(30)
  same(recuperar().jogo, rules.slide(rules.slide(help.at(DUAS), "left"), "down"))
end)

teste("desfazer devolve mesa, pontos, recorde e sorteio, também no que se vê", function()
  local mundo = abre(guardada(DUAS, 100, 100))
  local antes = recuperar().jogo
  mundo.tecla("esquerda")
  mundo.passos(20)
  same({recuperar().jogo.score, recuperar().sempre.recorde, mundo.textos["placar.recorde.texto"]}, {104, 104, "104"})
  mundo.tecla("voltar")
  mundo.passos(20)
  same(recuperar().jogo, antes)
  same({mundo.mesa(), mundo.textos["placar.pontos.texto"], mundo.textos["placar.recorde.texto"]}, {DUAS, "100", "100"})
end)

teste("o recorde passa para a partida seguinte", function()
  abre({sempre = {recorde = 640}})
  same({recuperar().jogo.best, recuperar().jogo.score, recuperar().sempre.recorde}, {640, 0, 640})
end)

teste("ganhar abre a tela uma vez, e dá para seguir", function()
  local mundo = abre(guardada({1024, 1024, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}))
  mundo.tecla("esquerda")
  mundo.passos(20)
  assert(mundo.abertas.venceu and not recuperar().acabou, "não disse que ganhou")
  mundo = abre(recuperar())                                  -- fechou o jogo ali: a tela volta
  mundo.passos(2)
  assert(mundo.abertas.venceu, "reabriu sem a tela de quem ganhou")
  mundo.aciona("continuar", "venceu")
  assert(not mundo.abertas.venceu and mundo.abertas.placar and not mundo.abertas.fim and not recuperar().venceu)
  mundo.tecla("baixo")
  mundo.passos(20)
  assert(not mundo.abertas.venceu and #recuperar().jogo.past == 2, "não seguiu")
end)

teste("Esc e Start, na tela que prende, pausam, e não decidem nada", function()
  local texto = ler_texto("telas/venceu.tela.toml")
  assert(texto:find('\nvolta = "pausar"\n', 1, true) and texto:find("\n[pausar]\n", 1, true))
end)

teste("a mesa cheia acaba, e desfazer ali volta ao jogo", function()
  local quase = {2, 4, 8, 16, 4, 8, 16, 32, 8, 16, 32, 64, 0, 128, 256, 512}   -- a peça nova fecha a mesa
  local mundo = abre(guardada(quase))
  mundo.tecla("esquerda")
  mundo.passos(20)
  same({recuperar().acabou, mundo.abertas}, {true, {fim = true}}, "não acabou")
  mundo.aciona("desfazer", "fim")
  same({recuperar().acabou, mundo.abertas}, {false, {placar = true}}, "não voltou")
  same(mundo.mesa(), quase)
  mundo.tecla("esquerda")
  mundo.passos(20)
  same({recuperar().acabou, mundo.abertas}, {true, {fim = true}}, "depois de desfazer, não seguiu")
end)
