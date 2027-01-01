-- SPDX-License-Identifier: MIT
-- Truco mineiro: as manilhas são sempre as mesmas quatro, e os valores andam de outro jeito. As fontes estão no README.md.
return {
  name = "mineiro",
  order = {"4", "5", "6", "7", "Q", "J", "K", "A", "2", "3"},
  suits = {"O", "E", "C", "P"},
  manilhas = {"7O", "AE", "7C", "4P"},                          -- da mais fraca à mais forte; não há carta virada
  goal = 12,
  stakes = {2, 4, 8, 10, 12},
  tie_leads = "first_tied",                                     -- vaza empatada: abre quem jogou primeiro a carta do empate
  all_tied = "none",                                            -- três vazas empatadas: ninguém marca
  last = {score = 10, worth = 4, run = 2},                      -- mão de dez
  iron = {worth = 2},
}
