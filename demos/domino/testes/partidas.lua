-- SPDX-License-Identifier: MIT
-- Partidas inteiras, e a partida gravada no meio. As mil estão em longos/partidas.lua.
local help = incluir("testes/apoio/comum.lua")
local games = incluir("testes/apoio/partidas.lua")
local same = help.same

teste("em duzentas partidas, cada pedra aparece uma vez, a mesa encaixa e os pontos são os devidos", function() games.check(200) end)

-- Gravar, abrir e jogar até o fim da partida dá no mesmo que não parar, nos três níveis. Grava-se no meio da primeira rodada e no fim dela:
-- dali em diante ainda há pedras para dar e jogadas para sortear.
teste("gravar, abrir e jogar até o fim dá no mesmo que não parar, nos três níveis", function()
  for level = 1, 3 do
    local levels, compared = {level, level, level, level}, 0
    for seed = 1, level == 3 and 6 or 40 do
      local middle, over
      local ended = help.match(seed % 2 == 0 and "pairs" or "single", levels, seed, nil, function(state)
        if #state.line == 5 then middle = middle or help.text(state) end
        if state.phase == "round_over" then over = over or help.text(state) end
      end)
      for _, saved in ipairs{middle, over} do
        local state = load("return " .. saved)()
        same(help.finish(state, levels), ended, "nível " .. level .. ", semente " .. seed .. ": a partida gravada tomou outro rumo")
        compared = compared + 1
      end
    end
    dizer("gravar e abrir no nível " .. level .. ": " .. compared .. " partidas até o fim")
    assert(compared >= 12)
  end
end)
