-- SPDX-License-Identifier: MIT
-- O palco da luta, com um motor de mentira: a letra de cada inimigo fica fora da barra do vizinho, com a janela deitada e em pé, até a luta maior que as fichas deixam.
local common = incluir("testes/apoio/comum.lua")
local real, window, pieces = ficha, {1280, 720}, {}
local INK = 9                                               -- do meio da letra até onde vai o traço dela, com o contorno
local nothing = function() end
for _, name in ipairs({"apagar", "tirar", "tocar", "escurecer", "abrir_tela", "fechar_tela", "mudar_na_tela", "cancelar_movimento", "deslizar", "opacidade", "fim_da_batalha"}) do _G[name] = nothing end
function janela() return window end
function criar(how) pieces[#pieces + 1] = {nome = how.nome} return #pieces end
function mudar(piece, field, value) if pieces[piece] then pieces[piece][field] = value end end
function ler() end
function texto(key) return key end

teste("a letra de um inimigo não fica sobre a barra de outro, de dois a oito", function()
  for _, size in ipairs({{1280, 720}, {480, 800}}) do
    for many = 2, 8 do
      window, pieces = size, {}
      function ficha(kind, name, field)
        if field == "inimigos_ate" then return 8 end
        if kind == "grupo" and name == "ratos" and field == "inimigos" then local all = {} for i = 1, many do all[i] = "rato-de-sal" end return all end
        return real(kind, name, field)
      end
      function grupo() return common.group(assert(common.cards.load(ficha, fichas)), 1) end
      incluir("batalha/tela.lua")
      batalha("ratos", 1) entrou_na_luta()
      local letters = 0
      for _, letter in ipairs(pieces) do
        if letter.nome == "Letra" then
          letters = letters + 1
          local x, y = letter["lugar.em"][1], letter["lugar.em"][2]
          for _, bar in ipairs(pieces) do
            if bar.nome == "Vida, o contorno" then
              local left, top = bar["lugar.em"][1], bar["lugar.em"][2]
              local apart = x + INK <= left or x - INK >= left + bar["imagem.tamanho"][1] or y + INK <= top or y - INK >= top + bar["imagem.tamanho"][2]
              assert(apart, ("com %d, em %d por %d, a letra em %g %g cobre a barra em %g %g"):format(many, size[1], size[2], x, y, left, top))
            end
          end
        end
      end
      common.equal(letters, many, "letras")
      coroutine.yield()
    end
  end
end)
