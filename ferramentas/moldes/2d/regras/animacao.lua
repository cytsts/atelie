-- SPDX-License-Identifier: MIT
-- Que animação o personagem toca, sem saber de tela nem de tecla: por isso testes/animacao.lua a confere sozinha.

-- `lado` é para onde ele quer ir, de -1 a 1; `parede`, de que lado ele empurra uma, ou 0.
return function(lado, no_chao, parede)
  return lado ~= 0 and no_chao and parede == 0 and "anda" or "para"
end
