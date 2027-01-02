-- SPDX-License-Identifier: MIT
-- Palitos: cada um tira de 1 a 3, e quem tira o último ganha. A máquina pensa ao lado do jogo.
local palitos

local function ganha(sobram)                                 -- quem joga agora consegue ganhar?
  for tira = 1, math.min(3, sobram) do
    if not ganha(sobram - tira) then return true end
  end
  return false
end

function escolher(mesa)                                      -- roda ao lado: só recebe e devolve valores
  for tira = 1, math.min(3, mesa.palitos) do
    if not ganha(mesa.palitos - tira) then return {tira = tira} end
  end
  return {tira = 1}
end

function comeco() palitos = sortear(13, 15) end

function vez_da_maquina()
  pensar("escolher", {palitos = palitos}, function(lance, erro)
    if erro then dizer(erro) return end
    palitos = palitos - lance.tira
    dizer("tirei " .. lance.tira .. ", sobram " .. palitos)
  end)
end
