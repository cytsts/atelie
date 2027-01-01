-- SPDX-License-Identifier: MIT
-- scripts/moeda.lua
local eu, tem = nil, true

function comeco(quem) eu = quem end

local function pega()
  if not tem then return end
  tem = false
  poeira(eu, 16)
  deslizar(eu, {10, -20}, 0.3)
  opacidade(eu, 0, 0.3, "reta", "moeda_sumiu")             -- o aviso leva o número da peça
end

function toque() pega() end
function passo() if apertou("direita") then pega() end end
function moeda_sumiu(peca) apagar(peca) end
