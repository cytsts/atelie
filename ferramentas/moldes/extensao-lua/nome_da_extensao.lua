-- SPDX-License-Identifier: MIT
-- Os scripts do jogo chamam o que está em `oferece`, no extensao.toml: nome_da_extensao.somar("moeda"). O resto é só daqui.
nome_da_extensao = {}

local totals = {}

function nome_da_extensao.somar(name, more)
  totals[name] = (totals[name] or 0) + (more or 1)
  return totals[name]
end

function nome_da_extensao.total(name) return totals[name] or 0 end

-- Os avisos do jogo. Apague os que não usar. O script da extensão nasce de novo a cada cena: o que `fechar` devolve chega em `abrir`.
function nome_da_extensao.abrir(before) totals = before or {} end
function nome_da_extensao.passo(seconds) end
function nome_da_extensao.fechar() return totals end
