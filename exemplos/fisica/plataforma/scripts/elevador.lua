-- SPDX-License-Identifier: MIT
-- O elevador: o script diz o lugar, e a física leva quem está em cima.
local ALTURA = 80         -- pontos
local VIAGEM = 3          -- segundos para subir, e outro tanto para descer
local ESPERA = 1          -- segundos parado em cada ponta

local eu, base
local tempo = 0

function comeco(quem)
  eu = quem
  base = ler(eu, "lugar.em")
end

function passo(segundos)
  tempo = (tempo + segundos) % (2 * (VIAGEM + ESPERA))
  local desce = tempo - VIAGEM - ESPERA
  local quanto = desce < 0 and tempo / VIAGEM or 1 - desce / VIAGEM
  mover(eu, {base[1], base[2] - ALTURA * math.max(0, math.min(1, quanto))})
end
