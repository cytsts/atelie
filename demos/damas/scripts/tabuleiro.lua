-- SPDX-License-Identifier: MIT
-- O tabuleiro de oito por oito na tela: peças que andam, marcas nas casas, virar para o outro lado, e escolher tocando ou arrastando.
-- Igual em demos/damas e em demos/xadrez: mudou num, copie para o outro. Não conhece regra nenhuma: a casa é um texto, como "c3", e a peça, uma imagem.
--
--   tabuleiro.abre(mesa, virado)                  põe o tabuleiro; virado, as pretas ficam embaixo
--   tabuleiro.confere{c3 = "arte/pedra.png"}      deixa as peças exatamente assim, sem animar
--   tabuleiro.leva("c3", "d4", segundos, depois)  a peça anda, e devolve o movimento; `depois` é o que ela espera
--   tabuleiro.tira("d4", depois)                  a peça some aos poucos; `tabuleiro.desbota` só a apaga um pouco
--   tabuleiro.marca({{"d4", "arte/destino.png", 50}})   o que está marcado agora, com a ordem; `tabuleiro.ultimo` marca o último lance
--   tabuleiro.passo(segundos, arrasta)            o que a pessoa fez: "toca", "pega", "larga" ou "desiste", e a casa
--   tabuleiro.solta()                             esquece o dedo que está na tela, até ele sair: use ao desfazer. A peça que ele levava, `confere` põe no lugar
local tabuleiro = {}

