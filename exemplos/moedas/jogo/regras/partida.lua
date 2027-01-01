-- SPDX-License-Identifier: MIT
-- A partida: o que se guarda, e quando se ganha. Não conhece tela, tecla nem cena.
local partida = {total = 3}

function partida.nova()
  return {moedas = {}, tempo = 0}             -- as que já pegou, pelo número da peça; e os segundos de jogo
end

function partida.tem(jogo, moeda)
  for _, m in ipairs(jogo.moedas) do
    if m == moeda then return true end
  end
  return false
end

function partida.pega(jogo, moeda)
  if not partida.tem(jogo, moeda) then jogo.moedas[#jogo.moedas + 1] = moeda end
end

function partida.ganhou(jogo)
  return #jogo.moedas >= partida.total
end

return partida
