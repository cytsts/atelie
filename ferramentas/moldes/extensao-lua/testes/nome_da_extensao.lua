-- SPDX-License-Identifier: MIT
-- Rode com: build/nucleo/testar PASTA-DESTA-EXTENSÃO
incluir("nome_da_extensao.lua")

teste("soma, e lembra na cena seguinte", function()
  nome_da_extensao.abrir()
  nome_da_extensao.somar("moeda")
  assert(nome_da_extensao.somar("moeda", 2) == 3)
  nome_da_extensao.abrir(nome_da_extensao.fechar())
  assert(nome_da_extensao.total("moeda") == 3 and nome_da_extensao.total("estrela") == 0)
end)
