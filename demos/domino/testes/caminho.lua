-- SPDX-License-Identifier: MIT
-- O caminho das pedras na mesa: cabe sempre, nenhuma cobre outra, e os números iguais se encostam.
local caminho = incluir("scripts/caminho.lua")
local rules = incluir("regras/rules.lua")

local PEQUENA, LARGA = {largura = 466, altura = 422}, {largura = 800, altura = 422}  -- a mesa da janela de 640 por 360, e a da de 1280 por 720

-- Meia pedra: o meio dela. O primeiro algarismo fica do lado de trás do giro.
local function meia(um, u, qual)
  local lado = qual == 1 and -u / 2 or u / 2
  if um.giro == 0 then return um.x + lado, um.y elseif um.giro == 180 then return um.x - lado, um.y end
  return um.x, um.y + lado
end

local function confere(mesa, esquerda, cabe)
  local lugares, u, marcas = caminho.lugares(mesa, esquerda, cabe)
  local onde = #mesa .. " pedras, " .. esquerda .. " pela esquerda: "
  assert(#lugares == #mesa, onde .. "faltou lugar")
  local caixas = {}
  for i, um in ipairs(lugares) do
    local w, h = um.giro == 90 and u / 2 or u, um.giro == 90 and u or u / 2
    assert(math.abs(um.x) + w <= cabe.largura / 2 + 0.01 and math.abs(um.y) + h <= cabe.altura / 2 + 0.01, onde .. "a pedra " .. i .. " saiu da mesa")
    for j, outra in ipairs(caixas) do
      assert(math.abs(um.x - outra.x) >= w + outra.w - 0.01 or math.abs(um.y - outra.y) >= h + outra.h - 0.01, onde .. "a pedra " .. i .. " cobre a " .. j)
    end
    caixas[i] = {x = um.x, y = um.y, w = w, h = h}
    if i > 1 then
      local antes = lugares[i - 1]
      local ax, ay = meia(antes, u, 2)
      local bx, by = meia(um, u, 1)
      if mesa[i - 1] // 10 == mesa[i - 1] % 10 then ax, ay = antes.x, antes.y end  -- a carroça tem o mesmo número nas duas metades
      if mesa[i] // 10 == mesa[i] % 10 then bx, by = um.x, um.y end
      local dobra = i < #mesa and antes.y ~= um.y and um.y ~= lugares[i + 1].y and mesa[i] // 10 == mesa[i] % 10
      assert(not dobra, onde .. "a fila vira na carroça " .. mesa[i])
      local longe = math.sqrt((ax - bx) ^ 2 + (ay - by) ^ 2)
      assert(antes.giro ~= 90 or um.giro ~= 90, onde .. "a " .. i .. " está em pé, encostada noutra em pé")
      assert(longe <= 1.5 * u + 2 * caminho.FRESTA, onde .. "a " .. i .. " não encosta na anterior pelo número igual: " .. longe / u)
    end
  end
  for lado, uma in pairs(marcas) do                          -- a marca de jogar encosta na pedra da ponta, e não passa da beira
    local um = caixas[lado == "left" and 1 or #caixas]
    local dx, dy = math.abs(uma.x - um.x) - um.w - caminho.PONTA / 2, math.abs(uma.y - um.y) - um.h
    assert(math.abs(uma.x) + caminho.PONTA / 2 <= cabe.largura / 2 + 0.01, onde .. "a marca " .. lado .. " saiu da mesa")
    assert(dx <= caminho.FRESTA + 0.01 and dy <= 0.01 and math.abs(uma.x - um.x) >= um.w + 0.01, onde .. "a marca " .. lado .. " não está na ponta")
  end
  return u
end

teste("em mil rodadas sorteadas, todas as pedras cabem, sem se cobrir, a cada jogada", function()
  local menor, maior, seed = caminho.MAIOR, caminho.MAIOR, 11
  for rodada = 1, 1000 do
    local state = rules.new("single", rodada, -rodada)
    local esquerda = 0
    while state.phase == "playing" do
      local moves = rules.moves(state.hands[state.turn], state.line, state.round, rules.left_to_draw(state))
      local n
      n, seed = rules.draw(seed, #moves)
      if moves[n].side == "left" then esquerda = esquerda + 1 end
      assert(rules.play(state, moves[n]))
      if rodada <= 100 and #state.line > 0 then menor, maior = math.min(menor, confere(state.line, esquerda, PEQUENA)), math.min(maior, confere(state.line, esquerda, LARGA)) coroutine.yield() end
    end
    menor, maior = math.min(menor, confere(state.line, esquerda, PEQUENA)), math.min(maior, confere(state.line, esquerda, LARGA))
    coroutine.yield()
  end
  dizer("a menor pedra em mil rodadas: " .. menor * 2 .. " por " .. menor .. "; na janela larga, " .. maior * 2 .. " por " .. maior)
end)

teste("a fila não vira ao lado de uma carroça atravessada", function()
  confere({51, 11, 10, 05, 55, 54}, 2, PEQUENA)                       -- a ponta da direita chega à beira logo depois de uma carroça
  confere({25, 56, 60, 00, 02, 23, 35, 51, 11, 10, 05, 55, 54, 44, 43, 33, 30, 04, 46, 61, 12, 24, 41}, 9, PEQUENA)
end)

teste("nem a fila mais comprida, toda de um lado só, sai da mesa", function()
  local fila = {}                                            -- as 28 numa fila que se encaixa: cada número aparece um número par de vezes
  local usada, ponta = {}, 6
  local function anda()
    if #fila == 28 then return true end
    for outro = 6, 0, -1 do
      local pedra = math.max(ponta, outro) * 10 + math.min(ponta, outro)
      if not usada[pedra] then
        local antes = ponta
        usada[pedra], fila[#fila + 1], ponta = true, ponta * 10 + outro, outro
        if anda() then return true end
        usada[pedra], fila[#fila], ponta = nil, nil, antes
      end
    end
  end
  assert(anda(), "não achei a fila inteira")
  local menor = caminho.MAIOR
  for esquerda = 0, 27 do menor = math.min(menor, confere(fila, esquerda, PEQUENA), confere(fila, esquerda, LARGA)) coroutine.yield() end
  for quantas = 1, 28 do confere(table.move(fila, 1, quantas, 1, {}), 0, PEQUENA) confere(table.move(fila, 1, quantas, 1, {}), quantas - 1, LARGA) coroutine.yield() end
  dizer("a menor pedra com as 28: " .. menor * 2 .. " por " .. menor)
end)

teste("em qualquer janela os jogadores ficam na tela, sem tapar as pedras nem as caixas dos cantos", function()
  local arranja = incluir("scripts/arranjo.lua")
  for _, janela in ipairs({{640, 360}, {960, 540}, {1024, 768}, {1280, 720}, {1280, 757}, {1920, 1080}, {2560, 1080}, {720, 720}, {720, 1280}, {1080, 2400}}) do
    local onde = janela[1] .. " por " .. janela[2] .. ": "
    local um = arranja(janela[1], janela[2])
    local x, beira = um.lugares[2].x, janela[1] / math.min(janela[1], janela[2]) * 360
    assert(x == -um.lugares[4].x and x + 37 <= beira, onde .. "o retrato sai da tela")
    assert(um.mesa.largura >= 466 and um.mesa.largura / 2 <= x - 32, onde .. "a mesa encosta no retrato")
  end
  assert(arranja(1280, 720).lugares[2].x > 550 and arranja(1280, 720).mesa.largura >= 780, "na janela larga os jogadores não foram para a beira")
end)
