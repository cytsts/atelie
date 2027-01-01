-- SPDX-License-Identifier: MIT
-- As fases do jogo, na ordem. Fase nova: crie fases/21.lua e aumente COUNT.
local reader = incluir("regras/reader.lua")
local levels = {COUNT = 20}

-- A fase de número `number`, ou nil e o motivo, com o arquivo e a linha dele.
function levels.open(number)
  if math.type(number) ~= "integer" or number < 1 or number > levels.COUNT then return nil, "não há essa fase" end
  local file = string.format("fases/%02d.lua", number)
  local level, why = reader.read(incluir(file), 3)            -- o desenho começa na linha 3: as de cima são a licença e o `return`
  if not level then return nil, file .. ", " .. why end
  return level
end

return levels
