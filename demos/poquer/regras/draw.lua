-- SPDX-License-Identifier: MIT
-- O sorteio do jogo: draw(seed, n) devolve um inteiro de 1 a n e a semente seguinte. Não guarda nada: o estado todo é a semente, um
-- inteiro. Só conta com inteiros, e a mesma semente responde igual em toda máquina.
--
-- A semente tem 52 bits porque o Ateliê grava número como double: com 64, os últimos se perderiam ao gravar.
local SEED_MASK = (1 << 52) - 1

return function(seed, n)
  seed = seed + 0x9E3779B97F4A7C15 & SEED_MASK
  local mixed = (seed ~ seed >> 30) * 0xBF58476D1CE4E5B9
  mixed = (mixed ~ mixed >> 27) * 0x94D049BB133111EB
  return ((mixed ~ mixed >> 31) >> 1) % n + 1, seed
end
