-- SPDX-License-Identifier: MIT
-- Cada texto que o jogo mostra, nos dois idiomas e com os números mais compridos: nenhuma palavra se parte, e nada fica sozinho numa linha.
local letra = incluir("testes/apoio/letra.lua")
local NOME = ler_texto("projeto.toml"):match('\nnome%s*=%s*"([^"]+)"')
local OPCOES = 790                                           -- o lugar do nome de uma opção, na janela de 480 por 800
-- A faixa do placar se divide em quatro. Numa janela de 1280 por 720, de 640 por 360 e de 480 por 800, cada parte tem esta largura.
local FAIXAS = {404, 318, 230}

for _, codigo in ipairs({"pt-BR", "en"}) do
  teste("os textos em " .. codigo .. ", no caso mais comprido de cada tela", function()
    local idioma = letra.idioma(codigo)
    local function tela(nome, textos, largura)
      return letra.tela(nome, function(qual, campo) return campo == "texto" and textos[qual] or nil end, idioma.diz, largura)
    end
    tela("menu", {nome = NOME})
    tela("nova", {})
    tela("pausa", {})
    for _, parte in ipairs(FAIXAS) do
      for _, nomes in ipairs({{"@jogo.voce", "@jogo.maquina_1"}, {"@jogo.voce", "@jogo.maquina_2"}, {"@jogo.voce", "@jogo.maquina_3"}, {"@jogo.um", "@jogo.dois"}}) do
        for _, pontos in ipairs({3, 7, 11}) do
          for _, meio in ipairs({"@jogo.ate|", "@jogo.cheia|"}) do
            local alto = tela("placar", {esquerda = nomes[1], meio = meio .. pontos, direita = nomes[2]}, function() return parte end).faixa
            assert(alto <= 2 * letra.BEIRA + letra.BOTAO, "placar: " .. idioma.diz(meio .. pontos) .. ", " .. idioma.diz(nomes[2]) .. ": mais alto que o botão, entra na quadra")
          end
        end
      end
    end
    for _, resultado in ipairs({"@fim.ganhou", "@fim.perdeu", "@fim.ganhou_1", "@fim.ganhou_2"}) do
      for _, pontos in ipairs({3, 7, 11}) do
        for outro = 0, pontos - 1 do
          for _, maior in ipairs({0, 8, 48, 148}) do
            tela("fim", {resultado = resultado, detalhe = "@fim.detalhe|" .. pontos .. "|" .. outro .. "|" .. maior})
            tela("fim", {resultado = resultado, detalhe = "@fim.detalhe|" .. outro .. "|" .. pontos .. "|" .. maior})
          end
        end
        coroutine.yield()
      end
    end
    for _, chave in ipairs({"efeitos.poeira", "efeitos.crescer"}) do letra.botao("Opções", idioma.texto(chave), OPCOES) end
    assert(idioma.falta() == "", "nenhuma tela mostrou: " .. idioma.falta())
  end)
end
