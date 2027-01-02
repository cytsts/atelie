-- SPDX-License-Identifier: MIT
-- Onde fica cada jogador, e quanto sobra para as pedras, conforme a janela. Só conta, e por isso se testa sem tela.
--
-- Com a janela larga, quem joga dos lados vai para a beira, e a mesa cresce até as caixas dos cantos. Na pequena, as caixas crescem para o dedo, e eles
-- ficam entre elas. Em pé, as caixas ficam longe, acima e abaixo, e vale a largura toda.
local CENA, CAIXA, BAIXA = 720, 220, 510                     -- a câmera; a caixa do canto, em pontos; e a altura de janela em que ela cresce

return function(largura, altura)
  local ponto = math.max(1, math.min(largura, altura)) / CENA  -- quantos pontos da tela tem um da cena
  local meia, em_pe = largura / ponto / 2, altura / ponto > 1000
  local livre = meia - CAIXA * math.max(1, BAIXA / math.max(1, altura)) - 20  -- do meio até a caixa do canto
  local x, y, mesa = math.max(269, livre - 37), -150, nil
  if em_pe then
    x = meia - 42
  elseif altura >= 560 and meia >= 480 then                  -- a caixa não cresceu, e embaixo dela há lugar para o retrato
    x, y, mesa = math.min(meia - 64, 760), -100, livre
  end
  mesa = math.max(233, math.min(mesa or x - 36, x - 50 > 233 and x - 50 or 233, 560))
  return {
    mesa = {largura = 2 * mesa, altura = 422, y = -57},
    -- Os outros três, na ordem da vez: à direita, em frente e à esquerda de quem olha. Assim o parceiro fica em frente. O retrato fica em x, y; a
    -- primeira pedra dele, em `pedras`; e as outras vêm a seguir, para a direita ou para baixo.
    mao = em_pe and meia - 10 or math.max(300, livre - 4),       -- do meio até onde a sua mão pode chegar
    monte = {x, y - 50},                                       -- o do x1, em que não há ninguém dos lados
    lugares = {
      false,
      {x = x, y = y, pedras = {x, y + 68}, desce = true, balao = {x - 40, y - 56}},
      {x = -84, y = -318, pedras = {-26, -314}, balao = {-142, -326}},
      {x = -x, y = y, pedras = {-x, y + 68}, desce = true, balao = {40 - x, y - 56}},
    },
  }
end
