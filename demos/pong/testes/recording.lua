-- SPDX-License-Identifier: MIT
-- A gravação: a mesma dá o mesmo jogo, cabe em pouco, e a estragada é recusada. E quanto custa cada passo.
local common = incluir("testes/apoio/common.lua")
local rules, machine, recording, same = common.rules, common.machine, common.recording, common.same

-- Joga e grava. Devolve como acabou, a gravação guardada e a partida em cada passo, em texto.
local function play(seed, goal, left, right, keep)
  local tape, steps = recording.new(seed, goal), {}
  local game = common.match(seed, goal, left, right, function(after, _, a, b)
    assert(recording.add(tape, a, b))
    if keep then
      steps[#steps + 1] = common.text(after)
      if #steps % 200 == 0 then coroutine.yield() end
    end
  end)
  return game, recording.save(tape), steps
end

local function replay(saved, see)
  local run = assert(recording.replay(saved))
  while true do
    local done, why = recording.advance(run, 500, see)
    if done == nil then error(why) end
    if done then return run.game end
    coroutine.yield()
  end
end

teste("repetir a gravação dá a mesma partida em todo passo, não só o placar", function()
  for seed = 1, 6 do
    local _, saved, steps = play(seed, 2, common.skilled(seed), common.computer(machine.order[seed % 3 + 1], seed), true)
    local count = 0
    replay(saved, function(game)
      count = count + 1
      if common.text(game) ~= steps[count] then error("semente " .. seed .. ": diferente no passo " .. count) end
      if count % 200 == 0 then coroutine.yield() end
    end)
    same(count, #steps, "quantos passos")
  end
end)

teste("a mesma semente e as mesmas ordens dão o mesmo jogo; outra semente, outro", function()
  local function once(seed) return common.text({(play(seed, 3, common.simple(), common.computer("medium", 5)))}) end
  same(once(8), once(8))
  assert(once(8) ~= once(9), "a semente não muda nada")
end)

teste("a gravação interrompida, guardada pelo disco do motor e continuada é igual à inteira", function()
  for _, stop in ipairs({0, 1, 400, 4100}) do
    local whole, tape = recording.new(3), recording.new(3)
    for count = 1, 9000 do
      local left, right = count < 4200 and 0 or 300 + count // 7, count // 50 % 2 * 200 + 1
      recording.add(whole, left, right)
      recording.add(tape, left, right)
      if count == stop or stop == 0 and count == 1 then
        assert(not guardar({fita = recording.save(tape)}))
        tape = assert(recording.open(recuperar().fita))
      end
      if count % 1000 == 0 then coroutine.yield() end
    end
    same(recording.save(tape), recording.save(whole), "parada no passo " .. stop)
  end
end)

teste("uma partida contra a máquina cabe em poucos milhares de letras", function()
  local _, keys = play(4, 7, common.simple(), common.computer("medium", 4))
  dizer(#keys.orders .. " letras em " .. keys.steps // rules.STEPS .. " segundos, com teclas")
  assert(#keys.orders < 12000, "com teclas: " .. #keys.orders)
  local tape = recording.new(1)
  for count = 1, 5000 do recording.add(tape, 300 + count % 1800, 0) end
  same(#recording.save(tape).orders, 30000, "o dedo que não para: seis letras por passo")
end)

teste("cheia, a gravação avisa, para de anotar, e o que tem ainda serve", function()
  local most = recording.MOST
  recording.MOST = 3
  local tape = recording.new(1)
  for count = 1, 3 do assert(recording.add(tape, count, 0)) end
  assert(recording.add(tape, 3, 0), "a mesma ordem ainda cabe")
  same(select(2, recording.add(tape, 4, 0)), "a gravação encheu")
  local function still_full(what)                              -- a ordem da última troca também não entra: abriria um buraco no meio da partida
    for _, order in ipairs({3, 4, 3}) do
      local noted, why = recording.add(tape, order, 0)
      same(not noted and why, "a gravação encheu", what)
    end
    local saved = recording.save(tape)
    same({saved.steps, #saved.orders}, {4, 18}, what)
    return saved
  end
  assert(not guardar({fita = still_full("depois da recusa")}))
  tape = assert(recording.open(recuperar().fita))
  local saved = still_full("guardada e aberta")
  local game = rules.new_game(1)
  for _, order in ipairs({1, 2, 3, 3}) do game = rules.step(game, order, 0) end
  same(replay(saved), game, "a repetição, até onde foi")
  recording.MOST = most
end)

teste("gravação estragada é recusada, com o motivo", function()
  local function tape() return {rules = recording.RULES, seed = 1, goal = 7, steps = 5, orders = "AAAAAF"} end
  same(replay(tape()).wait, rules.PAUSE - 5, "a boa")
  local early = {
    {"rules", 99, "a gravação é de outra versão das regras"}, {"seed", -1, "a semente é um inteiro de 0 a 2^52 - 1"},
    {"goal", 0, "a partida vai de 1 a 99 pontos"}, {"goal", nil, "não diz até quantos pontos vai"}, {"orders", "AAAAA", "as ordens estão cortadas"},
    {"orders", 7, "as ordens estão cortadas"}, {"orders", "AAAAAFAA AAF", "troca 2: há uma letra que não serve"},
    {"orders", "AAAAAé", "as ordens estão cortadas"}, {"steps", -1, "não diz quantos passos tem"}, {"steps", "5", "não diz quantos passos tem"},
    {"steps", 6, "a gravação diz ter 6 passos, e tem 5"}, {"orders", "", "a gravação diz ter 5 passos, e tem 0"},
    {"orders", "AAAAAFAAAAAA", "troca 2: não dura nenhum passo"},
    {"orders", "AAAAABBlAAAE", "troca 2: essa ordem não existe"},        -- Bl é 101, a tecla com força zero
    {"orders", "AAAAABAAg1AE", "troca 2: essa ordem não existe"},        -- g1 é 2101, um a mais que o último lugar do dedo
    {"full", false, "não diz direito se encheu"},
    {"orders", ("A"):rep(recording.MOST * 6 + 6), "a gravação é comprida demais"},
  }
  for index, case in ipairs(early) do
    local saved = tape()
    saved[case[1]] = case[2]
    for _, open in ipairs({recording.replay, recording.open}) do
      local got, why = open(saved)
      same(got == nil and why, case[3], "caso " .. index)
    end
  end
  same(select(2, recording.replay(nil)), "não é uma gravação")
  local _, cut = play(3, 1, common.simple(), common.computer("easy", 1))
  cut.orders = cut.orders:sub(1, -7)
  for _, open in ipairs({recording.replay, recording.open}) do
    local got, why = open(cut)
    assert(got == nil and why:find("^a gravação diz ter %d+ passos, e tem %d+$"), "cortada numa troca inteira: " .. tostring(why))
  end
  local _, whole = play(2, 1, common.simple(), common.computer("easy", 1))
  whole.orders, whole.steps = whole.orders .. "AAAAAB", whole.steps + 1
  local ok, why = pcall(replay, whole)
  assert(not ok and why:find("a partida já acabou", 1, true), "passos depois do fim")
end)

-- A partida inteira no disco do repositório: se uma conta mudar, ou uma máquina fizer conta diferente, o fim não é este.
-- A partida que testes/percurso.txt joga na tela, com teclas, dedo e mouse, como o jogo a guardou. Mudou o percurso? Copie de novo o arquivo dela.
repetir("percurso", function(saved)
  local run = assert(recording.replay(saved.jogo.fita))
  repeat
    coroutine.yield()
    local done = recording.advance(run, 1000)
    assert(done ~= nil, "a gravação estragou")
  until done
  common.same(run.game, saved.jogo.partida, "a tela e a gravação acabaram diferentes")
  return run.game.score
end)

repetir("simples-contra-medio", function(saved)
  local checks, count = {}, 0
  local game = replay(saved, function(now)
    count = count + 1
    if count % 200 == 0 then checks[#checks + 1] = now.ball.x * 1000000 + now.ball.y end
  end)
  return {game = game, checks = checks}
end)

teste("o passo é barato, e toda chamada cabe em 800 mil instruções", function()
  local game = rules.new_game(1, 99)
  local left, right = machine.new("hard", 1), machine.new("hard", 2)
  local tape = recording.new(1, 99)
  local most = 0
  for _ = 1, 20 do
    coroutine.yield()
    local whole = restam()
    for _ = 1, 500 do
      local a, b, before = nil, nil, game
      left, a = machine.play(left, rules.view(game, 1))
      right, b = machine.play(right, rules.view(game, 2))
      game = rules.step(game, a, b)
      if not game then game = before else recording.add(tape, a, b) end
    end
    most = math.max(most, whole - restam())
  end
  dizer("o passo inteiro, com duas máquinas e a gravação: " .. most // 500 .. " instruções")
  assert(most > 1000 and most < 500 * 1000, "500 passos: " .. most)

  local saved = recording.save(tape)
  coroutine.yield()
  local whole = restam()
  local run = recording.replay(saved)
  recording.advance(run, 1000)
  local spent = whole - restam()
  dizer("repetir mil passos: " .. spent .. " instruções")
  assert(spent > 1000 and spent < 800000)

  for letters, count in pairs({AAAAAB = 1, ["AAAA__"] = 4095}) do         -- a maior, com a troca mais curta e com a mais comprida
    local long = {rules = recording.RULES, seed = 1, goal = 7, steps = recording.MOST * count, orders = letters:rep(recording.MOST)}
    coroutine.yield()
    whole = restam()
    assert(recording.save(assert(recording.open(long))).orders == long.orders and recording.replay(long))
    rules.restore(game)
    machine.restore(left)
    assert(whole - restam() < 20000, "abrir e guardar a maior: " .. whole - restam())
  end
end)
