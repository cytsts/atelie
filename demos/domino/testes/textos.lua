-- SPDX-License-Identifier: MIT
-- Cada texto que o dominó mostra, nos dois idiomas, com o que de mais comprido pode entrar nele: nenhuma palavra se parte, nada fica sozinho numa linha, e as caixas não chegam à mesa.
local motor, letra = incluir("testes/apoio/motor.lua"), incluir("testes/apoio/letra.lua")
local rules = incluir("regras/rules.lua")
local MAIS_ALTA = {recado = 120}                             -- as outras, 183: com mais que isto a caixa cobre quem está na beira. É a CAIXA de scripts/arranjo.lua
local MODOS = {pairs = 1, single = 2, draw = 3, duel = 4}

local function confere_tela(nome, idioma, caso)
  local certo, erro = pcall(function()
    local alturas = letra.tela(nome, function(qual, campo, do_arquivo)
      local valor = motor.campo(qual, campo, nome)
      if valor == nil and do_arquivo == "false" then return false end
      return valor
    end, idioma.diz)
    for caixa, alto in pairs(alturas) do
      if alto > (MAIS_ALTA[caixa] or 183) and caixa ~= "quadro" then error(nome .. ": a caixa " .. caixa .. " tem " .. math.ceil(alto) .. " de altura, e chega à mesa", 0) end
    end
  end)
  if not certo then error(caso .. ": " .. erro, 0) end
end

local function abre(state, passes)
  motor.abre{escolhas = {modo = MODOS[state.mode], nivel = 1}, jogo = {estado = state, esquerda = 0, passes = passes or {}}}
end

-- Uma rodada que acabou assim. A conta é a mais comprida: ninguém passa de três algarismos.
local function acabada(mode, phase, kind, player)
  local state = rules.new(mode, 5, 9)
  state.line, state.phase = {66}, phase
  state.result = {kind = kind, player = player, side = player and rules.side_of(mode, player), points = rules.POINTS[kind], pips = {58, 59, 58, 59}}
  state.winner = phase == "match_over" and state.result.side or nil
  return state
end

for _, codigo in ipairs({"pt-BR", "en"}) do
  teste("os textos em " .. codigo .. ", no caso mais comprido de cada tela", function()
    local idioma = letra.idioma(codigo)
    motor.idioma = idioma
    for _, nome in ipairs({"menu", "nova"}) do letra.tela(nome, function() end, idioma.diz) end

    for mode in pairs(MODOS) do
      for kind in pairs(rules.POINTS) do
        for player = 1, rules.players(mode) do
          for _, phase in ipairs({"round_over", "match_over"}) do
            if kind ~= "tie" or phase == "round_over" then
              abre(acabada(mode, phase, kind, kind ~= "tie" and player or nil))
              motor.passos(60)
              local tela = phase == "round_over" and "rodada" or "fim"
              assert(motor.presa() == tela, "não abriu " .. tela)
              confere_tela(tela, idioma, mode .. ", " .. kind .. ", " .. player)
            end
          end
        end
        coroutine.yield()
      end

      for turn = 1, rules.players(mode) do                   -- durante a rodada: a vez de cada um, com os outros tendo passado ou comprado
        local state = rules.new(mode, 5, 9)
        state.turn, state.line, state.hands[1] = turn, {65}, turn == 1 and {64, 44} or {44}
        local passes = {{quem = 2, pontas = {6, 5}}, {quem = 3, pontas = {6, 5}}, {quem = 4, pontas = {6, 5}}}
        if #state.hands == 2 then passes = {{quem = 2, comprou = 14}, passes[1]} end
        abre(state, passes)
        for _ = 1, 3 do motor.passos(1) confere_tela("placar", idioma, mode .. ", vez de " .. turn) motor.passos(150) end
      end
      for _, caso in ipairs({{line = {}, round = 1, hand = {66}}, {line = {}, round = 1, hand = {55}}, {line = {}, round = 2, hand = {66}}, {line = {65}, round = 30, hand = {44}}, {line = {55}, round = 30, hand = {44}}, {line = {65}, round = 30, hand = {65}}}) do
        local state = rules.new(mode, 5, 9)
        state.turn, state.line, state.round, state.hands[1] = 1, caso.line, caso.round, caso.hand
        abre(state, {{quem = 1, pontas = {6, 5}}})
        motor.passos(60)
        if caso.hand[1] == 65 then motor.aperta("pular") motor.passos(20) end
        confere_tela("placar", idioma, mode .. ", sua vez")
        confere_tela("pausa", idioma, mode)
        if caso.hand[1] == 44 then
          assert(motor.presa() == "passe", "não abriu passe")
          confere_tela("passe", idioma, mode)
        end
        coroutine.yield()
      end
    end
    motor.idioma = nil
    assert(idioma.falta() == "", "nenhuma tela mostrou: " .. idioma.falta())
  end)
end
