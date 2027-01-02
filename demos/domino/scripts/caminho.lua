-- SPDX-License-Identifier: MIT
-- Onde fica cada pedra da mesa: a fila sai do meio para os dois lados, e em cada beira vira e volta. Só conta, e por isso se testa sem tela.
--
-- A primeira pedra da rodada fica no meio. O braço da direita vira para baixo, e o da esquerda é o espelho dele, para cima: nunca se cruzam. A carroça
-- fica atravessada, e a fila não vira nela nem ao lado dela. Perto da beira, onde isso não cabe, a pedra de antes vira no lugar dela, ou ela se deita na
-- fila. Se a mesa não chega, todas diminuem juntas, até BOA; dali em diante, a fila pode virar logo depois de uma carroça deitada, que é o que sempre
-- tem jeito, e volta-se ao tamanho maior que couber.
local caminho = {MAIOR = 46, BOA = 32, MENOR = 24, FRESTA = 2, PONTA = 80}   -- PONTA: a largura do círculo de arte/ponta.png

local function carroca(pedra) return pedra // 10 == pedra % 10 end

-- Um braço, para a direita e para baixo, a partir de `borda`. Cada lugar é {x, y, giro}: o giro é o de quem lê a pedra do meio para fora.
-- `rumo` diz para que lado vem a seguinte, e `desce`, na que virou, quanto abaixo do meio dela.
--
-- Cada pedra tenta seguir em frente, e só depois virar. Se adiante uma carroça fica sem jeito, volta-se atrás, à pedra mais perto que pode mudar.
local function braco(pedras, borda, u, limite, antes, folga)
  local lugares, f = {}, caminho.FRESTA
  local virada = f + math.max(u, (u + caminho.PONTA) / 2)    -- o que sobra adiante: uma pedra em pé e, no meio dela, a marca de onde se joga
  local function poe(i, x, y, rumo, antes)                   -- `antes`: "virou", "carroça" ou nada
    local pedra = pedras[i]
    if not pedra then return true end
    local dupla, cabe = carroca(pedra), limite - x * rumo - virada
    if dupla and antes ~= "virou" and cabe >= u and poe(i + 1, x + rumo * (u + f), y, rumo, "carroça") then
      lugares[i] = {x = x + rumo * u / 2, y = y, giro = 90, rumo = rumo}
    elseif cabe >= 2 * u and poe(i + 1, x + rumo * (2 * u + f), y, rumo, dupla and (antes == "virou" or not folga) and "carroça" or nil) then
      lugares[i] = {x = x + rumo * u, y = y, giro = rumo == 1 and 0 or 180, rumo = rumo}
    elseif not dupla and not antes and poe(i + 1, x + rumo * u, y + 2 * u + f, -rumo, "virou") then
      lugares[i] = {x = x + rumo * u / 2, y = y + u / 2, giro = 90, rumo = -rumo, desce = u / 2}
    else
      return false
    end
    return true
  end
  return poe(1, borda, 0, 1, antes) and lugares
end

-- Onde se toca para jogar na ponta: encostado na última pedra de um braço, sem passar da beira.
local function marca(um, u, limite)
  local meio = caminho.PONTA / 2
  local longe = um.x * um.rumo + (um.giro == 90 and u / 2 or u) + caminho.FRESTA + meio
  return {x = um.rumo * math.min(longe, limite - meio), y = um.y + (um.desce or 0)}
end

local function com(mesa, esquerda, u, largura, folga)
  local meio, f = mesa[esquerda + 1], caminho.FRESTA
  local borda = (carroca(meio) and u or 2 * u) / 2 + f
  local direita, outra = {}, {}
  for i = esquerda + 2, #mesa do direita[#direita + 1] = mesa[i] end
  for i = esquerda, 1, -1 do outra[#outra + 1] = mesa[i] end
  local lugares = {[esquerda + 1] = {x = 0, y = 0, giro = carroca(meio) and 90 or 0}}
  local antes = carroca(meio) and "carroça" or nil
  local um_lado, outro_lado = braco(direita, borda, u, largura / 2, antes, folga), braco(outra, borda, u, largura / 2, antes, folga)
  if not um_lado or not outro_lado then return nil end
  local ultima = {x = 0, y = 0, giro = lugares[esquerda + 1].giro, rumo = 1}
  local marcas = {right = marca(um_lado[#um_lado] or ultima, u, largura / 2), left = marca(outro_lado[#outro_lado] or ultima, u, largura / 2)}
  marcas.left.x, marcas.left.y = -marcas.left.x, -marcas.left.y
  for i, um in ipairs(um_lado) do lugares[esquerda + 1 + i] = um end
  for i, um in ipairs(outro_lado) do  -- girada meia volta: assim a ponta de fora continua sendo o primeiro algarismo
    lugares[esquerda + 1 - i] = {x = -um.x, y = -um.y, giro = um.giro}
  end
  local cima, baixo = math.huge, -math.huge
  for _, um in ipairs(lugares) do
    local alto = um.giro == 90 and u or u / 2
    cima, baixo = math.min(cima, um.y - alto), math.max(baixo, um.y + alto)
  end
  return lugares, cima, baixo, marcas
end

-- Os lugares de todas as pedras de `mesa`, na ordem dela, com o meio em 0, 0, e o lado curto da pedra. `esquerda` diz quantas entraram pela esquerda, e
-- `cabe`, a {largura, altura} que há. Devolve também `marcas`: onde fica, em cada ponta, o círculo em que se toca para jogar ali.
function caminho.lugares(mesa, esquerda, cabe)
  if #mesa == 0 then return {}, caminho.MAIOR end
  for _, menor in ipairs({caminho.BOA, caminho.MENOR}) do
    for u = caminho.MAIOR, menor, -2 do
      local lugares, cima, baixo, marcas = com(mesa, esquerda, u, cabe.largura, menor == caminho.MENOR)
      if lugares and (baixo - cima <= cabe.altura or u == caminho.MENOR) then
        for _, um in ipairs(lugares) do um.y = um.y - (cima + baixo) / 2 end
        for _, uma in pairs(marcas) do uma.y = uma.y - (cima + baixo) / 2 end
        return lugares, u, marcas
      end
    end
  end
end

return caminho
