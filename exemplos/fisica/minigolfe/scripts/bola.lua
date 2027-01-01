-- SPDX-License-Identifier: MIT
-- A bola: parada, as setas viram a mira e o pulo dá a tacada. Ela para sozinha pelo amortecimento, que está na cena.
local FORCA = 240         -- pontos por segundo

local eu
local graus = 0

function comeco(quem)
  eu = quem
end

function passo(segundos)
  local v = velocidade(eu)
  local parada = v[1] == 0 and v[2] == 0
  mudar("mira", "imagem.visivel", parada)
  if not parada then return end

  graus = graus + (acao("direita") - acao("esquerda")) * 90 * segundos
  mover("mira", ler(eu, "lugar.em"))
  girar("mira", graus)
  if apertou("pular") then
    lancar(eu, {math.cos(math.rad(graus)) * FORCA, math.sin(math.rad(graus)) * FORCA})
    mudar(eu, "conta.tacadas", (ler(eu, "conta.tacadas") or 0) + 1)
  end
end
