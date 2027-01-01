-- SPDX-License-Identifier: MIT
-- Truco paulista: a carta virada diz quais são as manilhas. De onde vem cada regra está no LEIA-ME da pasta de cima (README.md).
return {
  name = "paulista",
  order = {"4", "5", "6", "7", "Q", "J", "K", "A", "2", "3"},   -- da mais fraca à mais forte; depois do 3 volta o 4
  suits = {"O", "E", "C", "P"},                                 -- ouros, espadas, copas e paus: só desempatam manilhas
  manilhas = "vira",                                            -- as quatro cartas seguintes à virada
  goal = 12,
  stakes = {1, 3, 6, 9, 12},                                    -- a mão simples e cada pedido: truco, seis, nove e doze
  tie_leads = "leader",                                         -- vaza empatada: quem a abriu abre a seguinte
  all_tied = "first",                                           -- três vazas empatadas: ganha a dupla de quem abriu a mão
  last = {score = 11, worth = 3, run = 1},                      -- mão de onze: jogar vale 3, correr dá 1
  iron = {worth = 1},                                           -- mão de ferro: as duas com 11, cartas às cegas
}
