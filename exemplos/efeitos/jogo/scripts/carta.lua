-- SPDX-License-Identifier: MIT
-- scripts/carta.lua
local eu, aberta = nil, false
local costas, frente = {0, 0, 32, 48}, {32, 0, 32, 48}     -- os dois pedaços da folha

function comeco(quem) eu = quem end

local function vira()
  aberta = not aberta
  virar(eu, aberta and frente or costas, 0.4)
  crescer(eu, aberta and 1.5 or 1, 0.4, "mola")
end

function toque() vira() end
function passo() if apertou("agir") then vira() end end
