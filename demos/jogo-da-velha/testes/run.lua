-- SPDX-License-Identifier: MIT
-- Roda os testes das regras, em dois lugares:
--   num Lua 5.4 comum:  lua demos/jogo-da-velha/testes/run.lua
--   como script do Ateliê, que não abre arquivo: o programa junta os arquivos da lista `files` e este, nessa ordem, num texto só,
--   carrega e manda `comeco` e depois `passo` até chegar o recado do fim. Cada `passo` faz um pedaço, para caber no teto de instruções.
local files = {"regras/rules.lua", "regras/machine.lua", "testes/rules.lua", "testes/machine.lua"}
local standalone = dofile ~= nil
if standalone then
  local folder = arg[0]:gsub("testes/[^/]*$", "")
  for _, file in ipairs(files) do dofile(folder .. file) end
end
local say = standalone and print or dizer
local work

local function run_all()
  local failed = 0
  for _, test in ipairs(tests) do
    local ok, why = pcall(test.run)
    if not ok then
      failed = failed + 1
      say("FALHOU: " .. test.name .. ": " .. tostring(why))
    end
    coroutine.yield()
  end
  if failed > 0 then error(failed .. " de " .. #tests .. " testes falharam", 0) end
  say("passaram os " .. #tests .. " testes")
end

function comeco()
  work = coroutine.create(run_all)
end

function passo()
  if coroutine.status(work) == "dead" then return end
  local ok, why = coroutine.resume(work)
  if not ok then error(why, 0) end
end

if standalone then
  comeco()
  while coroutine.status(work) ~= "dead" do passo() end
end
