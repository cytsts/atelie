-- SPDX-License-Identifier: MIT
-- A moeda é um sensor. Pega, ela some aos poucos, e no fim avisa todos os scripts com `moeda_pega`.
local eu, pega = nil, false

function comeco(quem)
  eu = quem
end

function entrou(quem)
  if quem ~= "heroi" or pega then return end
  pega = true
  tocar("sons/moeda.wav")
  poeira(eu, 12, {1, 0.85, 0.3})
  opacidade(eu, 0, 0.2, "reta", "moeda_pega")
end
