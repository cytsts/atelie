-- SPDX-License-Identifier: MIT
-- Começa o jogo, ou continua de onde ele parou. `onde()` guardou a cena, o mapa e o lugar; `ir` os recebe como estão.
-- O mapa em que se guardou pode ter saído do jogo: `ir` o recusa, e se vai ao começo, com o que já se tinha.
function comeco()
  local jogo = recuperar()
  if jogo then
    local foi, motivo = pcall(ir, jogo.onde)
    if foi then return end
    dizer("a partida volta ao começo: " .. motivo)
  end
  ir("mapas/campo.mapa.toml")
end
