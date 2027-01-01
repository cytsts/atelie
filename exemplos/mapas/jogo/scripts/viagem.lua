-- SPDX-License-Identifier: MIT
-- O script das cenas com mapa: guarda a partida a cada chegada, acha o cristal e sorteia quem aparece na gruta.
local jogo
local antes = {0, 0}

local function guarda()
  jogo.onde = onde()
  local motivo = guardar(jogo)
  if motivo then dizer("não guardou: " .. motivo) end
end

function comeco()
  jogo = recuperar() or {cristal = false, falta = sortear(6, 12)}
end

-- Vem depois de toda viagem, com quem chegou, para que lado e em que mapa.
function chegou(quem, olha, mapa)
  antes = lugar_de(quem)
  guarda()
  dizer("chegou em " .. mapa)
end

function passo()
  local aqui = lugar_de("heroi")
  if aqui[1] == antes[1] and aqui[2] == antes[2] then return end
  antes = aqui

  if no_lugar(aqui, "marca") == "cristal" and not jogo.cristal then
    jogo.cristal = true
    guarda()
    dizer("achou o cristal")
  end

  -- A cada tantos lugares andados numa região, aparece alguém. Quem está duas vezes na lista dela aparece o dobro.
  local regiao = regiao_em(aqui)
  if not regiao then return end
  jogo.falta = jogo.falta - 1
  if jogo.falta <= 0 then
    jogo.falta = sortear(6, 12)
    dizer("apareceu: " .. encontrar(regiao))
    guarda()
  end
end
