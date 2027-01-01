-- SPDX-License-Identifier: MIT
-- O menu de toda demo: continuar, jogar, opções e sair. É o script da cena cenas/menu.cena.toml. Igual em todas: não mude aqui.
--
-- Uma partida guardada é {jogo, acabou, escolhas, placar, sempre}. `jogo` é o estado, e quem o entende é scripts/jogo.lua; sem ele, começa-se um novo.
-- `escolhas` é o que se marcou em telas/nova.tela.toml, pelo nome da lista. `placar` passa de uma partida para a seguinte, e `sempre`, como o recorde, também pelo menu.
local nova = incluir("comum/partida.lua")
local partida, escolhas = {}, {}
local listas = {}                                            -- o nome de cada lista da tela `nova`; vem do campo menu.escolhas da cena

local function mostra_nivel()                                -- contra outra pessoa, o nível da máquina não aparece
  if not (escolhas.adversario and escolhas.nivel) then return end
  mudar_na_tela("nivel", "visivel", escolhas.adversario == 1, "nova")
  mudar_na_tela("nome-nivel", "visivel", escolhas.adversario == 1, "nova")
end

local function mostra_menu()
  abrir_tela("menu")
  if not partida.jogo or partida.acabou then mudar_na_tela("continuar", "ativo", false) end  -- o foco passa para Jogar
end

local function comecar()
  nova.abre({escolhas = escolhas, sempre = partida.sempre})
end

function comeco()
  listas = ler("cena", "menu.escolhas") or {}
  partida = recuperar() or {}
  for _, nome in ipairs(listas) do                           -- as da última vez; na primeira, as do arquivo da tela
    local antes = partida.escolhas and partida.escolhas[nome]
    if antes then mudar_na_tela(nome, "escolhido", antes, "nova") end
    escolhas[nome] = ler_da_tela(nome, "escolhido", "nova")
  end
  mostra_nivel()
  mostra_menu()
end

function acionou(nome, valor, tela)
  if tela == "nova" and escolhas[nome] then
    escolhas[nome] = valor
    mostra_nivel()
    tocar("som/escolher.wav")
    return
  end
  if tela ~= "menu" and tela ~= "nova" and tela ~= nova.aviso then return end
  tocar("som/clique.wav")
  if nome == "continuar" then
    abrir("cenas/jogo.cena.toml")
  elseif nome == "jogar" then
    if #listas == 0 then comecar() return end
    fechar_tela("menu")
    abrir_tela("nova")
  elseif nome == "comecar" then
    comecar()
  elseif nome == "entendi" then
    fechar_tela(nova.aviso)
  elseif nome == "voltar" then
    fechar_tela("nova")
    mostra_menu()
  elseif nome == "opcoes" then
    abrir_opcoes()
  elseif nome == "sair" then
    fechar_jogo()
  end
end
