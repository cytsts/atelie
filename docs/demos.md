# Demos

Onze jogos pequenos em 2D, na pasta `demos/`, junto com o Ateliê. São a prova do marco 0.5: ele só fecha quando os onze se jogam do menu ao
fim, no Linux desktop. O Android vem numa 0.5.x seguinte, com as mesmas partidas gravadas.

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

## Como se confere

Em todas: jogar do menu ao fim, com salvar e voltar, e a mesma partida gravada termina no mesmo estado em toda rodada. No celular, quando o Android voltar, a conferência é a mesma.

**Contar sequências de lances.** Em damas e xadrez, um programa joga todos os lances possíveis até uma profundidade e conta as sequências; a
mesma posição alcançada por dois caminhos conta duas vezes. Contagem errada prova que há defeito. Contagem certa **não** prova que não há: um
lance a menos e um a mais se compensam. Por isso são várias posições, em todas as profundidades até a da tabela, e cada regra tem ainda o
teste dela. No xadrez são as seis posições da [Chess Programming Wiki](https://www.chessprogramming.org/Perft_Results), que passam por roque,
tomada de passagem e promoção:

| Posição | Profundidade | Sequências |
|---|---|---|
| 1, a inicial | 5 | 4.865.609 |
| 2 | 4 | 4.085.603 |
| 3 | 4 | 43.238 |
| 4 | 4 | 422.333 |
| 5 | 4 | 2.103.487 |
| 6 | 4 | 3.894.594 |

Têm teste próprio, no xadrez, o lance de cada peça, roque, tomada de passagem, promoção, mate, afogamento, repetição, cinquenta lances e falta
de peças; nas damas, captura obrigatória, lei da maioria, dama que anda longe, promoção e empate.

**Níveis da máquina.** Em cem partidas, trocando de lado, cada nível faz pelo menos 60 pontos contra o de baixo: vitória vale um, empate, meio.
A máquina pensa por número de contas, não por tempo. Assim ela joga igual num celular mais lento, e a partida gravada se repete.

**Mão escondida.** Dominó, truco e pôquer: com a mesma semente, trocam-se só as cartas ou pedras que a máquina não vê. A decisão dela tem de
ser a mesma. Se mudar, ela está espiando.

**Blefe no truco.** Blefe é pedir com mão que ganha menos de uma em cada três, em mil sorteios das cartas que faltam. Abaixo de 5% dos pedidos,
a máquina não blefa; acima de 30%, ela pede à toa.

**Mãos do pôquer.** As 2.598.960 mãos de cinco cartas se dividem assim:

| Mão | Quantas | Mão | Quantas |
|---|---|---|---|
| sequência real | 4 | sequência | 10.200 |
| sequência do mesmo naipe | 36 | trinca | 54.912 |
| quadra | 624 | dois pares | 123.552 |
| trinca com par | 3.744 | um par | 1.098.240 |
| mesmo naipe | 5.108 | carta alta | 1.302.540 |

## Limites

- **Tudo escrito do zero**, com arte, letra e som de licença aberta e crédito. O adversário do xadrez também é nosso: o Stockfish é GPL, e o
  Ateliê é MIT.
- **Nome próprio.** "Sokoban" é [marca registrada](https://sokoban.jp/), por isso a demo se chama Empurra-caixas, com fases nossas.
- **Pôquer e truco sem dinheiro**, sem compra, sem anúncio e sem prêmio. A [regra da loja](https://support.google.com/googleplay/android-developer/answer/9877032)
  trata de aposta de verdade e não fala do jogo sem dinheiro; antes de publicar um deles, conferir de novo a loja e a classificação indicativa.
- **Sem jogo pela internet** neste marco.
- Demo é para estudar. Não entram fases, personagens nem recursos além do que a tabela pede.
