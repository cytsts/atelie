-- SPDX-License-Identifier: MIT
-- Os avisos da batalha em português, para a tela escrever. Quem quer só o desenho e o som não precisa deste arquivo.
local words = {}

-- O nome de quem luta. Dois inimigos iguais ganham letra: Rato de sal A, Rato de sal B.
function words.name(all, fight, i)
  local hero = fight.party.heroes[i]
  if hero then return all.heroi[hero.card].nome end
  local place, same, order = i - #fight.party.heroes, 0, 0
  local card = fight.foes[place].card
  for at, foe in ipairs(fight.foes) do
    if foe.card == card then
      same = same + 1
      if at <= place then order = order + 1 end
    end
  end
  return all.inimigo[card].nome .. (same > 1 and " " .. string.char(64 + order) or "")
end

local AFFINITY = {strong = " Pegou muito bem.", weak = " Quase não pegou."}
-- {who}, {target} e {amount} são os do aviso, e {name}, o nome da ficha do tipo ao lado. Aviso sem texto não está aqui.
local TEXTS = {
  attack = {"{who} ataca.", "golpe"}, skill = {"{who}: {name}.", "golpe"}, item = {"{who} usa {name}.", "item"}, defend = {"{who} se defende."},
  miss = {"{target} escapa."}, hit = {"{target} perde {amount} de vida."}, hurt = {"{target} perde {amount} de vida: {name}.", "estado"},
  heal = {"{target} ganha {amount} de vida."}, energy = {"{target} ganha {amount} de fôlego."}, raised = {"{target} se levanta."},
  resist = {"{target} resiste: {name}.", "estado"}, state = {"{target} {name}.", "estado", "pega"}, over = {"{target}: passou, {name}.", "estado"},
  lost_turn = {"{who} perde a vez."}, fallen = {"{target} cai."}, phase = {"{name}", "fase", "aviso"}, won = {"A luta acabou."}, lost = {"A luta está perdida."}, exhausted = {"Ninguém aguenta mais lutar."},
  fled = {"O grupo foge."}, trapped = {"{who} tenta fugir, e não dá."}, xp = {"{who} ganha {amount} de experiência."},
  level = {"{who} chega ao nível {amount}."}, learned = {"{who} aprende: {name}.", "golpe"}, money = {"Dinheiro: {amount}."}, found = {"Ficou no chão: {name}.", "item"},
}

-- O texto de um aviso; nada se ele não se escreve, como a abertura da vez.
function words.say(all, fight, notice)
  local text = TEXTS[notice.what]
  if not text then return end
  local said = text[1]:gsub("{(%a+)}", function(key)
    if key == "amount" then return tostring(notice.amount) end
    if key == "name" then return all[text[2]][notice.name][text[3] or "nome"] end
    return words.name(all, fight, notice[key])
  end)
  if notice.what == "hit" then said = (notice.critical and "Em cheio! " or "") .. said .. (AFFINITY[notice.affinity] or "") end
  return said
end

return words
