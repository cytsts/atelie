# Como foi feito o Dominó

Passo a passo para refazer do zero, com o Ateliê compilado. As regras vieram antes da tela, e foram provadas sem ela.

## 1. As regras

Em `regras/rules.lua`, sem nada de tela. A pedra é um número de dois algarismos, e o estado, uma tabela só de números, textos e listas.

- `new(modo, semente, semente_da_maquina)` distribui; `moves(mao, mesa, rodada)` dá as jogadas; `play(estado, jogada)` joga, ou diz por que não.
- `view(estado, jogador)` é o que um jogador vê. `next_round(estado)` distribui a rodada seguinte.

## 2. A máquina

Em `regras/machine.lua`, com três níveis. `decide(visao, nivel, semente)` devolve a jogada e a semente seguinte. Ela só recebe a visão.

## 3. Os testes das regras

Em `testes/`. O mais importante troca as pedras escondidas e cobra a mesma decisão. Rode `build/nucleo/testar demos/domino`.

## 4. O resto da pasta

```
python3 ferramentas/novo.py "Dominó" --demo mesa --em demos
```

A pasta já existia, com as regras: entrou só o que faltava. Apague `arte/palito.png` e os sons `peca.wav` e `voltar.wav`. `comum/` não se muda.

## 5. O caminho das pedras

Em `scripts/caminho.lua`, também sem tela, com teste em `testes/caminho.lua`. Partindo do meio, um braço cuida das pedras da direita e desce; o outro, das da esquerda, e sobe. Cada pedra encosta
na de antes; a carroça fica atravessada. Ao chegar na beira, uma pedra fica em pé e a fila volta. Se não cabe, tenta de novo com a pedra menor. O teste joga mil rodadas e cobra que nenhuma pedra
saia do espaço nem fique em cima de outra.

O espaço tem 620 por 404 pontos, e a pedra, de 50 a 24 no lado curto. Os 620 não são à toa: numa janela de 640 por 360, o que passa disso fica atrás das caixas de `placar`. A mão e os outros três cabem na mesma largura.

## 6. A arte

Em `arte/pintar.py`. Uma folha tem as 28 pedras, com o número maior na linha e o menor na coluna, e outra tem as mesmas, menores, para a mesa: assim nenhuma fica borrada.

| Imagem | O que é |
|---|---|
| `pedras.png` | 7 por 7 casas de 176 por 92: marfim, com sombra, e cada número numa cor escura |
| `pedras-da-mesa.png` | a mesma, a 0,6 do tamanho |
| `verso.png` | a pedra virada, azul, com um losango |
| `lugar-LETRA-LADO.png` | um disco com a inicial, de aro amarelo para o seu lado e coral para o outro |
| `vez.png`, `passou.png` | o anel da vez, e o balão de quem passa |
| `ponta.png` | o sinal de mais, onde a pedra pode ir |
| `bordado.png` | uma faixa bordada, acima e abaixo da mesa: aparece só na janela em pé |
| `fundo.png`, `foco.png` | o pano verde, mais claro no meio, e um canto do foco |

Rode `python3 arte/pintar.py`.

## 7. As cenas

Nas duas, a câmera do molde e o bordado, em `y = -392` e `392`: fora do que se vê com a janela deitada. Na do menu há uma roda de 14 pedras em volta do quadro, que encaixam e não se repetem. O nome do jogo está em
`menu.nome`, nos dois idiomas; o de `projeto.toml` é o da janela e o da pasta das partidas.

## 8. O que a tela lê e chama

| Das regras, com `local regras = incluir("regras/rules.lua")` | |
|---|---|
| `new(modo, semente, semente_da_maquina)` | `"pairs"` ou `"single"`; as duas sementes vêm de `sortear`, uma chamada para cada |
| `moves(mao, mesa, rodada)` | lista de `{tile = 63, side = "left"}` ou `"right"`; a que serve nas duas pontas vem duas vezes. Sem nenhuma, vem só `{pass = true}` |
| `play(estado, jogada)` | muda o estado; recusada, devolve `false` e o porquê |
| `view(estado, jogador)`, `next_round(estado)`, `ends(mesa)` | a visão, a rodada seguinte e os dois números das pontas |
| `side_of(modo, jogador)` | o lado: 1 ou 2 em dupla; o próprio jogador, sozinho |
| `machine.decide(visao, nivel, semente)` | a jogada e a semente seguinte, que se põe em `machine_seed` |

Do estado, a tela lê `mode`, `round`, `target`, `score`, `hands`, `line` (a mesa, da esquerda para a direita), `turn`, `phase` (`playing`, `round_over`, `match_over`), `winner`, `machine_seed` e `result`, com
`kind`, `player`, `side`, `points` e `pips`. O jogador 1 é a pessoa.

