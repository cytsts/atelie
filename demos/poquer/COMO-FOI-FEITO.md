# Como foi feito o pôquer

Passo a passo para refazer do zero, com o Ateliê compilado. As regras vieram antes da tela, e foram provadas sem ela. O baralho e as peças da mesa vieram do truco.

## 1. As regras, a máquina e os testes delas

Em `regras/`, como o [README](README.md#as-regras-para-quem-programa) conta. A tela chama:

| Função | O que faz e devolve |
|---|---|
| `game.new{players, chips, small, big, seed, machine_seed}` | a mesa, ainda sem mão. `chips` é um número, ou uma lista |
| `game.start(t)` | começa uma mão; só com a anterior acabada e dois ou mais com fichas. **A mão pode acabar aqui mesmo**, se as cegas levaram as últimas fichas |
| `game.moves(t)` | o que quem está na vez pode: `{fold = true, check = true ou false, call = 20, raise = {from = 40, to = 400}}`. `call` falta se não há o que pagar, e `raise`, se não pode aumentar. `nil` quando a mão acabou |
| `game.act(t, jogada, quanto)` | `"fold"`, `"check"`, `"call"` ou `"raise"`, com a aposta **total** dele na rodada. `true`, ou `nil` e o motivo |
| `game.view(t, me)` | o que esse lugar vê, e nada mais |
| `game.pots(t)` | os potes, do principal aos laterais: `{{chips = 60, seats = {1, 3}}, ...}` |
| `game.winner(t)` | o lugar de quem ficou com tudo, ou `nil` |
| `hands.score(cartas)`, `hands.category(valor)` | o valor de cinco a sete cartas, e a mão que ele é, de 1 a 10 |
| `hands.best(cartas)`, `hands.text(carta)` | as cinco que valem, e o nome de uma: `"10c"` |
| `bot.decide(view, nivel, semente)` | a jogada e a aposta, como `act` as recebe, e a semente seguinte. `nivel` vai de 1 a 3 |

**A mesa**, `t`, tem os campos que a tela lê:

- `hand`, o número da mão; `street`, `"preflop"`, `"flop"`, `"turn"`, `"river"` ou `"over"`; `turn`, o lugar de quem fala, e **0** quando a mão acabou; `button`, quem dá as cartas;
- `price`, a aposta a cobrir nesta rodada; `small` e `big`, as cegas; `board`, as cartas da mesa. Uma carta é um número de 0 a 51;
- `seats[lugar] = {chips, bet, total, folded, acted, hole}`: as fichas que tem, o que pôs nesta rodada e nesta mão, se saiu, se já falou, e as duas cartas. Quem perdeu tudo fica com
  `folded` e `hole` vazio;
- `result`, só no fim: `{shown, pots = {{chips, seats, winners, category}}, back = {seat, chips}}`. `shown` diz se as mãos se abriram; `back`, a aposta que ninguém cobriu e voltou;
- `seed` e `machine_seed`.

**A visão** tem `me`, `small`, `big`, `button`, `hand`, `street`, `turn`, `price`, `board` e `result`, iguais aos da mesa; `pots`, o que `game.pots` diz; `seats`, com `chips`, `bet`, `total`,
`folded` e `hole`, vazio para as mãos que quem olha não vê; e `moves`, só na vez dele. No fim, com `shown`, as mãos de quem não saiu vêm abertas.

Em teste longo, chame `coroutine.yield()` a cada passo: cada pedaço entre dois deles tem o teto de um milhão de instruções. Rode `build/nucleo/testar demos/poquer`.

## 2. O resto da pasta

```
python3 ferramentas/novo.py "Pôquer" --demo mesa --em demos
```

Entra só o que faltava. `comum/` não se muda. Apague `arte/palito.png`.

## 3. O que vem do truco

Copie, sem mudar, `arte/baralho.py`, `scripts/cartas.lua`, `telas/passar.tela.toml` e `testes/apoio/motor.lua`. O [passo a passo do truco](../truco/COMO-FOI-FEITO.md) conta como cada
um foi feito. Mudou num, copie para o outro.

## 4. A arte daqui

Em `arte/pintar.py`: o fundo azul, o pano verde com beira roxa, a ficha de aposta, sem número, o disco do **D**, a placa de dois andares de cada lugar, e mais dois botões, um de 80
e um de 344 pontos. Rode-o, e escreva as fichas.

## 5. A tela do jogo

Em `scripts/jogo.lua`. Tudo cabe num quadrado de 720 pontos, com o zero no meio e `y` para baixo.

**O que se guarda:** `{jogo, acabou, escolhas = {jogadores, pessoas, nivel, fichas}, placar = {0, 0}, aumento, ditas}`.

- `jogo` é a mesa das regras. `placar` são as partidas que as pessoas ganharam, e as da máquina.
- `escolhas` são lugares nas listas: `jogadores` 1 quer dizer dois à mesa; `fichas` é 400, 1000 ou 2000. As cegas são 10 e 20. As pessoas ocupam os primeiros lugares. Pediram mais do que a
  mesa tem? Jogam as que cabem, e um aviso o diz por 3 segundos, enquanto se dão as cartas.
- `aumento` é a aposta que a pessoa estava escolhendo. `ditas` é a última fala de cada um nesta mão, na ordem: `{{lugar = 2, frase = "@fala.aumenta|60"}, ...}`.

**Onde fica cada um**, a partir de quem olha e no sentido do relógio, em `LUGARES`:

| | Cartas | Placa | Aposta |
|---|---|---|---|
| quem olha | (0, 140), a 122 uma da outra, tamanho 0,86 | (-262, 192) | (-140, 204) |
| à esquerda | (-262, 54) | (-262, 112) | (-150, 88) |
| no canto esquerdo | (-262, -290) | (-262, -228) | (-262, -174) |
| em cima | (0, -290) | (0, -228) | (0, -174) |
| no canto direito | (262, -290) | (262, -228) | (262, -174) |
| à direita | (262, 54) | (262, 112) | (150, 88) |

As dos outros ficam a 58 uma da outra, com 0,42 do tamanho. De dois, usa-se em cima; de três, os cantos; de quatro, os cantos e em cima; de cinco, os lados e os cantos; de seis, todos. As
cinco da mesa ficam em -88 de altura, a 90 uma da outra, com 0,64. O pote está em (0, -12), e a mão em palavras, em (262, 192). Os botões ficam nas linhas 262 e 326, e nas colunas -267, -89, 89 e 267.

**As camadas**, em `imagem.ordem`: o pano em 0, as cartas de 11 a 15, o pote em 20, as placas em 30 e 31, as apostas em 32 e 33, o disco do **D** em 35, os avisos em 45, os botões em 60 e 61, os
balões em 80 e 81, e o foco por cima de tudo.

**O caminho de uma jogada:**

1. `comeco` recupera a mesa ou cria uma, com duas sementes de `sortear(0, 1e15)`, uma de cada vez, e sorteia quem dá as cartas. Elas saem em 0,25 segundo, uma a cada 0,08.
2. `arruma` pergunta a `game.view` o que `olho` vê, e põe as cartas das mãos no lugar, abertas ou fechadas.
3. `escolhas` lê `game.moves` e mostra os botões: **Sair** e **Pagar**, ou **Passar**, e **Aumentar**. Com `aumento`, mostra as duas linhas do valor.
4. `escolhe_valor` faz a conta de cada atalho e a prende entre `raise.from` e `raise.to`. **Pote** é a aposta a cobrir, mais tudo o que já se pôs na mão, mais o que falta para cobrir; **½ pote**
   soma a metade disso. **-** e **+** andam uma cega grande. O valor é guardado: quem fecha ali volta a ele.
5. `joga` aplica a regra, anota a fala, vê se a partida acabou, **guarda**, e mostra o balão e a aposta nova por 0,7 segundo. A regra já passou à rodada seguinte; por isso `visto` guarda
   as fichas que a tela ainda mostra.
6. `segue` leva as apostas ao pote, em 0,35 segundo, abre as mãos se é o fim, e põe as cartas que faltam na mesa, uma por vez: 0,15 entre as três primeiras, e 0,8 antes da virada e do rio.
7. `continua` decide: a mão acabou, é a vez da máquina, é a da pessoa, ou é a de outra pessoa. O foco começa em **Passar**, **Pagar** ou **Apostar**.
8. `conta_o_fim` escreve uma linha por vencedor, com a mão em palavras; `destaca` deixa com 0,4 de opacidade as cartas que não entraram nela. Quem perdeu tudo aparece **sem fichas**.

**O fim da partida.** `ve_se_acabou` é o único lugar que o decide: alguém ficou com tudo, ou nenhuma pessoa tem fichas. Chame-a depois de `game.act` e também de `game.start`, porque as cegas
podem levar as últimas fichas. Ela liga `partida.acabou` e conta no placar; se já estava ligado, não faz nada.

**Passar o aparelho.** `passa_a_vez` muda `olho` para quem recebe e liga `coberta`: a mesa gira, a mão dele fica de costas, e some o texto que a diz em palavras. `poe_falas` mostra os balões do que os
outros disseram desde a última vez dele. O botão **Ver minhas cartas** desliga `coberta` na hora, em `acionou`, e não num `passo`: com a tela aberta, o motor não dá passos. No fim, a mão
que `result.shown` abriu aparece para todos, também com `coberta`.

## 6. As telas e os textos

`telas/nova.tela.toml` tem quatro listas em duas colunas, `jogadores`, `pessoas`, `nivel` e `fichas`, e a frase que diz que as fichas não valem nada. As caixas de
`placar.tela.toml` têm 270 de largura: com mais, tapariam a beira da mesa em 640x360. As de `fim.tela.toml`, 320: o resultado em cima, e os botões embaixo. Os nomes das listas vão em
`menu.escolhas`, em `cenas/menu.cena.toml`. Em
`cenas/menu.cena.toml` entram também o pano, as cartas e as fichas em volta do menu. Os nomes das mãos são `mao.n_1` a `mao.n_10`, na ordem de `category`.

## 7. O som

`acerto`, `carta`, `clique`, `derrota`, `embaralhar`, `erro`, `escolher`, `moeda`, `peca`, `vitoria` e `voltar`, copiados de `arte/sons`, com a ficha.

## 8. O teste da tela

`testes/tela.lua` joga `scripts/jogo.lua` no motor de mentira, que o [passo a passo do truco](../truco/COMO-FOI-FEITO.md#8-o-teste-da-tela) explica:

- de dois a seis à mesa, com uma, duas e todas as pessoas, e escolhas sorteadas. A cada passo confere cada carta aberta, o que a máquina recebeu e a soma das fichas;
- ao passar o aparelho, abre a mesma mesa com **outras cartas em todas as mãos**, e as duas telas têm de ser iguais;
- com 20 fichas para cada pessoa, para as cegas acabarem a partida: ela chega ao fim, e conta uma vez só, também se o jogo fecha antes da tela do fim;
- fecha e abre o jogo em qualquer passo, sorteado, e a partida tem de acabar.

Chame `coroutine.yield()` a cada passo, e antes de abrir outro motor. Quebre de propósito: em `arruma`, troque `visao()` por `t`; em `nova_mao`, tire `ve_se_acabou()`. Os dois têm de cair.

## 9. O percurso

Em `testes/percurso.txt`, duas partidas no nível fácil. A primeira tem três à mesa e uma pessoa, do menu até alguém ficar com tudo, e sai no meio do aumento. A segunda é de duas pessoas, que
apostam tudo na primeira mão. Entre as duas, cada botão da pausa, da tela de passar e da do fim é apertado uma vez, e a foto seguinte mostra o que ele fez. Rode
`python3 ferramentas/conferir.py demo demos/poquer --fotos FOTOS`, olhe as fotos, e de novo com `--tela 480x800` e com `--tela 640x360`.
