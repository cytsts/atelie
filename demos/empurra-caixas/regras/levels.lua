-- SPDX-License-Identifier: MIT
-- As fases do jogo, na ordem. Fase nova: crie fases/21.txt e aumente COUNT.
local reader = incluir("regras/reader.lua")
local levels = {COUNT = 20}

-- A fase de número `number`, ou nil e o motivo, com o arquivo e a linha dele.
function levels.open(number)
  if math.type(number) ~= "integer" or number < 1 or number > levels.COUNT then return nil, "não há essa fase" end
  local file = string.format("fases/%02d.txt", number)
  local found, text = pcall(ler_texto, file)                  -- arquivo que não há, ou que não é texto, é erro
  if not found then return nil, "a fase não abre: " .. text:gsub("^ler_texto: ", "") end
  local level, why = reader.read(text)
  if not level then return nil, file .. ", " .. why end
  return level
end

return levels
