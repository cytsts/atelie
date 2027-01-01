-- SPDX-License-Identifier: MIT
-- As regras: a raquete, a bola, a tabela, o ponto, o saque, o placar e a partida guardada.
local common = incluir("testes/apoio/common.lua")
local rules, same, rally, find = common.rules, common.same, common.rally, common.find
local MIDDLE = rules.HEIGHT // 2

local function step(game, left, right) return assert(rules.step(game, left or 0, right or 0)) end

-- Joga sem ninguém mexer até vir esse aviso. Devolve a partida, os avisos daquele passo e quantos passos foram.
local function wait_for(game, kind)
  for count = 1, 2000 do
    local notices
    game, notices = step(game)
    if find(notices, kind) then return game, notices, count end
  end
  error("não houve " .. kind, 2)
end

teste("a partida começa parada no meio, e o saque sai depois da espera, para quem foi sorteado", function()
  local sides, ups = {0, 0}, {0, 0}
  for seed = 1, 200 do
    local game = rules.new_game(seed)
    same({game.score, game.ball, game.winner, game.goal}, {{0, 0}, {x = 160000, y = 90000, vx = 0, vy = 0}, 0, 7})
    local after, notices, count = wait_for(game, "serve")
    same(count, rules.PAUSE, "a espera")
    same(notices, {{kind = "serve", side = game.receiver}})
    local ball = after.ball
    same(ball.vx, game.receiver == 1 and -rules.START or rules.START, "para o lado de quem recebe")
    assert(math.abs(ball.vy) * 10 >= rules.START and math.abs(ball.vy) * 10 <= rules.START * 6, "a inclinação do saque: " .. ball.vy)
    sides[game.receiver] = sides[game.receiver] + 1
    ups[ball.vy < 0 and 1 or 2] = ups[ball.vy < 0 and 1 or 2] + 1
    if seed % 20 == 0 then coroutine.yield() end
  end
  for i = 1, 2 do assert(sides[i] > 70 and ups[i] > 70, "o sorteio pende para um lado: " .. common.text({sides, ups})) end
end)

teste("pedido que não serve é recusado, com o motivo", function()
  for _, seed in ipairs({-1, 1 << 52, 1.5, "1"}) do
    same({rules.new_game(seed)}, {nil, "a semente é um inteiro de 0 a 2^52 - 1"})
    same(select(2, rules.new_game(seed)), "a semente é um inteiro de 0 a 2^52 - 1")
  end
  for _, goal in ipairs({0, 100, 2.0}) do same(select(2, rules.new_game(1, goal)), "a partida vai de 1 a 99 pontos") end
  for _, order in ipairs({-1, 101, 202, 299, rules.LAST_ORDER + 1, 1.0, "1"}) do
    local game, why = rules.step(rules.new_game(1), 0, order)
    same(game == nil and why, "essa ordem não existe", tostring(order))
  end
end)

teste("a ordem: o dedo, a tecla, e a tecla quando há os dois", function()
  same(rules.order(), 0, "nada")
  same(rules.order(nil, 0), 0, "tecla solta")
  same({rules.order(nil, -1), rules.order(nil, 1), rules.order(nil, 0.5), rules.order(nil, 9)}, {1, 201, 151, 201})
  same({rules.order(0), rules.order(90), rules.order(180), rules.order(-50), rules.order(1 / 0)}, {300, 1200, 2100, 300, 2100})
  same(rules.order(90, 1), 201, "com os dois")
  same(rules.order(90, 0), 1200, "tecla solta, com o dedo")
  same({rules.order(0 / 0), rules.order(90, 0 / 0)}, {0, 1200}, "o que não é número não vale")
  for tenth = 0, 1800 do assert(rules.is_order(rules.order(tenth / 10)) and rules.order(tenth / 10) == 300 + tenth, tenth) end
end)

teste("a raquete vai ao dedo sem saltar, na velocidade da tecla, e não passa dele nem da quadra", function()
  local by_key, by_finger = rules.new_game(1), rules.new_game(1)
  for count = 1, 30 do
    by_key, by_finger = step(by_key, rules.order(nil, 1), rules.order(nil, -1)), step(by_finger, rules.order(180), rules.order(0))
    local down = math.min(MIDDLE + count * rules.PADDLE_SPEED, rules.HEIGHT - rules.PADDLE)
    same(by_key.paddles, {down, rules.HEIGHT - down}, "a tecla, passo " .. count)
    same(by_finger.paddles, by_key.paddles, "o dedo, passo " .. count)
  end
  local near = rules.new_game(1)
  for _ = 1, 3 do near = step(near, rules.order(95.5), rules.order(nil, 0.25)) end
  same(near.paddles, {95500, MIDDLE + 3000}, "para no dedo; e a alavanca pela metade anda menos")
end)

