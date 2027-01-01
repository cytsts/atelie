-- SPDX-License-Identifier: MIT
-- O xadrez em texto: a posição em FEN, a partida em PGN e o lance como se escreve, Nf3 ou exd8=Q+. Recebe e devolve texto; não abre arquivo.
--
-- Quem lê devolve nil e o motivo quando o texto está errado. As letras das peças são as do inglês, como os dois formatos pedem.
--
-- Uma partida inteira em PGN não cabe numa chamada do motor. Chess.write_game, Chess.write_moves e Chess.read_game só começam o trabalho, e ele anda em fatias:
--
--   local writing = Chess.write_game(game, tags)
--   local text, why = Chess.continue(writing, 20)          -- a cada quadro: nil enquanto trabalha; no fim, o texto, ou false e o motivo
-- As funções entram na mesma tabela das regras: quem inclui este arquivo tem tudo.
local Chess = incluir("regras/board.lua")
Chess.Start = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"

local Letters = "PNBRQK"
local Results = {["1-0"] = true, ["0-1"] = true, ["1/2-1/2"] = true, ["*"] = true}
local Roster = {{"Event", "?"}, {"Site", "?"}, {"Date", "????.??.??"}, {"Round", "?"}, {"White", "?"}, {"Black", "?"}, {"Result", "*"}}

