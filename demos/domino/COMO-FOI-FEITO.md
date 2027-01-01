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

Nas duas, o bordado vai em `y = -392` e `392`, fora do que se vê com a janela deitada. Na do menu há uma roda de 14 pedras que encaixam, em volta do quadro, e uma peça com `scripts/titulo.lua`, que lê o nome em
`projeto.toml` e o escreve no título. Em `telas/menu.tela.toml` o título fica vazio.

## 8. A tela do jogo

Em `scripts/jogo.lua`. A câmera do molde mostra sempre um quadrado de 720 pontos, e tudo cabe nele: os outros três em `y = -312`, a mesa em volta de `-48`, e a mão em `262`, com pedras de 84 por
168 a cada 96.

1. `comeco` recupera a partida ou cria uma, com duas sementes sorteadas à parte, e monta os três lugares.
2. `arruma(segundos)` lê o estado e põe cada pedra onde deve, andando até lá. As que não servem escurecem.
3. `lugares` diz à mesa onde se pode tocar: a sua mão e, com uma pedra escolhida, as duas pontas. O foco vai para a primeira que serve.
4. `escolhe` joga a pedra, ou a levanta e espera a ponta. `joga` chama as regras, conta quantas entraram pela esquerda, guarda, toca e anima.
5. `continua`, depois que tudo para, decide: a conta da rodada, a máquina, o botão de passar ou a pessoa.
6. A máquina pensa por `mesa.pensa("maquina", ...)`, com `rules.view`, o nível e a semente dela.
7. `conta_da_rodada` escreve como acabou, o que sobrou e o placar, na tela `rodada` e na `fim`.

## 9. As telas e os textos

`nova` tem as listas `modo` e `nivel`, e os dois nomes vão em `menu.escolhas`, na cena do menu. `placar` tem três caixas, nos cantos: a vez e quem passou, os pontos, e a pausa. `passe`, `rodada` e
`fim` abrem embaixo à direita, para não tapar a mesa. Em `passe` e `rodada`, `volta = "pausar"`: **Esc** pausa, e não avança. Ao seguir, o script escreve de novo os textos delas, porque na pausa se pode trocar o idioma. Os textos estão em `idiomas/`, em português e em inglês.

## 10. O som

De `arte/sons`: `pedra` na jogada, `passo-2` em quem passa, `embaralhar` no começo da rodada, `acerto`, `erro` e `aviso` no fim dela, e os do molde. A ficha de cada um vai em `fichas.toml`.

## 11. O percurso

Em `testes/percurso.txt`. A tecla de agir basta para jogar: o foco já cai no que serve. Com a semente da conferência a partida é sempre a mesma, e basta contar quantas vezes ela é apertada até o fim.
Rode `python3 ferramentas/conferir.py demo demos/domino --fotos FOTOS`, e de novo com `--tela 480x800`, e olhe todas.