teste("os dois lados mandam no mesmo passo, um com o dedo e o outro com a tecla", function()
  local game = step(rules.new_game(1), rules.order(20), rules.order(nil, 1))
  same(game.paddles, {MIDDLE - 4000, MIDDLE + 4000})
end)

teste("um passo não mexe na partida que recebeu", function()
  local game = rally({x = 16000, y = MIDDLE, vx = -2500, vy = 125})
  local before = common.text(game)
  step(game, 1, 201)
  same(common.text(game), before)
end)

teste("a bola não atravessa a raquete em velocidade nenhuma, de nenhum lugar", function()
  for speed = 1000, 400000, 1733 do
    for start = 0, 3 do
      for side = 1, 2 do
        local x = rules.PLANE + 1 + start * 37001
        local ball = {x = side == 1 and x or rules.WIDTH - x, y = MIDDLE + 5000, vx = side == 1 and -speed or speed, vy = speed // 100}
        local game = rally(ball)
        if side == 1 then game.paddles[2] = rules.PADDLE else game.paddles[1] = rules.PADDLE end
        local hit
        for _ = 1, 200 do
          local notices
          game, notices = step(game)
          if #notices > 0 then hit = notices[1] break end
        end
        same(hit and {hit.kind, hit.side, hit.x}, {"paddle", side, side == 1 and rules.PLANE or rules.WIDTH - rules.PLANE}, "a " .. speed .. " por passo, de " .. x)
      end
    end
    coroutine.yield()
  end
end)

teste("a raquete pega até a beira, e nem um milésimo a mais", function()
  for _, side in ipairs({-1, 1}) do
    for away, want in pairs({[rules.REACH] = "paddle", [rules.REACH + 1] = "point"}) do
      -- em cima do plano depois deste passo; sem subir nem descer, para medir só a beira
      local game = rally({x = rules.PLANE + 2500, y = MIDDLE + side * away, vx = -2500, vy = 0})
      local notices
      repeat game, notices = step(game) until notices[1]
      same(notices[1].kind, want, "a " .. away .. " do meio")
    end
  end
end)

teste("o lugar da batida muda o ângulo: do meio sai quase reta, da beira a 45 graus, sempre para o lado da beira", function()
  local last
  for away = -rules.REACH, rules.REACH, 500 do
    local after, notices = step(rally({x = rules.PLANE + 1000, y = MIDDLE + away, vx = -2500, vy = 0}))
    local hit = find(notices, "paddle")
    same({hit.y, hit.offset}, {MIDDLE + away, away < 0 and -(-away * 1000 // rules.REACH) or away * 1000 // rules.REACH}, "onde bateu")
    same(after.ball.vx, rules.pace(1), "volta para o outro lado")
    assert(not last or after.ball.vy >= last, "a inclinação não cresce com o lugar")
    last = after.ball.vy
    if away == -rules.REACH then same(last, -rules.pace(1), "a beira de cima") end
  end
  same(last, rules.pace(1), "a beira de baixo")
  for _, falling in ipairs({-1, 1}) do
    local after = step(rally({x = rules.PLANE + 1000, y = MIDDLE, vx = -2500, vy = falling}))
    same(after.ball.vy, falling * rules.pace(1) * rules.FLATTEST // 1000, "bem no meio, segue para onde ia")
  end
end)

teste("a bola acelera a cada raquete, até o teto, e volta ao começo no ponto seguinte", function()
  local game = step(rally({x = rules.PLANE + 1, y = MIDDLE + 800, vx = -2500, vy = 125}))
  local last = game.ball.vx
  while game.hits < 40 do
    local y, hits = game.ball.y, game.hits
    game = step(game, rules.aim(y), rules.aim(y))
    if game.hits > hits then
      local now = math.abs(game.ball.vx)
      same(now, math.min(last + rules.GAIN, rules.TOP), "batida " .. game.hits)
      last = now
      coroutine.yield()
    end
  end
  same(last, rules.TOP, "o teto")
  game.paddles = {rules.PADDLE, rules.PADDLE}
  game.ball.y, game.ball.vy = rules.HEIGHT - rules.BALL, 250
  game = wait_for(wait_for(game, "point"), "serve")
  same({math.abs(game.ball.vx), game.hits}, {rules.START, 0}, "no saque seguinte")
end)

teste("a tabela devolve a bola por dentro da quadra, com o lugar certo", function()
  for _, case in ipairs({{y = 3500, vy = -2000, side = "top"}, {y = rules.HEIGHT - 3500, vy = 2000, side = "bottom"}}) do
    local after, notices = step(rally({x = 100000, y = case.y, vx = 2500, vy = case.vy}))
    same(notices, {{kind = "wall", side = case.side, x = 101250}})       -- mil dos dois mil de altura, na metade do passo
    same(after.ball, {x = 102500, y = case.y, vx = 2500, vy = -case.vy}) -- desceu mil e subiu mil
  end
end)

teste("passou da raquete, é ponto do outro: placar, aviso, e o saque seguinte vai para quem fez", function()
  for side = 1, 2 do
    local game = rally({x = side == 1 and 30000 or 290000, y = 150000, vx = side == 1 and -2500 or 2500, vy = 125})
    local after, notices, count = wait_for(game, "point")
    local other = 3 - side
    same({notices[1].side, after.score[other], after.score[side], after.receiver}, {other, 1, 0, other})
    same(count, 13, "sai inteira antes de contar")                       -- 30 mil mais meia bola, a 2.500 por passo
    same({after.ball.x, after.ball.vx, after.wait}, {160000, 0, rules.PAUSE})
  end
end)

teste("a partida acaba no ponto pedido, avisa uma vez, e não anda mais", function()
  for _, goal in ipairs({1, 3}) do
    local game = rules.new_game(5, goal)
    local ends, points = 0, 0
    while game.winner == 0 do
      local notices
      game, notices = step(game, 1, 1)
      if find(notices, "point") then points = points + 1 end
      if find(notices, "over") then ends = ends + 1 same(notices[#notices], {kind = "over", side = game.winner}) end
      if points > 0 then coroutine.yield() end
    end
    same({ends, game.score[game.winner], points}, {1, goal, game.score[1] + game.score[2]})
    local more, why = rules.step(game, 0, 0)
    same(more == nil and why, "a partida já acabou")
  end
end)

teste("a bola nunca fica quase em pé nem reta, e sempre anda de uma ponta à outra", function()
  local most = 0
  for round = 1, 40 do
    local since, heading = 0, 0
    common.match(round, 3, common.simple(), common.skilled(round), function(game)
      local ball = game.ball
      since = since + 1
      if game.wait > 0 or game.winner ~= 0 then since, heading = 0, 0 return end
      assert(math.abs(ball.vy) <= math.abs(ball.vx), "mais de 45 graus")
      assert(math.abs(ball.vy) * 1000 >= math.abs(ball.vx) * rules.FLATTEST, "reta demais")
      assert(ball.y >= rules.BALL and ball.y <= rules.HEIGHT - rules.BALL, "fora da quadra")
      if ball.vx * heading <= 0 then since, heading = 0, ball.vx end
      most = math.max(most, since)
    end)
    coroutine.yield()
  end
  assert(most > 50 and most <= rules.WIDTH // rules.START, "uma travessia levou " .. most .. " passos")
end)

teste("os quatro cantos são iguais: a jogada no espelho dá o espelho da jogada", function()
  local seed = 77
  local function draw(n) local got got, seed = rules.draw(seed, n) return got end
  local hits = 0
  for _ = 1, 150 do
    local vx, x, y = 2500 + 100 * draw(25), 20000 + draw(280000), 2500 + draw(175000)
    local vy = draw(2 * vx) - vx
    local a = {20000 + draw(140000), 20000 + draw(140000)}
    local plain = rally({x = x, y = y, vx = vx, vy = vy}, a[1], a[2])
    local across = rally({x = rules.WIDTH - x, y = y, vx = -vx, vy = vy}, a[2], a[1])
    local upside = rally({x = x, y = rules.HEIGHT - y, vx = vx, vy = -vy}, rules.HEIGHT - a[1], rules.HEIGHT - a[2])
    for _ = 1, 150 do
      local first, second = draw(1801) + 299, draw(1801) + 299
      plain, across, upside = step(plain, first, second), step(across, second, first), step(upside, 2400 - first, 2400 - second)
      if plain.score[1] + plain.score[2] > 0 then break end
      local ball = plain.ball
      same(across.ball, {x = rules.WIDTH - ball.x, y = ball.y, vx = -ball.vx, vy = ball.vy}, "de um lado para o outro")
      same(upside.ball, {x = ball.x, y = rules.HEIGHT - ball.y, vx = ball.vx, vy = -ball.vy}, "de cima para baixo")
      hits = math.max(hits, plain.hits)
    end
    same({across.score, upside.score}, {{plain.score[2], plain.score[1]}, plain.score}, "o placar")
    coroutine.yield()
  end
  assert(hits >= 2, "nenhuma jogada teve duas batidas")
end)

-- ---- Guardar

teste("guardar no meio do ponto, abrir e continuar dá no mesmo, também pelo disco do motor", function()
  for round = 1, 12 do
    local past, kept = {}, {}
    local ended = common.match(round, 2, common.simple(), common.computer("medium", round), function(game, _, left, right)
      past[#past + 1] = {left, right}
      if game.hits == 2 and not kept.rally then kept.rally = {game, #past} end
      if game.wait == 30 and #past > 200 then kept.pause = {game, #past} end
    end)
    kept.over = {ended, #past}
    for name, saved in pairs(kept) do
      assert(not guardar({pong = saved[1]}))
      local game = assert(rules.restore(recuperar().pong))
      for i = saved[2] + 1, #past do
        game = step(game, past[i][1], past[i][2])
        if i % 500 == 0 then coroutine.yield() end
      end
      same(game, ended, name .. ", semente " .. round)
    end
  end
end)

teste("abrir dá uma partida nova, que não divide nada com a guardada", function()
  local saved = rally({x = 50000, y = 50000, vx = 2500, vy = 500})
  local game = rules.restore(saved)
  saved.ball.x, saved.score[1], saved.paddles[2] = 1, 5, 0
  same({game.ball.x, game.score[1], game.paddles[2]}, {50000, 0, MIDDLE})
end)

teste("partida estragada é recusada, com o motivo", function()
  local cases = {
    {"goal", 0, "não diz até quantos pontos vai"}, {"goal", "7", "não diz até quantos pontos vai"},
    {"score", {0, 8}, "o placar não existe"}, {"score", {0}, "o placar não existe"}, {"score", {0, 0, 0}, "o placar não existe"},
    {"score", 3, "o placar não existe"}, {"score", {0, 1.0}, "o placar não existe"},
    {"winner", 3, "não diz se alguém ganhou"}, {"winner", 1, "o placar e o vencedor não combinam"}, {"score", {7, 0}, "o placar e o vencedor não combinam"},
    {"paddles", {90000, 15999}, "uma raquete está fora da quadra"}, {"paddles", false, "uma raquete está fora da quadra"},
    {"wait", 61, "a espera do saque não existe"}, {"wait", -1, "a espera do saque não existe"},
    {"wait", 5, "a bola tinha de estar parada no meio"},
    {"receiver", 0, "não diz para quem vai o saque"}, {"seed", 1 << 52, "a semente não serve"}, {"seed", -1, "a semente não serve"},
    {"hits", -1, "a conta de batidas não existe"}, {"hits", 3, "a velocidade da bola não é a de 3 batidas"},
    {"ball", 1, "falta a bola"}, {"ball", {x = 50000, y = 2499, vx = 2500, vy = 500}, "a bola está fora da quadra"},
    {"ball", {x = 322501, y = 50000, vx = 2500, vy = 500}, "a bola está fora da quadra"},
    {"ball", {y = 50000, vx = 2500, vy = 500}, "a bola está fora da quadra"},
    {"ball", {x = 50000, y = 50000, vx = 0, vy = 500}, "a velocidade da bola não é a de 0 batidas"},
    {"ball", {x = 50000, y = 50000, vx = 2500, vy = 2501}, "a bola vai numa inclinação que não existe"},
    {"ball", {x = 50000, y = 50000, vx = 2500, vy = 124}, "a bola vai numa inclinação que não existe"},
  }
  for index, case in ipairs(cases) do
    local game = rally({x = 50000, y = 50000, vx = 2500, vy = 500})
    assert(rules.restore(game))
    game[case[1]] = case[2]
    local got, why = rules.restore(game)
    same(got == nil and why, case[3], "caso " .. index .. ", " .. case[1])
  end
  same(select(2, rules.restore("x")), "não é uma partida")
  local over = rally({x = 160000, y = 90000, vx = 0, vy = 0})
  over.score, over.winner = {7, 2}, 1
  assert(rules.restore(over))
  over.wait = 1
  same(select(2, rules.restore(over)), "a espera do saque não existe", "acabada não espera saque")
end)
