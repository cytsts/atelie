# Demos

Onze jogos pequenos em 2D, na pasta `demos/`, junto com o Ateliê. São a prova do marco 0.5: ele só fecha quando os onze se jogam do menu ao
fim, no Linux e no Android.

Servem para três coisas: mostrar que o Ateliê faz jogo de verdade, ensinar como se faz e virar teste. A cada versão, todas são compiladas e
têm as partidas gravadas repetidas.

## Quais são e o que cada uma prova

| Leva | Demo | O que entra | O que ela prova |
|---|---|---|---|
| Começo | Jogo da velha | contra a máquina ou outra pessoa, placar | o caminho inteiro: menu, jogo, opções, salvar e exportar |
| Começo | Pong | dois no mesmo aparelho, ou contra a máquina | tempo real, dois toques ao mesmo tempo, som na hora certa |
| Tabuleiro | 2048 | deslizar, desfazer, recorde | peça que desliza, gesto, sorteio que se repete |
| Tabuleiro | Empurra-caixas | vinte fases nossas, desfazer até o começo | mapa de azulejos, fase em arquivo de texto |
| Tabuleiro | Damas | regra brasileira, três níveis | regra com obrigação, adversário que pensa |
| Tabuleiro | Xadrez | regra completa, três níveis, ler e gravar partida | conta pesada ao lado do jogo, sem travar a tela |
| Cartas e pedras | Dominó | quatro jogadores, em dupla ou não | informação escondida: ninguém vê a mão do outro |
| Cartas e pedras | Truco | paulista, em dupla, com pedido e blefe | máquina que blefa, e regra que varia por região |
| Cartas e pedras | Pôquer | Texas hold'em, com fichas sem valor | aposta, pote dividido, conta de mão |
| Mundo | Minimetroidvania | três habilidades, mapa, um chefe | física, câmera, salas ligadas e pontos de salvar |
| Mundo | RPG pequeno | vila, masmorra, conversa, loja, batalha por turno | montar um jogo quase sem escrever código |

Cada uma começa assim que as tarefas de que ela precisa ficam prontas. O RPG vem por último porque usa quase tudo; o que falta para ele saiu
da [comparação com o RPG Maker](comparacao-rpg-maker.md).

## Pasta de cada uma

```
demos/jogo-da-velha/
  README.md            o que é, como jogar, comandos, como rodar e exportar, créditos
  COMO-FOI-FEITO.md    passo a passo, para refazer do zero
  regras/              só a conta do jogo: não conhece tela, som nem toque
  cenas/  arte/  som/
  testes/              testes das regras e partidas gravadas
```

- **Regra separada da tela.** Assim o teste roda sem placa de vídeo, e a mesma regra pode passar para outra linguagem depois.
- **Código repetido é aceito** em duas demos. Na terceira, vira peça comum.
- Um comando cria a pasta de uma demo nova, já com tudo isso, e ela passa nos testes.

## Documentação

Toda em português do Brasil, como a do projeto. O `README.md` termina com a parte **"O que a linguagem precisou"**: o que foi fácil, o que
faltou e o que ficou feio em Lua. É dela que saem os [requisitos da Seriema](seriema.md).

O `COMO-FOI-FEITO.md` é conferido por quem não escreveu: a pessoa, ou um agente, segue só o texto e chega ao mesmo jogo.

## Limites

- **Tudo escrito do zero**, com arte, letra e som de licença aberta e crédito. O adversário do xadrez também é nosso: o Stockfish é GPL, e o
  Ateliê é MIT.
- **Nome próprio.** "Sokoban" é [marca registrada](https://sokoban.jp/), por isso a demo se chama Empurra-caixas, com fases nossas.
- **Pôquer e truco sem dinheiro**, sem compra, sem anúncio e sem prêmio. A [regra da loja](https://support.google.com/googleplay/android-developer/answer/9877032)
  trata de aposta de verdade e não fala do jogo sem dinheiro; antes de publicar um deles, conferir de novo a loja e a classificação indicativa.
- **Sem jogo pela internet** neste marco.
- Demo é para estudar. Não entram fases, personagens nem recursos além do que a tabela pede.
