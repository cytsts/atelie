# Três mapas

Um campo visto de lado, uma casa vista de cima e uma gruta de 256 por 256 azulejos, ligados por passagens. Mostra como o jogo usa
[as regras do mapa](../../docs/mapa-para-o-jogo.md#no-jogador): ir de um a outro, guardar onde se está, sortear quem aparece e falar por cima do balcão.

```
python3 exemplos/mapas/criar.py ~/tres-mapas       # cria o jogo; a arte e a gruta são feitas por código
build/jogador/jogador ~/tres-mapas                 # A e D andam, espaço pula, W entra na porta, E fala
build/nucleo/mapa --arvore ~/tres-mapas            # os mapas, e aonde cada passagem leva
```

| Arquivo, em [jogo/](jogo) | O que é | Copie quando |
|---|---|---|
| [scripts/inicio.lua](jogo/scripts/inicio.lua) | começa o jogo, ou continua no mapa e no lugar guardados | sempre |
| [scripts/viagem.lua](jogo/scripts/viagem.lua) | guarda a cada chegada, acha o cristal e sorteia encontros pelo peso | como exemplo |
| [scripts/heroi.lua](jogo/scripts/heroi.lua) | o personagem de lado: a beira leva sozinha, e a porta espera o botão de cima | num jogo de plataforma |
| [scripts/heroi-de-cima.lua](jogo/scripts/heroi-de-cima.lua) | o de cima: quatro lados, e a fala por cima do balcão | num RPG |
| [mapas/](jogo/mapas) | o campo e a casa; da gruta, só o começo, porque as fileiras saem de `criar.py` | como exemplo |

O campo e a gruta dividem a cena `campo`: só o mapa troca, como de sala em sala. A casa tem a cena dela, `cenas/casa.cena.toml`, com outra física e outro
script: por ter o nome do mapa `mapas/casa.mapa.toml`, ela abre sozinha.

## O percurso

[percurso.txt](percurso.txt) é uma partida gravada que passa pelos três mapas, e termina igual toda vez. Mudou o jogo de propósito? Grave outro:

```
python3 -B testes/jogador/maps.py build/testes/jogador/atelie_game_maps_test build/nucleo/mapa --refazer
```

Entrar na gruta, que é ler o arquivo de 670 kB e pôr as pedras na física, levou 10 ms num PC de mesa, com a tela escura; cada passo nela, 0,02 ms, sem contar o
desenho. O teste `game_maps_example` mede de novo, e reprova se o passo passar de 4 ms.
