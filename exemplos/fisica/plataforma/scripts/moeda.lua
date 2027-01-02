-- SPDX-License-Identifier: MIT
-- A moeda é um sensor: some quando o personagem entra nela, e ele conta quantas pegou.
local eu

function comeco(quem)
  eu = quem
end

function entrou(quem)
  if quem ~= "heroi" then return end
  mudar(quem, "conta.moedas", (ler(quem, "conta.moedas") or 0) + 1)
  apagar(eu)
end
