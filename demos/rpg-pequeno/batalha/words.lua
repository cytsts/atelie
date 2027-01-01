-- SPDX-License-Identifier: MIT
-- Os avisos da batalha em palavras, para a tela escrever. Quem quer só o desenho e o som não precisa deste arquivo.
-- `text` é a função `texto` do jogo: quem chama a dá, e os textos ficam em idiomas/, com a chave luta.AVISO.
local words = {}

-- O nome que está na ficha, no idioma de agora.
function words.of(said, text) return said:sub(1, 1) == "@" and text(said:sub(2)) or said end

-- Que letra leva um inimigo que tem outro igual na luta: 1 é A. Nada, se só há um.
function words.letter(fight, i)
  local place, same, order = i - #fight.party.heroes, 0, 0
  if place < 1 then return end
  for at, foe in ipairs(fight.foes) do
    if foe.card == fight.foes[place].card then
      same = same + 1
      if at <= place then order = order + 1 end
    end
  end
  return same > 1 and order or nil
end

-- O nome de quem luta. Dois inimigos iguais ganham letra: Rato de sal A, Rato de sal B.
function words.name(all, fight, i, text)
  local hero, letter = fight.party.heroes[i], words.letter(fight, i)
  if hero then return words.of(all.heroi[hero.card].nome, text) end
  return words.of(all.inimigo[fight.foes[i - #fight.party.heroes].card].nome, text) .. (letter and " " .. string.char(64 + letter) or "")
end

-- O que entra em cada texto, na ordem de {1}, {2} e {3}: alguém do aviso, a quantia dele, ou o nome da ficha do tipo escrito. Aviso que não está aqui não se escreve.
local TEXTS = {
  attack = {"who"}, skill = {"who", "golpe"}, item = {"who", "item"}, defend = {"who"}, miss = {"target"}, hit = {"target", "amount"},
  hurt = {"target", "amount", "estado"}, heal = {"target", "amount"}, energy = {"target", "amount"}, raised = {"target"}, resist = {"target", "estado"},
  state = {"target", "estado pega"}, over = {"target", "estado passa"}, lost_turn = {"who"}, fallen = {"target"}, won = {}, lost = {}, exhausted = {}, fled = {},
  trapped = {"who"}, xp = {"who", "amount"}, level = {"who", "amount"}, learned = {"who", "golpe"}, money = {"amount"}, found = {"item"},
}

-- O texto de um aviso; nada se ele não se escreve, como a abertura da vez.
function words.say(all, fight, notice, text)
  if notice.what == "phase" then return words.of(all.fase[notice.name].aviso, text) end
  local wanted, parts = TEXTS[notice.what], {}
  if not wanted then return end
  for i, part in ipairs(wanted) do
    local kind, field = part:match("^(%S+) ?(%S*)$")
    if part == "amount" then parts[i] = notice.amount
    elseif part == "who" or part == "target" then parts[i] = words.name(all, fight, notice[part], text)
    else parts[i] = words.of(all[kind][notice.name][field ~= "" and field or "nome"], text) end
  end
  local said = text("luta." .. notice.what, table.unpack(parts))
  if notice.what == "hit" then
    if notice.affinity == "strong" or notice.affinity == "weak" then said = text("luta." .. notice.affinity, said) end
    if notice.critical then said = text("luta.critical", said) end
  end
  return said
end

return words
