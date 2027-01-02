-- SPDX-License-Identifier: MIT
-- As regras: pegar as três moedas antes de o tempo acabar. Não conhece tela, tecla nem cena.
local regras = {total = 3, limite = 40}                     -- segundos

function regras.nova()
  return {moedas = {}, tempo = 0}                           -- as que já pegou, pelo número da peça; e os segundos de jogo
end

function regras.tem(jogo, moeda)
  for _, uma in ipairs(jogo.moedas) do
    if uma == moeda then return true end
  end
  return false
end

function regras.pega(jogo, moeda)
  if not regras.tem(jogo, moeda) then jogo.moedas[#jogo.moedas + 1] = moeda end
end

function regras.resta(jogo)
  return math.max(0, math.ceil(regras.limite - jogo.tempo))
end

-- "ganhou", "perdeu" ou nil, enquanto se joga.
function regras.fim(jogo)
  if #jogo.moedas >= regras.total then return "ganhou" end
  return jogo.tempo >= regras.limite and "perdeu" or nil
end

return regras
