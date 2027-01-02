-- SPDX-License-Identifier: MIT
-- Onde fica cada pedra da mesa: a fila sai do meio para os dois lados, e em cada beira vira e volta. Só conta, e por isso se testa sem tela.
--
-- A primeira pedra da rodada fica no meio. O braço da direita vira para baixo, e o da esquerda é o espelho dele, para cima: nunca se cruzam. A carroça
-- fica atravessada, e a fila nunca vira ao lado dela: perto da beira, a virada é a própria carroça. Se não cabe, todas diminuem juntas.
local caminho = {LARGURA = 466, ALTURA = 422, MAIOR = 46, MENOR = 24, FRESTA = 2, PONTA = 80}   -- PONTA: a largura do círculo de arte/ponta.png

local function carroca(pedra) return pedra // 10 == pedra % 10 end

-- Um braço, para a direita e para baixo, a partir de `borda`. Cada lugar é {x, y, giro, da_ponta}: o giro é o de quem lê a pedra do meio para fora.
local function braco(pedras, borda, u, limite)
  local lugares, x, y, rumo = {}, borda, 0, 1
  local virou = false                                        -- a pedra anterior foi a da virada: a próxima começa embaixo dela
  local f = caminho.FRESTA
  for i, pedra in ipairs(pedras) do
    local atravessa = carroca(pedra) and not virou
    local longo = atravessa and u or 2 * u
    local virada = f + math.max(u, (u + caminho.PONTA) / 2)  -- a pedra em pé e, no meio dela, a marca de onde se joga
    local depois = atravessa and f + 2 * u + virada or virada  -- o que tem de caber adiante: depois da carroça, ainda uma pedra deitada
    if limite - x * rumo >= longo + depois then
      lugares[i] = {x = x + rumo * longo / 2, y = y, giro = atravessa and 90 or rumo == 1 and 0 or 180}
      x = x + rumo * (longo + f)
      virou = false
    else
      lugares[i] = {x = x + rumo * u / 2, y = y + u / 2, giro = 90}
      x, y, rumo = x + rumo * u, y + 2 * u + f, -rumo
      virou = true
    end
  end
  return lugares
end

local function com(mesa, esquerda, u)
  local meio, f = mesa[esquerda + 1], caminho.FRESTA
  local borda = (carroca(meio) and u or 2 * u) / 2 + f
  local direita, outra = {}, {}
  for i = esquerda + 2, #mesa do direita[#direita + 1] = mesa[i] end
  for i = esquerda, 1, -1 do outra[#outra + 1] = mesa[i] end
  local lugares = {[esquerda + 1] = {x = 0, y = 0, giro = carroca(meio) and 90 or 0}}
  for i, um in ipairs(braco(direita, borda, u, caminho.LARGURA / 2)) do lugares[esquerda + 1 + i] = um end
  for i, um in ipairs(braco(outra, borda, u, caminho.LARGURA / 2)) do  -- girada meia volta: assim a ponta de fora continua sendo o primeiro algarismo
    lugares[esquerda + 1 - i] = {x = -um.x, y = -um.y, giro = um.giro}
  end
  local cima, baixo = math.huge, -math.huge
  for _, um in ipairs(lugares) do
    local alto = um.giro == 90 and u or u / 2
    cima, baixo = math.min(cima, um.y - alto), math.max(baixo, um.y + alto)
  end
  return lugares, cima, baixo
end

-- Os lugares de todas as pedras de `mesa`, na ordem dela, com o meio em 0, 0, e o lado curto da pedra. `esquerda` diz quantas entraram pela esquerda.
function caminho.lugares(mesa, esquerda)
  if #mesa == 0 then return {}, caminho.MAIOR end
  for u = caminho.MAIOR, caminho.MENOR, -2 do
    local lugares, cima, baixo = com(mesa, esquerda, u)
    if baixo - cima <= caminho.ALTURA or u == caminho.MENOR then
      for _, um in ipairs(lugares) do um.y = um.y - (cima + baixo) / 2 end
      return lugares, u
    end
  end
end

return caminho
