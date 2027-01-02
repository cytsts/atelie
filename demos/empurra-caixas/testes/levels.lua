-- SPDX-License-Identifier: MIT
-- As fases: cada uma abre, tem solução gravada que chega ao fim, volta ao começo desfazendo, não sai em menos passos que o piso e não repete outra.
local help = incluir("testes/apoio/common.lua")
local solver = incluir("testes/apoio/solver.lua")
local solutions = incluir("testes/apoio/solutions.lua")
local rules, levels, same = help.rules, help.levels, help.same

-- Chama `check` com cada fase e a solução gravada dela. O erro diz de que fase é.
local function each(check)
  for number = 1, levels.COUNT do
    local level = assert(levels.open(number))
    local solution = solutions[number]
    local where = "fase " .. number .. ", " .. level.name .. ": "
    if not solution then
      local moves = solver.shortest(level)
      error(where .. "falta a solução em testes/apoio/solutions.lua. " .. (moves and "A mais curta tem " .. #moves .. " passos: " .. moves or "Ela não tem nenhuma"), 0)
    end
    check(level, solution, where, number)
    coroutine.yield()
  end
end

teste("são vinte ou mais, com nome diferente, e o número de fora é recusado", function()
  assert(levels.COUNT >= 20)
  local names = {}
  each(function(level, _, where, number)
    assert(not names[level.name], where .. "nome repetido")
    names[level.name] = number
  end)
  same(#solutions, levels.COUNT, "solução de fase que não há")
  for _, number in ipairs({0, levels.COUNT + 1, 1.5, "1"}) do
    local level, why = levels.open(number)
    same({level == nil, why}, {true, "não há essa fase"})
  end
end)

teste("o exemplo do README: sem partida guardada, com fase que não há e com a partida boa", function()
  local function reopen(saved)
    local level, why = levels.open(saved and saved.fase)
    local game
    if level then game, why = rules.restore(level, saved.partida) end
    if not game then level = levels.open(1); game = rules.new_game(level) end
    return level.name, game.moves, why
  end
  local first, second = levels.open(1).name, levels.open(2)
  same({reopen(nil)}, {first, "", "não há essa fase"})
  same({reopen({fase = 99})}, {first, "", "não há essa fase"})
  same({reopen({fase = 2})}, {first, "", "não é uma partida"})
  same({reopen({fase = 2, partida = help.play(second, rules.new_game(second), "rR")})}, {second.name, "rR"})
end)

-- As fases com outra leitura de arquivo.
local function levels_with(read)
  local env = {string = string, math = math, pcall = pcall, ler_texto = read}
  env.incluir = function(name) return incluir(name) end
  return incluir("regras/levels.lua", env)
end

teste("a fase errada diz o arquivo e a linha dele", function()
  local wrong = levels_with(function() return "; licença\n\nnome: Aberta\n#####\n#@$. \n#####\n" end)
  same({wrong.open(7)}, {[2] = "fases/07.txt, linha 5: a fase está aberta: andando, a pessoa sai do desenho por aqui"})
  same({levels_with(function() return "" end).open(7)}, {[2] = "fases/07.txt, linha 1: a fase está vazia"})
end)

teste("arquivo de fase que não há, ou que não é texto, é recusado com o motivo", function()
  local missing = levels_with(ler_texto)
  missing.COUNT = 99
  same({missing.open(99)}, {[2] = "a fase não abre: fases/99.txt: não há esse arquivo na pasta do projeto"})
  local broken = levels_with(function(file) error("ler_texto: " .. file .. ": não é um texto em UTF-8", 0) end)
  same({broken.open(7)}, {[2] = "a fase não abre: fases/07.txt: não é um texto em UTF-8"})
end)

teste("cada arquivo de fase diz a licença dele, na primeira linha", function()
  for number = 1, levels.COUNT do
    local file = string.format("fases/%02d.txt", number)
    assert(ler_texto(file):find("^; SPDX%-License%-Identifier: MIT\r?\n"), file .. ": falta a licença")
  end
end)

teste("a solução gravada põe todas as caixas no lugar, no último passo", function()
  each(function(level, solution, where)
    local ends = 0
    local game = help.play(level, rules.new_game(level), solution.moves, function(_, motion) ends = ends + (motion.solved and 1 or 0) end)
    assert(rules.is_solved(level, game) and ends == 1, where .. "sobrou caixa fora do lugar")
    for _, cell in ipairs(game.boxes) do assert(level.goals[cell], where .. "sobrou caixa fora do lugar") end
    same({game.moves, rules.steps(game), rules.pushes(game)}, {solution.moves, #solution.moves, solution.pushes}, where .. "a conta")
    same(rules.restore(level, help.saved(game)), game, where .. "guardada e aberta")
  end)
end)

teste("desfazer até o começo devolve a fase inicial, passando pelas mesmas partidas", function()
  each(function(level, solution, where)
    local game = rules.new_game(level)
    local passed = {game}
    game = help.play(level, game, solution.moves, function(after) passed[#passed + 1] = after end)
    coroutine.yield()
    for index = #passed - 1, 1, -1 do
      game = assert(rules.undo(level, game))
      same(game, passed[index], where .. "não voltou ao passo " .. index - 1)
      if index % 50 == 0 then coroutine.yield() end
    end
    same(game, rules.new_game(level), where .. "não voltou ao começo")
    assert(not rules.undo(level, game), where .. "ainda havia o que desfazer")
  end)
end)

teste("nenhuma fase se resolve em menos passos que o piso dela, e a gravada é a mais curta", function()
  each(function(level, solution, where)
    local moves = solver.shortest(level, solution.floor - 1)
    assert(not moves, where .. "o piso é " .. solution.floor .. ", e há solução em " .. #(moves or "") .. " passos: " .. tostring(moves))
    same(#solution.moves, solution.floor, where .. "a gravada não é a mais curta, ou o piso é baixo demais")
  end)
end)

teste("o piso nunca diminui de uma fase para a seguinte", function()
  local last = 0
  each(function(_, solution, where)
    assert(solution.floor >= last, where .. "pede menos passos que a anterior")
    last = solution.floor
  end)
end)

-- O desenho visto de um dos oito lados: o chão, as caixas e os lugares aonde se chega, sem a pessoa e sem parede sobrando em volta.
local function seen_from(level, turned, flip_x, flip_y)
  local left, right, top, bottom, inside = math.huge, 0, math.huge, 0, {[level.player] = true}
  local queue, head = {level.player}, 1
  while queue[head] do
    local x, y = (queue[head] - 1) % level.width + 1, (queue[head] - 1) // level.width + 1
    left, right, top, bottom = math.min(left, x), math.max(right, x), math.min(top, y), math.max(bottom, y)
    for _, way in ipairs({-1, 1, -level.width, level.width}) do
      local cell = queue[head] + way
      if not level.walls[cell] and not inside[cell] then inside[cell], queue[#queue + 1] = true, cell end
    end
    head = head + 1
  end
  local boxes, rows = {}, {}
  for _, cell in ipairs(level.boxes) do boxes[cell] = true end
  local wide, high = right - left + 1, bottom - top + 1
  for v = 0, (turned and wide or high) - 1 do
    local row = {}
    for u = 0, (turned and high or wide) - 1 do
      local x, y = turned and v or u, turned and u or v
      x, y = flip_x and right - x or left + x, flip_y and bottom - y or top + y
      local cell = (y - 1) * level.width + x
      row[#row + 1] = not inside[cell] and "#" or boxes[cell] and (level.goals[cell] and "*" or "$") or level.goals[cell] and "." or " "
    end
    rows[#rows + 1] = table.concat(row)
  end
  return table.concat(rows, "\n")
end

local function eight(level)
  local all = {}
  for side = 0, 7 do all[#all + 1] = seen_from(level, side & 1 > 0, side & 2 > 0, side & 4 > 0) end
  return all
end

teste("as fases são diferentes entre si, também giradas e espelhadas", function()
  local found = {}
  each(function(level, _, where, number)
    local views = eight(level)
    for _, view in ipairs(views) do
      assert(not found[view] or found[view] == number, where .. "é a fase " .. tostring(found[view]) .. " girada ou espelhada")
      found[view] = number
    end
  end)
end)

teste("a comparação reconhece a mesma fase dos oito lados, com a pessoa noutro canto e parede a mais", function()
  local function views(...) local all = {} for _, view in ipairs(eight(help.level(...))) do all[view] = true end return all end
  local first = help.level("######", "#@  ##", "# $ .#", "######")
  local same_ones = {
    {"######", "##  @#", "#. $ #", "######"}, {"######", "# $ .#", "#@  ##", "######"}, {"######", "#. $ #", "##  @#", "######"},
    {"####", "#@ #", "# $#", "#  #", "##.#", "####"}, {"####", "# @#", "#$ #", "#  #", "#.##", "####"}, {"####", "##.#", "#  #", "# $#", "#@ #", "####"},
    {"####", "#.##", "#  #", "#$ #", "# @#", "####"}, {"########", "###   ##", "### $@.#", "########"},
  }
  for index, rows in ipairs(same_ones) do assert(views(table.unpack(rows))[eight(first)[1]], "não reconheceu a " .. index) end
  assert(not views("######", "#@  ##", "#$  .#", "######")[eight(first)[1]], "confundiu com outra")
end)

teste("quem procura a solução acha a mais curta, e diz quando não há", function()
  same(solver.shortest(help.level("#######", "#@ $ .#", "#######")), "rRR")
  same(#solver.shortest(help.level("#######", "#     #", "# .$  #", "#@    #", "#######")), 5)
  same(solver.shortest(help.level("#####", "#@ .#", "#$  #", "#####")), nil, "caixa no canto")
  same(solver.shortest(help.level("######", "#@   #", "#.$$.#", "######")), nil, "uma caixa tapa a outra")
  same(solver.shortest(help.level("#######", "#@ $ .#", "#######"), 2), nil, "o limite")
  same(solver.shortest(help.level("#######", "#@ $ .#", "#######"), 3), "rRR", "o limite conta")
end)