local CASA = 80                                              -- em pontos da cena: metade da que arte/tabuleiro.py pinta
local PECA, ANDANDO, NO_DEDO = 10, 40, 60                    -- a ordem de cada coisa na tela; o último lance vai na 1
local FOLGA = 12                                             -- quanto o dedo anda até ser arrasto, e não toque
local mesa, virado, fundo = nil, false, nil
local nomes, pecas, saindo = {}, {}, {}                      -- as 64 casas; a peça e a imagem de cada uma; as que estão sumindo
local marcas, lances = {}, {}
local toque                                                  -- o dedo na tela: onde começou, e a peça que ele leva; `nada`, se até sair ele não vale mais
for linha = 1, 8 do for coluna = 1, 8 do nomes[#nomes + 1] = string.char(96 + coluna) .. linha end end

function tabuleiro.lugar(casa)
  local x, y = casa:byte(1) - 97 - 3.5, 3.5 - (casa:byte(2) - 49)
  if virado then x, y = -x, -y end
  return {x * CASA, y * CASA}
end

local function casa_em(ponto)
  for _, casa in ipairs(nomes) do
    local em = tabuleiro.lugar(casa)
    if math.abs(ponto[1] - em[1]) <= CASA / 2 and math.abs(ponto[2] - em[2]) <= CASA / 2 then return casa end
  end
end

local function imagem(em, arquivo, ordem)
  local peca = criar{nome = "Peça", em = em}
  mudar(peca, "imagem.arquivo", arquivo)
  mudar(peca, "imagem.lisa", true)
  mudar(peca, "imagem.tamanho", {CASA, CASA})
  mudar(peca, "imagem.ordem", ordem)
  return peca
end

function tabuleiro.solta() if toque then toque = {nada = true} end end

-- ---- o tabuleiro ----
function tabuleiro.abre(a_mesa, do_outro_lado)
  mesa, virado = a_mesa, do_outro_lado
  tabuleiro.solta()
  if not fundo then
    fundo = imagem({0, 0}, "arte/tabuleiro.png", 0)
    mudar(fundo, "imagem.tamanho", {688, 688})
  end
  mudar(fundo, "imagem.arquivo", virado and "arte/tabuleiro-virado.png" or "arte/tabuleiro.png")
  local lista = {}
  for i, casa in ipairs(nomes) do
    local em = tabuleiro.lugar(casa)
    lista[i] = {nome = casa, x = em[1], y = em[2], largura = CASA, altura = CASA}
  end
  mesa.lugares(lista)
end

function tabuleiro.confere(posicao)
  for _, peca in ipairs(saindo) do apagar(peca) end
  saindo = {}
  for _, casa in ipairs(nomes) do
    local uma, quer = pecas[casa], posicao[casa]
    if uma and not quer then
      apagar(uma.peca)
      pecas[casa] = nil
    elseif quer and not uma then
      pecas[casa] = {peca = imagem(tabuleiro.lugar(casa), quer, PECA), imagem = quer}
    elseif quer then
      if uma.imagem ~= quer then mudar(uma.peca, "imagem.arquivo", quer) end
      uma.imagem = quer
      mover(uma.peca, tabuleiro.lugar(casa))
      mudar(uma.peca, "imagem.ordem", PECA)
      mudar(uma.peca, "imagem.opacidade", 1)
    end
  end
end

-- ---- as peças que andam ----
function tabuleiro.leva(de, para, segundos, depois)
  local uma = pecas[de]
  if not uma then return end
  pecas[de] = nil                                            -- em duas linhas: uma volta inteira acaba na casa de onde saiu
  pecas[para] = uma
  mudar(uma.peca, "imagem.ordem", ANDANDO)
  return mesa.anda(deslizar, {peca = uma.peca, em = tabuleiro.lugar(para), segundos = segundos or 0.25, depois = depois})
end

function tabuleiro.tira(casa, depois)
  local uma = pecas[casa]
  if not uma then return end
  pecas[casa], saindo[#saindo + 1] = nil, uma.peca
  mudar(uma.peca, "imagem.ordem", PECA - 1)
  mesa.anda(opacidade, {peca = uma.peca, quanto = 0, segundos = 0.2, depois = depois})
end

function tabuleiro.desbota(casa, depois)
  mesa.anda(opacidade, {peca = pecas[casa].peca, quanto = 0.35, segundos = 0.15, depois = depois})
end

function tabuleiro.volta(casa, arquivo)                      -- ao desfazer: a peça tomada aparece de novo, e pode já andar
  if not pecas[casa] then pecas[casa] = {peca = imagem(tabuleiro.lugar(casa), arquivo, PECA), imagem = arquivo} end
end

function tabuleiro.coroa(casa, arquivo)                      -- a peça vira outra, e se vê
  local uma = pecas[casa]
  uma.imagem = arquivo
  mudar(uma.peca, "imagem.arquivo", arquivo)
  mudar(uma.peca, "lugar.escala", {1.7, 1.7})
  mesa.anda(crescer, {peca = uma.peca, escala = 1, segundos = 0.6, curva = "mola"})
  poeira{onde = tabuleiro.lugar(casa), quantas = 20, cor = {1, 0.85, 0.35}}
end

-- ---- as marcas ----
local function troca(velhas, lista)
  for _, peca in ipairs(velhas) do apagar(peca) end
  local novas = {}
  for i, uma in ipairs(lista or {}) do novas[i] = imagem(tabuleiro.lugar(uma[1]), uma[2], uma[3] or 2) end
  return novas
end
function tabuleiro.marca(lista) marcas = troca(marcas, lista) end
function tabuleiro.ultimo(de, para) lances = troca(lances, de and {{de, "arte/ultimo.png", 1}, {para, "arte/ultimo.png", 1}}) end

-- ---- a pessoa ----
-- `arrasta(casa)` diz se a peça dali pode ir no dedo. Tocar é com a mesa: aqui só se vê o dedo que anda.
function tabuleiro.passo(segundos, arrasta)
  local fez, onde
  local ponto = dedo()
  if ponto and not toque then
    toque = mesa.ocupada() and {nada = true} or {comeco = ponto, de = casa_em(ponto)}  -- o toque que apressa não escolhe também
  elseif ponto and toque.de then
    if not toque.anda and math.max(math.abs(ponto[1] - toque.comeco[1]), math.abs(ponto[2] - toque.comeco[2])) > FOLGA then
      toque.anda, fez, onde = true, "pega", toque.de
      toque.peca = arrasta(toque.de) and pecas[toque.de]
      if toque.peca then mudar(toque.peca.peca, "imagem.ordem", NO_DEDO) end
    end
    if toque.peca then mover(toque.peca.peca, ponto) end
  end
  if ponto then toque.fim = ponto end
  local tocada = mesa.passo(segundos)
  if not ponto and toque then
    if toque.nada then tocada = nil end
    if toque.anda then
      tocada = nil                                           -- soltar na casa de onde saiu não é tocar nela
      if toque.peca then fez, onde = soltou() and "larga" or "desiste", casa_em(toque.fim) end
    end
    toque = nil
  end
  if tocada then return "toca", tocada end
  return fez, onde
end

function tabuleiro.devolve(casa)                             -- a peça solta onde não podia volta para a casa dela
  local uma = pecas[casa]
  if uma then mesa.anda(deslizar, {peca = uma.peca, em = tabuleiro.lugar(casa), segundos = 0.15}) end
end

return tabuleiro
