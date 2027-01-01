-- SPDX-License-Identifier: MIT
-- O que os eventos perguntam ao jogo sobre um herói, para `entra` e para `cura`. Quem o chama é eventos/estado.toml, em `regras`.
local cards, party = incluir("batalha/cards.lua"), incluir("batalha/party.lua")
local all
local function read() all = all or assert(cards.load(ficha, fichas)) return all end
return {
  novo = function(name, level) return assert(party.new(read(), {name}, level)).heroes[1] end,
  cheio = function(hero) return party.stats(read(), hero) end,
}
