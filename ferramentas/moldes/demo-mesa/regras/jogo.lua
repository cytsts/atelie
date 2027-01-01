-- SPDX-License-Identifier: MIT
-- Palitos: treze na mesa, cada um tira de um a três na sua vez, e quem tira o último ganha. Não conhece tela, som, tecla nem arquivo.
-- Toda função recebe um estado e devolve outro, sem mexer no que recebeu.
local regras = {palitos = 13, maximo = 3}

function regras.nova(primeiro)
  return {palitos = regras.palitos, vez = primeiro or 1, jogadas = {}}
end

-- Quem ganhou, 1 ou 2; nil enquanto há palito na mesa.
function regras.ganhou(jogo)
  return jogo.palitos == 0 and 3 - jogo.vez or nil
end

-- Jogada que não pode devolve nil e o motivo.
function regras.tirar(jogo, quantos)
  if quantos < 1 or quantos > math.min(regras.maximo, jogo.palitos) then return nil, "não dá para tirar " .. quantos end
  local jogadas = table.move(jogo.jogadas, 1, #jogo.jogadas, 1, {})
  jogadas[#jogadas + 1] = quantos
  return {palitos = jogo.palitos - quantos, vez = 3 - jogo.vez, jogadas = jogadas}
end

function regras.desfazer(jogo)
  if #jogo.jogadas == 0 then return nil, "não há jogada para desfazer" end
  local jogadas = table.move(jogo.jogadas, 1, #jogo.jogadas, 1, {})
  return {palitos = jogo.palitos + table.remove(jogadas), vez = 3 - jogo.vez, jogadas = jogadas}
end

-- A máquina: quantos tirar. No nível 1 ela sorteia; no 2, só acerta com poucos na mesa; no 3, sempre que dá. `sorteia(n)` dá um inteiro de 1 a n.
function regras.pensar(jogo, nivel, sorteia)
  local certo = jogo.palitos % (regras.maximo + 1)          -- deixar um múltiplo de quatro é ganhar
  local enxerga = nivel == 3 or nivel == 2 and jogo.palitos <= 7
  if enxerga and certo > 0 then return certo end
  return sorteia(math.min(regras.maximo, jogo.palitos))
end

return regras
