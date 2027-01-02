-- SPDX-License-Identifier: MIT
-- Onde fica cada jogador, e quanto sobra para as pedras, conforme a janela. Só conta, e por isso se testa sem tela.
--
-- Deitada, quem joga dos lados vai para a beira, abaixo das caixas de cima e acima das de baixo, e a mesa fica com o que sobra entre elas. Se não couber,
-- eles ficam entre as caixas. Em pé, as caixas ficam longe, acima e abaixo, e vale a largura toda.
local CENA, FOLGA = 720, 5                                   -- a câmera, e o que sobra entre uma caixa e o jogo
local CAIXA = {largura = 250, cima = 183, baixo = 120, margem = 28}  -- as dos cantos, nas medidas da tela: a mais alta de cima e de baixo, como mede testes/textos.lua
local RETRATO, COLUNA = 37, 195                              -- do meio do retrato até a beira dele, e até o fim das sete pedras embaixo

-- `medida`: quantos pontos da janela vale uma medida da tela, de medida_da_tela().
return function(largura, altura, medida)
  local ponto = math.max(1, math.min(largura, altura)) / CENA  -- quantos pontos da tela tem um da cena
  local meia, em_pe = largura / ponto / 2, altura / ponto > 1000
  local uma = medida / ponto                                 -- uma medida da tela, na cena
  local margem = math.min(CAIXA.margem * uma, CENA * 0.05)
  local livre = meia - CAIXA.largura * uma - margem - FOLGA   -- do meio até a caixa do canto
  local x, y, mesa = math.max(269, livre - RETRATO), -150, nil
  local abaixo = math.max(-100, -CENA / 2 + margem + CAIXA.cima * uma + RETRATO)
  if em_pe then
    x = meia - 42
  elseif livre >= 233 and abaixo + COLUNA <= CENA / 2 - margem - CAIXA.baixo * uma + FOLGA then
    x, y, mesa = math.min(meia - 64, 760), abaixo, livre
  end
  mesa = math.max(233, math.min(mesa or x - 36, x - 50 > 233 and x - 50 or 233, 560))
  return {
    mesa = {largura = 2 * mesa, altura = 422, y = -57},
    -- Os outros três, na ordem da vez: à direita, em frente e à esquerda de quem olha. Assim o parceiro fica em frente. O retrato fica em x, y; a
    -- primeira pedra dele, em `pedras`; e as outras vêm a seguir, para a direita ou para baixo.
    mao = em_pe and meia - 10 or math.max(233, livre),       -- do meio até onde a sua mão pode chegar
    monte = {x, y - 50},                                       -- o do x1, em que não há ninguém dos lados
    lugares = {
      false,
      {x = x, y = y, pedras = {x, y + 68}, desce = true, balao = {x - 40, y - 56}},
      {x = -84, y = -318, pedras = {-26, -314}, balao = {-142, -326}},
      {x = -x, y = y, pedras = {-x, y + 68}, desce = true, balao = {40 - x, y - 56}},
    },
  }
end
