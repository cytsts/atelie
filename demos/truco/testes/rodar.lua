-- SPDX-License-Identifier: MIT
-- Roda os testes do truco, da pasta do projeto: out/lua demos/truco/testes/rodar.lua. O README.md diz como fazer o out/lua.
-- Para rodar um arquivo só: ONLY = "regras" num arquivo dado antes deste.
local failed, passed = 0, 0
for _, name in ipairs({"regras", "maquina"}) do
  if not ONLY or ONLY == name then
    local names, tests = {}, dofile("demos/truco/testes/" .. name .. ".lua")
    for what in pairs(tests) do names[#names + 1] = what end
    table.sort(names)
    for _, what in ipairs(names) do
      local good, why = pcall(tests[what])
      if good then passed = passed + 1 else failed = failed + 1 end
      print((good and "passou  " or "FALHOU  ") .. name .. ": " .. what .. (good and "" or "\n        " .. tostring(why)))
    end
  end
end
print(passed .. " passaram, " .. failed .. " falharam")
if failed > 0 then error("há teste que falhou", 0) end