-- "e4" vira 55, e 55 vira "e4".
function Chess.square(name) return (name:byte(2) - 47) * 10 + name:byte(1) - 95 end
function Chess.name(square) return string.char(square % 10 + 95, square // 10 + 47) end

-- Uma partida a partir de uma posição em FEN; sem ela, da posição inicial. Sem os dois números do fim, valem 0 e 1.
function Chess.read_position(text)
  text = text or Chess.Start
  local field = {}
  for part in text:gmatch("%S+") do field[#field + 1] = part end
  if #field ~= 6 and #field ~= 4 then return nil, "FEN: são seis partes, e vieram " .. #field end
  local s, kings, rank, file = Chess.empty(), {0, 0}, 9, 2
  for letter in (field[1] .. "/"):gmatch(".") do
    if letter == "/" then
      if file ~= 10 then return nil, "FEN: a linha " .. rank - 1 .. " não tem oito casas" end
      rank, file = rank - 1, 2
    elseif letter:find("[1-8]") then
      file = file + tonumber(letter)
    else
      local piece = Letters:find(letter:upper(), 1, true)
      if not piece then return nil, "FEN: não existe a peça " .. letter end
      if file > 9 or rank < 2 then return nil, "FEN: há casas demais" end
      if piece == 1 and (rank == 2 or rank == 9) then return nil, "FEN: peão não fica na primeira nem na última linha" end
      local side = letter == letter:upper() and 1 or -1
      if piece == 6 then kings[side == 1 and 1 or 2] = kings[side == 1 and 1 or 2] + 1 end
      s.board[rank * 10 + file] = piece * side
      file = file + 1
    end
    if file > 10 then return nil, "FEN: a linha " .. rank - 1 .. " não tem oito casas" end
  end
  if rank ~= 1 then return nil, "FEN: são oito linhas" end
  if kings[1] ~= 1 or kings[2] ~= 1 then return nil, "FEN: cada lado tem um rei" end
  if field[2] ~= "w" and field[2] ~= "b" then return nil, "FEN: a vez é w ou b" end
  s.turn = field[2] == "w" and 1 or -1
  if field[3] ~= "-" then
    if not field[3]:find("^K?Q?k?q?$") then return nil, "FEN: os roques são KQkq, nesta ordem, ou -" end
    for i, one in ipairs{{"K", 26, 29, 1}, {"Q", 26, 22, 1}, {"k", 96, 99, -1}, {"q", 96, 92, -1}} do
      if field[3]:find(one[1], 1, true) then
        if s.board[one[2]] ~= 6 * one[4] or s.board[one[3]] ~= 4 * one[4] then return nil, "FEN: roque " .. one[1] .. " sem o rei ou a torre no lugar" end
        s.rights = s.rights | 1 << i - 1
      end
    end
  end
  if field[4] ~= "-" then
    if not field[4]:find(s.turn == 1 and "^[a-h]6$" or "^[a-h]3$") then return nil, "FEN: casa de passagem errada: " .. field[4] end
    s.passing = Chess.square(field[4])
    if s.board[s.passing] ~= 0 or s.board[s.passing + 10 * s.turn] ~= 0 or s.board[s.passing - 10 * s.turn] ~= -s.turn then
      return nil, "FEN: nenhum peão acabou de passar por " .. field[4]
    end
  end
  local clock, number = field[5] or "0", field[6] or "1"
  if not clock:find("^%d%d?%d?%d?$") or not number:find("^%d%d?%d?%d?%d?$") then return nil, "FEN: os dois últimos são números" end
  s.clock, s.number = math.tointeger(tonumber(clock)), math.max(math.tointeger(tonumber(number)), 1)
  Chess.settle(s)
  s.turn = -s.turn
  local wrong = Chess.in_check(s)
  s.turn = -s.turn
  if wrong then return nil, "FEN: quem acabou de jogar deixou o rei em xeque" end
  s.start = Chess.write_position(s)
  return s
end

-- A posição de agora, em FEN.
function Chess.write_position(s)
  local lines = {}
  for rank = 9, 2, -1 do
    local line, empty = "", 0
    for file = 2, 9 do
      local piece = s.board[rank * 10 + file]
      if piece == 0 then
        empty = empty + 1
      else
        local letter = Letters:sub(math.abs(piece), math.abs(piece))
        line, empty = line .. (empty > 0 and empty or "") .. (piece > 0 and letter or letter:lower()), 0
      end
    end
    lines[#lines + 1] = line .. (empty > 0 and empty or "")
  end
  local rights = ""
  for i = 1, 4 do if s.rights & 1 << i - 1 ~= 0 then rights = rights .. ("KQkq"):sub(i, i) end end
  return ("%s %s %s %s %d %d"):format(table.concat(lines, "/"), s.turn == 1 and "w" or "b", rights ~= "" and rights or "-",
    s.passing ~= 0 and Chess.name(s.passing) or "-", s.clock, s.number)
end

-- O lance possível, como se escreve: Nf3, exd5, O-O, e8=Q+, R1a3, Qh7#.
function Chess.write_move(s, move)
  local from, to, promotion = Chess.parts(move)
  local piece, text = math.abs(s.board[from]), nil
  local takes = s.board[to] ~= 0
  if piece == 6 and math.abs(to - from) == 2 then
    text = to > from and "O-O" or "O-O-O"
  elseif piece == 1 then
    takes = (to - from) % 10 ~= 0
    text = (takes and Chess.name(from):sub(1, 1) .. "x" or "") .. Chess.name(to)
    if promotion ~= 0 then text = text .. "=" .. Letters:sub(promotion, promotion) end
  else
    local other, file, rank = false, false, false           -- outra peça igual que também vai lá; na mesma coluna; na mesma linha
    for _, one in ipairs(Chess.moves(s)) do
      local start, arrive = Chess.parts(one)
      if arrive == to and start ~= from and s.board[start] == s.board[from] then
        other, file, rank = true, file or start % 10 == from % 10, rank or start // 10 == from // 10
      end
    end
    local name = Chess.name(from)
    local which = not other and "" or not file and name:sub(1, 1) or not rank and name:sub(2, 2) or name
    text = Letters:sub(piece, piece) .. which .. (takes and "x" or "") .. Chess.name(to)
  end
  Chess.make(s, move)
  local n, check = Chess.generate(s, {})
  Chess.unmake(s)
  return text .. (check and (n == 0 and "#" or "+") or "")
end

-- O lance que esse texto diz, nesta posição. Aceita também 0-0, e2-e4 e os sinais do fim, como + e !?. Peão que toma diz de que coluna sai, e x
-- só onde há o que tomar: "d5" não é exd5, nem "exe5" é e5.
function Chess.read_move(s, text)
  local bare = text:gsub("[+#!?]+$", ""):gsub("0", "O")
  local castle = bare == "O-O" and 2 or bare == "O-O-O" and -2
  local letter, file, rank, mark, target, becomes = bare:match("^([NBRQK]?)([a-h]?)([1-8]?)([x-]?)([a-h][1-8])=?([NBRQ]?)$")
  if not castle and not target then return nil, "não é um lance: " .. text end
  local piece = castle and 6 or letter == "" and 1 or Letters:find(letter, 1, true)
  if piece == 1 and file == "" then file = target:sub(1, 1) end
  local promotion = not castle and becomes ~= "" and Letters:find(becomes, 1, true) or 0
  local found
  for _, one in ipairs(Chess.moves(s)) do
    local from, to, turned = Chess.parts(one)
    local name = Chess.name(from)
    local same = math.abs(s.board[from]) == piece and turned == promotion
    if castle then
      same = same and to - from == castle
    else
      same = same and Chess.name(to) == target and (file == "" or name:sub(1, 1) == file) and (rank == "" or name:sub(2, 2) == rank)
        and not (piece == 6 and math.abs(to - from) == 2)
        and (mark ~= "x" or s.board[to] ~= 0 or piece == 1 and (to - from) % 10 ~= 0)
    end
    if same then
      if found then return nil, "mais de uma peça pode fazer " .. text end
      found = one
    end
  end
  if not found then return nil, "lance que não é possível: " .. text end
  return found
end

-- O que o PGN escreve no fim: quem venceu, empate, ou * se a partida continua.
function Chess.result(s)
  local status = Chess.status(s)
  if status == "playing" then return "*" end
  return status ~= "mate" and "1/2-1/2" or s.turn == 1 and "0-1" or "1-0"
end

local too_long = "PGN: a partida passa de " .. Chess.Longest .. " meios lances"

-- Um trabalho que anda em fatias. `run` o recebe, para contar os passos.
local function start(run)
  local job = {left = 0}
  job.work = coroutine.create(function() return run(job) end)
  return job
end

-- Um passo a mais. No fim da fatia, para aqui e continua na outra.
local function step(job)
  if job.left <= 0 then coroutine.yield() end
  job.left = job.left - 1
  return true
end

-- Trabalha mais um pouco, até `slice` passos: um passo é um lance, uma etiqueta ou um comentário. Devolve nil enquanto não acaba; depois, o que o
-- trabalho pedia ou, se não deu, false e o motivo.
function Chess.continue(job, slice)
  if coroutine.status(job.work) == "suspended" then
    job.left = slice
    local got = table.pack(coroutine.resume(job.work))
    if not got[1] then error(got[2], 0) end
    if coroutine.status(job.work) == "suspended" then return nil end
    job.got = got
  end
  return job.got[2] or false, table.unpack(job.got, 3, job.got.n)
end

local function write(job, saved, tags, result)
  if #saved.moves > Chess.Longest then return nil, too_long end
  local given, known, lines = {}, {Result = true, SetUp = true, FEN = true}, {}
  if not Results[result] then return nil, "PGN: não existe o resultado " .. result end
  for _, tag in ipairs(tags) do                             -- só grava o que Chess.read_game lê de volta
    local name, value = tag[1], tag[2]
    if not name:find("^[%w_]+$") then return nil, "PGN: nome de etiqueta só tem letra sem acento, número e _, e veio " .. name end
    if value:find("[\r\n]") then return nil, "PGN: a etiqueta " .. name .. " tem quebra de linha" end
    if given[name] then return nil, "PGN: a etiqueta " .. name .. " aparece duas vezes" end
    given[name] = value
  end
  local function put(name, value) lines[#lines + 1] = ('[%s "%s"]'):format(name, (value:gsub('[\\"]', "\\%0"))) end
  for _, tag in ipairs(Roster) do
    put(tag[1], tag[1] == "Result" and result or given[tag[1]] or tag[2])
    known[tag[1]] = true
  end
  if saved.start ~= Chess.Start then put("SetUp", "1"); put("FEN", saved.start) end
  for _, tag in ipairs(tags) do if not known[tag[1]] then put(tag[1], tag[2]) end end
  lines[#lines + 1] = ""
  local line = ""
  local function word(text)                                 -- linha de até 79 letras, como o formato pede
    if line ~= "" and #line + 1 + #text > 79 then lines[#lines + 1], line = line, "" end
    line = line == "" and text or line .. " " .. text
  end
  local replay = Chess.read_position(saved.start)
  for i, move in ipairs(saved.moves) do
    step(job)
    if replay.turn == 1 then word(replay.number .. ".") elseif i == 1 then word(replay.number .. "...") end
    word(Chess.write_move(replay, move))
    Chess.make(replay, move)
  end
  word(result)
  lines[#lines + 1] = line
  return table.concat(lines, "\n") .. "\n"
end

-- Começa a gravar a partida em PGN; Chess.continue devolve o texto. Ela pode mudar enquanto isso: grava-se como estava. `tags` é uma lista de
-- pares, {{"White", "Ana"}, {"Black", "Máquina"}}: as sete de costume saem primeiro e as outras, na ordem em que vieram. `result` é para quem
-- desiste ou combina o empate; sem ele, vale o do tabuleiro.
function Chess.write_game(s, tags, result)
  local saved = Chess.save(s)
  result = result or Chess.result(s)
  return start(function(job) return write(job, saved, tags or {}, result) end)
end

-- Começa a escrever cada lance da partida, como ele se escreve; Chess.continue devolve a lista. Ela pode mudar enquanto isso.
function Chess.write_moves(s)
  local saved = Chess.save(s)
  return start(function(job)
    local replay, list = Chess.read_position(saved.start), {}
    for i, move in ipairs(saved.moves) do
      step(job)
      list[i] = Chess.write_move(replay, move)
      Chess.make(replay, move)
    end
    return list
  end)
end

local function read(job, text)
  local tags, given, at = {}, {}, text:sub(1, 3) == "\xEF\xBB\xBF" and 4 or 1
  while step(job) do
    at = text:find("%S", at) or #text + 1
    local _, stop, name = text:find('^%[%s*([%w_]+)%s*"', at)
    if not stop then break end
    local value = ""
    while step(job) do                                      -- dentro do valor, \" é aspas e \\ é barra
      local _, next_stop, part, mark = text:find('^([^"\\\r\n]*)(["\\])', stop + 1)
      if not next_stop then return nil, "PGN: a etiqueta " .. name .. " não fecha as aspas" end
      value, stop = value .. part, next_stop
      if mark == '"' then break end
      if text:find("^[\r\n]", stop + 1) then return nil, "PGN: a etiqueta " .. name .. " tem quebra de linha" end
      value, stop = value .. text:sub(stop + 1, stop + 1), stop + 1
    end
    _, stop = text:find("^%s*%]", stop + 1)
    if not stop then return nil, "PGN: a etiqueta " .. name .. " não fecha" end
    if given[name] then return nil, "PGN: a etiqueta " .. name .. " aparece duas vezes" end
    tags[#tags + 1], given[name], at = {name, value}, value, stop + 1
  end
  local s, wrong = Chess.read_position(given.FEN)
  if not s then return nil, wrong end
  local result, depth = nil, 0
  while not result do
    step(job)
    at = text:find("%S", at)
    if not at then return nil, "PGN: falta o resultado no fim" end
    local letter = text:sub(at, at)
    local starts = at == 1 or text:sub(at - 1, at - 1) == "\n"
    local stop
    if letter == "{" then
      stop = text:find("}", at, true)
      if not stop then return nil, "PGN: um comentário não fecha" end
    elseif letter == ";" or letter == "%" and starts then
      stop = text:find("\n", at, true) or #text
    elseif letter == "(" then
      depth, stop = depth + 1, at
    elseif letter == ")" then
      if depth == 0 then return nil, "PGN: uma variante fecha sem ter aberto" end
      depth, stop = depth - 1, at
    else
      local token = text:match("^[^%s{}();]+", at)
      if not token then return nil, "PGN: não entendi " .. letter end
      if depth > 0 or token:find("^%$%d+$") or token:find("^[!?]+$") then
        stop = at + #token - 1
      elseif Results[token] then
        result, stop = token, at + #token - 1
      elseif token:find("^%d+%.*") and not token:find("^0%-0") then
        _, stop = text:find("^%d+%.*", at)
      else
        local move, why = Chess.read_move(s, token)
        if not move then return nil, ("PGN: lance %d%s: %s"):format(s.number, s.turn == 1 and "" or " das pretas", why) end
        if s.count >= Chess.Longest then return nil, too_long end
        Chess.make(s, move)
        stop = at + #token - 1
      end
    end
    at = stop + 1
  end
  if text:find("%S", at) then return nil, "PGN: há mais texto depois do resultado; leio uma partida por vez" end
  return s, tags, result
end

-- Começa a ler uma partida em PGN. Chess.continue devolve a partida, a lista das etiquetas e o resultado escrito. Comentário, variante e nota são
-- pulados.
function Chess.read_game(text) return start(function(job) return read(job, text) end) end

-- O que se guarda da partida: onde começou e os lances, só texto e números. Chess.load refaz o resto, conferindo cada lance sem gerar os outros.
function Chess.save(s) return {start = s.start, moves = table.move(s.moves, 1, s.count, 1, {})} end
function Chess.load(saved)
  if type(saved) ~= "table" or type(saved.start) ~= "string" then return nil, "partida guardada: falta onde ela começou" end
  if type(saved.moves) ~= "table" then return nil, "partida guardada: falta a lista dos lances" end
  local s, wrong = Chess.read_position(saved.start)
  if not s then return nil, wrong end
  if #saved.moves > Chess.Longest then return nil, ("partida guardada: são %d meios lances, e vai até %d"):format(#saved.moves, Chess.Longest) end
  for i, move in ipairs(saved.moves) do
    local played, why = Chess.play(s, move)
    if not played then return nil, "partida guardada: lance " .. i .. ": " .. why end
  end
  return s
end

return Chess
