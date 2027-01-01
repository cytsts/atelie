-- SPDX-License-Identifier: MIT
-- scripts/saida.lua
local eu, saindo = nil, false

function comeco(quem) eu = quem end

local function sai()
  if saindo then return end
  saindo = true
  escurecer{quanto = 1, segundos = 0.4, aviso = "escuro"}
end

function toque() sai() end
function passo() if apertou("voltar") then sai() end end
function escuro() abrir(ler(eu, "destino.cena")) end        -- só troca de cena com a tela tapada
