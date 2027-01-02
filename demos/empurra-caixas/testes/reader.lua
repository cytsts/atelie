-- SPDX-License-Identifier: MIT
-- O que se lê de uma fase, e cada defeito recusado com a linha e o motivo.
local help = incluir("testes/apoio/common.lua")
local reader, same = help.reader, help.same

local function refused(why, text)
  local level, got = reader.read(text)
  assert(level == nil, "devia ser recusada: " .. why)
  same(got, why)
end

teste("os sete sinais, o nome e a beira torta", function()
  local level = assert(reader.read("nome: A prova \n\n  ####\n###+ #\n# $* #\n#  ###\n####\n\n"))
  same({level.name, level.width, level.height, level.player, level.boxes}, {"A prova", 6, 5, 10, {15, 16}})
  same(level.drawing, "  ####\n###+ #\n# $* #\n#  ###\n####")
  local walls, goals, corners = "", {}, {}
  for cell = 1, level.width * level.height do
    walls = walls .. (level.walls[cell] and "#" or " ")
    if level.goals[cell] then goals[#goals + 1] = cell end
    if level.corners[cell] then corners[#corners + 1] = cell end
  end
  same(walls, "  ####" .. "###  #" .. "#    #" .. "#  ###" .. "####  ")
  same({goals, corners}, {{10, 16}, {11, 14, 17, 20, 21}})
end)

teste("diz que casas são de dentro: o resto sem parede é o lado de fora", function()
  local level = assert(reader.read("nome: X\n  ####\n###@.#\n# $  #\n# ####\n###"))
  local seen = ""
  for cell = 1, level.width * level.height do
    assert(type(level.inside[cell]) == "boolean", "casa sem resposta")
    seen = seen .. (level.inside[cell] and "i" or level.walls[cell] and "#" or " ")
  end
  same(seen, "  ####" .. "###ii#" .. "#iiii#" .. "#i####" .. "###   ")
  level = help.level("#######", "#@$.# #", "#######")
  same({level.inside[13], level.walls[13]}, {false, false}, "buraco fechado, aonde não se chega, não é de dentro")
end)

teste("fim de linha do Windows e espaço sobrando no fim não mudam a fase", function()
  local plain = assert(reader.read("nome: Igual\n####\n#@ ##\n#$. #\n#####"))
  same(reader.read("nome: Igual\r\n####  \r\n#@ ##\r\n#$. #   \r\n#####\r\n"), plain)
end)

teste("a marca que alguns editores põem no começo do arquivo não conta", function()
  local text = "; licença\nnome: Igual\n#####\n#@$.#\n#####\n"
  same(reader.read("\u{FEFF}" .. text), reader.read(text))
  refused("linha 1: a fase começa com o nome dela, como 'nome: A ponte'", "\u{FEFF}\u{FEFF}" .. text)  -- uma só
end)

teste("sem nome, sem desenho, vazia", function()
  refused("linha 1: a fase está vazia", "")
  refused("linha 2: a fase começa com o nome dela, como 'nome: A ponte'", "\n#####\n#@$.#\n#####")
  refused("linha 1: a fase começa com o nome dela, como 'nome: A ponte'", "nome:\n#####\n#@$.#\n#####")
  refused("linha 1: falta o desenho", "nome: Nada")
end)

teste("sinal que não existe diz a coluna", function()
  refused("linha 3: coluna 3: só valem os sinais # $ . @ * + e o espaço", "nome: X\n#####\n#@b.#\n#####")
  refused("linha 3: coluna 2: só valem os sinais # $ . @ * + e o espaço", "nome: X\n#####\n#\t@$.#\n#####")
end)

teste("caixas e lugares em número diferente", function()
  refused("linha 4: caixas e lugares têm de ser em número igual: são 2 e 1, e a sobra começa aqui", "nome: X\n######\n#@$. #\n# $  #\n######")
  refused("linha 3: caixas e lugares têm de ser em número igual: são 1 e 2, e a sobra começa aqui", "nome: X\n######\n#@$..#\n######")
end)

teste("sem pessoa, com duas, sem caixa, já resolvida", function()
  refused("linha 2: o desenho que começa aqui não tem pessoa: falta um @, ou um + se ela está num lugar", "nome: X\n#####\n# $.#\n#####")
  refused("linha 4: coluna 2: é a segunda pessoa, e a fase tem uma só", "nome: X\n#####\n#@$.#\n#+$ #\n#####")
  refused("linha 2: o desenho que começa aqui não tem caixa", "nome: X\n#####\n#@  #\n#####")
  refused("linha 2: o desenho que começa aqui já está resolvido", "nome: X\n#####\n#@* #\n#####")
end)

teste("aberta para fora, em cada lado", function()
  refused("linha 2: a fase está aberta: andando, a pessoa sai do desenho por aqui", "nome: X\n## ###\n#@ $.#\n######")
  refused("linha 4: a fase está aberta: andando, a pessoa sai do desenho por aqui", "nome: X\n######\n#@ $.#\n## ###")
  refused("linha 3: a fase está aberta: andando, a pessoa sai do desenho por aqui", "nome: X\n######\n @ $.#\n######")
  refused("linha 3: a fase está aberta: andando, a pessoa sai do desenho por aqui", "nome: X\n######\n#@ $.\n######")
end)

teste("caixa ou lugar aonde a pessoa não chega", function()
  refused("linha 3: a pessoa não chega a esta caixa", "nome: X\n########\n#@ .#$ #\n########")
  refused("linha 3: a pessoa não chega a este lugar", "nome: X\n########\n#@ $#. #\n########")
end)

teste("linha vazia no meio, e desenho grande demais", function()
  refused("linha 5: sobrou texto depois do desenho, que não tem linha vazia no meio", "nome: X\n#####\n#@$.#\n\n#####")
  refused("linha 2: o desenho tem no máximo 32 casas de largura", "nome: X\n" .. ("#"):rep(33))
  refused("linha 34: o desenho tem no máximo 32 linhas", "nome: X\n" .. ("#\n"):rep(33))
end)

teste("linha e texto compridos demais são recusados antes de ler", function()
  local spaces = (" "):rep(100000)
  refused("linha 1: o texto da fase tem no máximo 8192 letras", "nome: X\n#####\n#@$.#" .. spaces .. "#\n#####")
  refused("linha 3: a linha tem no máximo 200 letras", "nome: X\n#####\n#@$.#" .. (" "):rep(200) .. "#\n#####")
  refused("linha 1: a linha tem no máximo 200 letras", "nome: " .. ("X"):rep(195) .. "\n#####\n#@$.#\n#####")
  assert(reader.read("nome: X\n#####\n#@$.#" .. (" "):rep(195) .. "\n#####"))
end)

teste("recado antes do desenho não conta, mas a linha dele sim; no desenho não pode", function()
  local plain = assert(reader.read("nome: X\n#####\n#@$.#\n#####"))
  same(reader.read("; licença\n\nnome: X\n; do lado esquerdo\n#####\n#@$.#\n#####"), plain)
  refused("linha 5: a fase está aberta: andando, a pessoa sai do desenho por aqui", "; licença\n;\nnome: X\n#####\n#@$. \n#####")
  refused("linha 3: coluna 1: só valem os sinais # $ . @ * + e o espaço", "nome: X\n#####\n; aqui\n#@$.#\n#####")
end)

teste("a maior fase se lê numa chamada só", function()
  local rows = {"#" .. ("$"):rep(30) .. "#"}
  for y = 2, 30 do rows[y] = "#" .. (" "):rep(30) .. "#" end
  rows[2], rows[30] = "#@" .. (" "):rep(29) .. "#", "#" .. ("."):rep(30) .. "#"
  local text = "nome: X\n" .. ("#"):rep(32) .. "\n" .. table.concat(rows, "\n") .. "\n" .. ("#"):rep(32)
  coroutine.yield()
  assert(reader.read(text))
end)