Guarda-se `{jogo = {estado, esquerda, passes}, acabou, escolhas}`: `esquerda` conta as pedras que entraram pela esquerda, porque a mesa sozinha não diz onde está a primeira; `passes` é quem passou desde a última
jogada da pessoa. Guarda-se logo depois de cada `play`, antes de animar, e depois de `next_round`.

## 9. A tela do jogo

Em `scripts/jogo.lua`. Tudo cabe no quadrado de 720 pontos da câmera:

| O quê | Onde e de que tamanho | Ordem |
|---|---|---|
| os outros três | `y = -312`, `x = -188, 22, 232`; o disco 90 à esquerda, com 58; as viradas de 52 por 27, a cada 19 | 10 |
| a mesa | em volta de `y = -48`; a pedra tem de 24 a 50 no lado curto, como disser `caminho.lugares` | 20 |
| a mão | `y = 262`, 12 acima se serve e mais 14 se foi escolhida; 84 por 168, a cada 90 | 60 |
| o balão de quem passou | ao lado do disco | 90 |

A pedra da mesa usa a folha menor, e a da mão, a maior. Na mesa o número pode estar virado: gira-se 180 a mais quando o primeiro algarismo é o menor.

1. `comeco` recupera a partida ou cria uma e monta os três lugares. Com a mesa vazia, as pedras saem do meio, uma depois da outra.
2. `arruma(segundos)` lê o estado e põe cada pedra onde deve, andando até lá em 0,3 segundo. As que não servem escurecem.
3. `lugares` diz à mesa onde se pode tocar: a sua mão e, com uma pedra escolhida, as duas pontas, de 84. O foco vai para a primeira que serve.
4. `escolhe` joga a pedra, ou a levanta e espera a ponta. `joga` chama as regras, conta a da esquerda, guarda, toca e anima. A peça de uma pedra dos outros só nasce aqui, com o lugar da virada que ela era.
5. `continua`, depois que tudo para, decide: a conta da rodada, a máquina, o botão de passar ou a pessoa. É a mesma ao reabrir, e por isso se volta à mesma tela.
6. A máquina pensa por `mesa.pensa("maquina", {visao, nivel, semente}, funcao)`. A função global `maquina` só recebe isso.
7. `conta_da_rodada` escreve como acabou, o que sobrou e o placar, nas telas `rodada` e `fim`. As mãos dos outros se abrem com pedras de 31.
8. `acionou` atende `passar`, `proxima` e `seguir`. Faz tudo na hora: com uma tela que prende aberta, `passo` não roda.

## 10. As telas e os textos

`nova` tem as listas `modo` e `nivel`, e os dois nomes vão em `menu.escolhas`, na cena do menu. `placar` tem três caixas de 325, nos cantos: a vez e quem passou, os pontos, e a pausa. `rodada` e `fim` usam os mesmos
cantos: como acabou, a conta, e os botões. Assim a mesa fica à vista com a janela deitada e em pé. `passe` abre embaixo à direita.

Em `passe` e `rodada`, `volta = "pausar"` e um botão `pausar`: **Esc** pausa, e não avança. Ao seguir, o script escreve de novo os textos delas, porque na pausa se pode trocar o idioma. Os textos estão em
`idiomas/`, em português e em inglês. Os nomes dos três são do script.

## 11. O som

De `arte/sons`: `pedra` na jogada, `passo-2` em quem passa, `embaralhar` no começo da rodada, `acerto`, `erro` e `aviso` no fim dela, e os do molde. A ficha de cada um vai em `fichas.toml`.

## 12. O teste da tela

`testes/apoio/motor.lua` é um motor de mentira: as funções que o script chama, sem desenhar. Com uma tela que prende aberta ele não dá passos, e cada `motor.abre()` roda o script do zero, como a cena. Com ele,
`testes/tela.lua` joga ao acaso, pausa, sai e reabre. Num laço comprido, `coroutine.yield()` a cada volta: o teto de instruções recomeça. Quebre uma vez de propósito: dê `jogo` à máquina no lugar de `regras.view`, e
veja-o cair.

## 13. O percurso

Em `testes/percurso.txt`. A tecla de agir basta para jogar: o foco já cai no que serve. Com a semente da conferência a partida é sempre a mesma, e basta contar quantas vezes ela é apertada até o fim, com 330 passos
entre uma e outra, para as três máquinas jogarem. Rode `python3 ferramentas/conferir.py demo demos/domino --fotos FOTOS`, e de novo com `--tela 480x800` e `--tela 640x360`, e olhe todas.
