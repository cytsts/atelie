-- SPDX-License-Identifier: MIT
-- Põe no menu o nome do jogo, que está só em projeto.toml: para trocá-lo, muda-se uma linha.
function comeco()
  local nome = ler_texto("projeto.toml"):match('\nnome%s*=%s*"([^"]+)"')
  mudar_na_tela("nome", "texto", nome, "menu")
end
