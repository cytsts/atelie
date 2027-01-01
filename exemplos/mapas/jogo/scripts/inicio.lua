-- SPDX-License-Identifier: MIT
-- Começa o jogo, ou continua de onde ele parou. `onde()` guardou a cena, o mapa e o lugar; `ir` os recebe como estão.
function comeco()
  local jogo = recuperar()
  ir(jogo and jogo.onde or {mapa = "mapas/campo.mapa.toml"})
end
