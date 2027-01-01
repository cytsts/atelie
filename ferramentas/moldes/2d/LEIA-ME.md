# NOME DO JOGO

Um jogo 2D feito no Ateliê. Ele já roda: **A** e **D**, ou as setas, andam, **espaço** pula, **F11** enche a tela e **Esc** sai.

| Arquivo | O que é |
|---|---|
| [projeto.toml](projeto.toml) | o nome, a primeira cena, a janela e quantos pontos valem um metro: aqui, 16, o lado de um azulejo |
| [cenas/inicio.cena.toml](cenas/inicio.cena.toml) | as peças da cena: céu, serras, chão, personagem e câmera. Comece por mudar a velocidade e o pulo dele, em pontos |
| [mapas/inicio.mapa.toml](mapas/inicio.mapa.toml) | o chão de azulejos |
| [scripts/heroi.lua](scripts/heroi.lua) | o que o personagem faz com cada tecla |
| [regras/animacao.lua](regras/animacao.lua) | que animação ele toca: uma conta que não conhece tela nem tecla |
| [testes/animacao.lua](testes/animacao.lua) | os testes dela: na pasta do Ateliê, `build/nucleo/testar PASTA-DESTE-JOGO` |
| [arte/heroi.quadros.toml](arte/heroi.quadros.toml) | as animações do personagem |
| `arte/*.png` | as imagens: troque pelas suas, do mesmo tamanho |

O que o molde trouxe, texto e arte, é seu: use, mude e venda sem precisar dar crédito.
