# Como foi feito o pôquer

Passo a passo para refazer do zero, com o Ateliê compilado. Siga a ordem: as regras e os testes delas, o molde, o que vem do truco, a arte, a tela, os textos e
o percurso. As regras vieram antes da tela, e foram provadas sem ela. O baralho e as peças da mesa vieram do truco. Rode todo comando na pasta do Ateliê.

## 1. As regras, a máquina e os testes delas

Leia no README [as regras](README.md#as-regras), com [os casos difíceis](README.md#os-casos-difíceis); [os arquivos](README.md#as-regras-para-quem-programa), com os dois sorteios; e
[a máquina](README.md#a-máquina). Crie `demos/poquer/regras/` com `draw.lua`, `hands.lua`, `table.lua` e `machine.lua`, nesta ordem. Nenhum deles usa tela, som, arquivo, hora nem
`math.random`. Uma carta é um número de 0 a 51: `carta // 4` é o valor, de 0, o dois, a 12, o ás, e `carta % 4`, o naipe: paus, ouros, copas e espadas.

A tela chama:

| Função | O que faz e devolve |
|---|---|
| `game.new{players, chips, small, big, seed, machine_seed}` | a mesa, ainda sem mão. `chips` é um número, ou uma lista |
| `game.start(t)` | começa uma mão; só com a anterior acabada e dois ou mais com fichas. **A mão pode acabar aqui mesmo**, se as cegas levaram as últimas fichas |
| `game.moves(t)` | o que quem está na vez pode: `{fold = true, check = true ou false, call = 20, raise = {from = 40, to = 400}}`. `call` falta se não há o que pagar, e `raise`, se não pode aumentar. `nil` quando a mão acabou |
| `game.act(t, jogada, quanto)` | `"fold"`, `"check"`, `"call"` ou `"raise"`, com a aposta **total** dele na rodada. `true`, ou `nil` e o motivo |
| `game.view(t, me)` | o que esse lugar vê, e nada mais |
| `game.pots(t)` | os potes, do principal aos laterais: `{{chips = 60, seats = {1, 3}}, ...}` |
| `game.winner(t)` | o lugar de quem ficou com tudo, ou `nil` |
| `game.sum(t)` | a soma de todas as fichas, que nunca muda; só os testes a chamam |
| `draw(semente, n)` | o sorteio, que é o que `draw.lua` devolve: um inteiro de 1 a `n`, e a semente seguinte, de 52 bits |
| `hands.score(cartas)`, `hands.category(valor)` | o valor de cinco a sete cartas, e a mão que ele é, de 1 a 10 |
| `hands.best(cartas)`, `hands.text(carta)` | as cinco que valem, e o nome de uma: `"10c"` |
| `bot.decide(view, nivel, semente)` | a jogada e a aposta, como `act` as recebe, e a semente seguinte. `nivel` vai de 1 a 3 |

**A mesa**, `t`, tem os campos que a tela lê:

- `hand`, o número da mão; `street`, `"preflop"`, `"flop"`, `"turn"`, `"river"` ou `"over"`; `turn`, o lugar de quem fala, e **0** quando a mão acabou; `button`, quem dá as cartas;
- `price`, a aposta a cobrir nesta rodada; `small` e `big`, as cegas; `big_seat`, o lugar de quem pôs a grande; `board`, as cartas da mesa; `deck`, as que faltam dar;
- `seats[lugar] = {chips, bet, total, folded, acted, hole}`: as fichas que tem, o que pôs nesta rodada e nesta mão, se saiu, se já falou, e as duas cartas. Quem perdeu tudo fica com
  `folded` e `hole` vazio;
- `result`, só no fim: `{shown, pots = {{chips, seats, winners, category}}, back = {seat, chips}}`. `shown` diz se as mãos se abriram; `back`, a aposta que ninguém cobriu e voltou;
- `seed` e `machine_seed`.

**A visão** tem `me`, `small`, `big`, `button`, `hand`, `street`, `turn`, `price`, `board` e `result`, iguais aos da mesa; `pots`, o que `game.pots` diz; `seats`, com `chips`, `bet`, `total`,
`folded` e `hole`, vazio para as mãos que quem olha não vê; e `moves`, só na vez dele. No fim, com `shown`, as mãos de quem não saiu vêm abertas.

**A máquina** sorteia as mãos dos rivais e as cartas que faltam à mesa, e a chance é a parte do pote que ela ganharia, com o empate dividido. A parte justa é um dividido por quantos
estão na mão. O preço é o que falta pagar, dividido pelo pote já com esse pagamento.

| Nível | Contas | Aumenta | Paga |
|---|---|---|---|
| 1 | 30 | o mínimo, 5 vezes em cem | se a chance passa da metade da parte justa |
| 2 | 120 | meio pote, com a chance acima da justa mais 40% do que falta até 1 | se a chance passa do preço |
| 3 | 300 | um pote, acima de mais 50%; 0,6 do pote, acima de mais 20%, se ainda não pôs mais que uma cega grande; e de blefe, 12 vezes em cem, podendo passar, depois do flop | se a chance passa do preço |

Uma conta é a mão de um rival num sorteio. Podendo passar, ela não desiste. Aumento que já levaria dois terços das fichas vai com tudo. O nível 3 também supõe mão melhor em quem apostou
alto: sorteia até quatro pares de cartas para esse rival, e fica com o melhor.

**Os testes:**

- `testes/regras.lua`, em todo `ctest`: as dez mãos e o desempate; as cegas e a vez, com três e com dois; o botão que pula quem saiu; o que pode em cada vez; a aposta de tudo que não reabre
  o aumento; a ficha que sobra; os potes laterais; a cega que não cabe; a soma das fichas; gravar em qualquer ponto; as sementes; a visão sem carta escondida; trocar as cartas que a máquina
  não vê; a chance de mãos conhecidas; e a vez mais cara dentro do teto;
- `testes/longos/mesa.lua`, só com `--longos`: as 2.598.960 mãos nas dez quantias de [docs/demos.md](../../docs/demos.md#como-se-confere), mil partidas com a mesma soma de fichas, e cada
  nível com 60 pontos em cem contra o de baixo;
- `testes/apoio/comum.lua`: o que eles dividem, como o sorteio do teste, a comparação de tabelas e a partida jogada.

Em teste longo, chame `coroutine.yield()` a cada passo: cada pedaço entre dois deles tem o teto de um milhão de instruções. Rode `build/nucleo/testar demos/poquer`, e depois com `--longos`.
Só siga quando tudo passar.

## 2. O resto da pasta

```
python3 ferramentas/novo.py "Pôquer" --demo mesa --em demos
```

As regras entram primeiro na pasta, e o molde, depois: assim `regras/jogo.lua` e `testes/jogo.lua`, que são do jogo dos palitos, não entram. `comum/` não se muda. O menu já abre;
a partida, só depois do passo 5.

Do molde sai:

- o palito, de três lugares: `arte/palito.png`, a ficha dele em `fichas.toml` e as peças `[palito-1]` a `[palito-10]` de `cenas/menu.cena.toml`;
- o botão `desfazer` de `telas/placar.tela.toml`: não há desfazer, porque a carta jogada já foi vista;
- dos dois idiomas, `nova.maquina`, `nova.pessoa`, `nova.comeca`, `nova.voce`, `nova.outro`, `jogo.vez_voce`, `jogo.vez_maquina`, `jogo.vez_um`, `jogo.vez_dois`, `jogo.pontos_maquina`,
  `jogo.pontos_pessoa`, `jogo.desfazer`, `fim.ganhou_um` e `fim.ganhou_dois`;
- o texto de `README.md`, de `COMO-FOI-FEITO.md` e de `testes/percurso.txt`: os três vêm falando dos palitos, e se escrevem de novo. O README tem como jogar, as regras, os arquivos, a
  máquina, como testar, o que a linguagem precisou e os créditos.

`telas/menu`, `pausa` e `fim`, `cenas/jogo.cena.toml` e `projeto.toml` ficam como vêm.

## 3. O que vem do truco

Copie, sem mudar, `arte/baralho.py`, `scripts/cartas.lua`, `telas/passar.tela.toml` e `testes/apoio/motor.lua`. O quinto arquivo igual, `arte/letras.lua`, sai do `pintar.py`. O [passo a passo do truco](../truco/COMO-FOI-FEITO.md) conta como cada
um foi feito. Cada demo leva a sua cópia, porque a pasta dela se abre sozinha. Mudou num, copie para o outro; mudou `baralho.py`, rode o `pintar.py` das duas.
`testes/jogador/card_demos.py`, na raiz do projeto, recusa os que não batem. `baralho.py` pinta também `placa.png` e `estrela.png`, que só o truco mostra.

## 4. A arte daqui

Em `arte/pintar.py`: o fundo azul, o pano verde com beira roxa, a ficha de aposta, sem número, o disco do **D**, a placa de dois andares de cada lugar, e mais dois botões, um de 80
e um de 344 pontos. Rode `python3 demos/poquer/arte/pintar.py`, e escreva em `fichas.toml` a ficha de cada imagem nova.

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

| Botões | Onde |
|---|---|
| **Sair**, **Pagar** ou **Passar**, **Aumentar** ou **Apostar** | linha 326, em -178, 0 e 178 |
| **Mínimo**, **½ pote**, **Pote**, **Tudo** | linha 262, nas quatro colunas |
| **Voltar**, **-**, **+**, e o valor, que aposta | linha 326, em -267, -131, -43 e 178; os de um sinal têm 80 de largura, e o do valor, 344 |
| **Próxima mão** | linha 326, em 0 |

Na placa, o nome fica 13 pontos acima do meio, e as fichas, 14 abaixo; o disco do **D**, a 74 para a direita e 28 para cima. O pote tem 24 pontos de altura; embaixo dele, em (0, 20), vai a
divisão, quando há mais de um. No fim da mão, as linhas de quem levou começam em (0, -12), a até 26 uma da outra.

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
8. `conta_o_fim` escreve uma linha por vencedor, com a mão em palavras, e junta os potes seguidos do mesmo dono; `destaca` deixa com 0,4 de opacidade as cartas que não entraram nela. Quem perdeu tudo aparece **sem fichas**.

**O fim da partida.** `ve_se_acabou` é o único lugar que o decide: alguém ficou com tudo, ou nenhuma pessoa tem fichas. Chame-a depois de `game.act` e também de `game.start`, porque as cegas
podem levar as últimas fichas. Ela liga `partida.acabou` e conta no placar; se já estava ligado, não faz nada.

**A mão que fecha nas cegas.** Quem não tem mais que a cega põe tudo nela, e `game.start` pode voltar com a mão acabada e as fichas já entregues. A tela não pode contar isso antes da hora. Por
isso `nova_mao` guarda as fichas de antes de `game.start`, e, se a mão acabou ali, `so_as_cegas` faz com elas o que se mostra ao dar as cartas: cada um com a cega que pôs, o pote com a
soma delas, e todas as mãos dos outros de costas. Depois vem o de sempre: as fichas vão ao pote, as mãos se abrem, a mesa ganha as cinco cartas, e só então se diz quem levou e quem ficou
**sem fichas**.

**Passar o aparelho.** `passa_a_vez` muda `olho` para quem recebe e liga `coberta`: a mesa gira, a mão dele fica de costas, e some o texto que a diz em palavras. `poe_falas` mostra os balões do que os
outros disseram desde a última vez dele. O botão **Ver minhas cartas** desliga `coberta` na hora, em `acionou`, e não num `passo`: com a tela aberta, o motor não dá passos. No fim, a mão
que `result.shown` abriu aparece para todos, também com `coberta`.

Uma tecla de seta segurada anda de novo depois de 0,35 segundo, e então a cada 0,12; as de escolher valem uma vez por aperto. Nada fica na fila: com algo andando, ou com a
máquina pensando, um toque só apressa o movimento, e a escolha se faz depois. Isso é de `comum/mesa.lua`.

Com o aumento aberto, `passo` lê também `apertou("voltar")`: **Backspace** e **B** fecham a escolha do valor. Ela é da cena, e não uma tela, e por isso eles chegam aqui.

**Botões que o molde já atende.** `comum/pausa.lua` responde a `pausar`, em qualquer tela, e a `seguir`, `opcoes`, `de-novo` e `menu`, nas telas `pausa` e `fim`; **Esc** e **Start** chamam a
`pausa()` dele. `comum/menu.lua` cuida do menu e da tela `nova`. Em `scripts/jogo.lua`, `acionou` só trata de `pronto`, e o arquivo não define `pausa`. O `seguir` da mesa, **Próxima mão**, é
um lugar de `mesa.lugares`, e não um botão de tela: os dois não se misturam. A lista inteira está em [docs/demos.md](../../docs/demos.md).

**Os casos de beira:**

- Fechou depois da jogada e antes de as cartas da mesa saírem: a regra já passou de rodada, e ao abrir a mesa aparece com todas elas, sem espera.
- Fechou com a mão acabada: volta o fim dela, com as mãos que se mostraram abertas. Com a partida acabada, o menu não oferece **Continuar**.
- Todos apostaram tudo: a regra abre a mesa inteira de uma vez, e a tela mostra as que faltam, uma por vez.
- Todos saíram menos um: nenhuma mão se abre, e a linha do fim diz `jogo.todos_sairam`.
- Quem perdeu tudo continua no lugar, apagado e sem cartas. Se foi uma pessoa, e ainda há outra com fichas, a partida segue.
- Aumentar sem fichas para o mínimo: `raise.from` e `raise.to` são iguais, e qualquer atalho dá o mesmo valor.
- Jogada que a regra recusa toca `erro` e não muda nada. Pelos botões não se chega a ela.
- O disco encheu: a partida segue, e o texto `sem-guardar` aparece no `placar` e no `fim` até uma gravação dar certo. É de `salvar.guarda`, de `comum/partida.lua`.

## 6. As telas e os textos

| Tela | O que mostra |
|---|---|
| `nova` | as quatro listas, a frase `nova.sem_valor`, **Jogar** e **Voltar**. Começam em quatro à mesa, uma pessoa, nível médio e partida média |
| `placar` | `mao`, o número da mão; `cegas`; e **Pausa** |
| `passar` | `quem`, com `passar.quem` e o número da pessoa; `passar.conta`; **Ver minhas cartas**, que é `pronto`, e **Pausa** |
| `pausa` | a do molde |
| `fim` | `resultado`: `fim.ganhou`, com uma pessoa só, `fim.ganhou_pessoa`, com mais, ou `fim.perdeu`; `detalhe`: quantas mãos, e as partidas das pessoas e da máquina; **Jogar de novo** e **Ir para o menu** |

No fim de cada mão quem fala é a cena: `jogo.levou`, para um vencedor, `jogo.dividem`, para dois, e `jogo.varios`, para mais. `jogo.lingua` é `"pt"` ou `"en"`: é por ela que a cena nota que
o idioma mudou. Os textos todos estão em `idiomas/`, nas duas línguas.

`telas/nova.tela.toml` tem quatro listas em duas colunas, `jogadores`, `pessoas`, `nivel` e `fichas`, e a frase que diz que as fichas não valem nada. As caixas de
`placar.tela.toml` têm 270 de largura: com mais, tapariam a beira da mesa em 640x360. As de `fim.tela.toml`, 320: o resultado em cima, e os botões embaixo. Os nomes das listas vão em
`menu.escolhas`, em `cenas/menu.cena.toml`. Em
`cenas/menu.cena.toml` entram também o pano, as cartas e as fichas em volta do menu. Os nomes das mãos são `mao.n_1` a `mao.n_10`, na ordem de `category`.

## 7. O som

`acerto`, `carta`, `clique`, `derrota`, `embaralhar`, `erro`, `escolher`, `moeda`, `peca`, `vitoria` e `voltar`. Seis vêm no molde; `acerto`, `carta`, `embaralhar`, `erro` e `moeda` se copiam de `arte/sons`,
com a ficha.

| Som | Quando |
|---|---|
| `embaralhar` | ao dar as cartas; não ao reabrir |
| `moeda` | quem paga, aposta ou aumenta; e quando as fichas vão ao pote |
| `peca` | quem passa |
| `voltar` | quem sai; e a mão que acabou, se só a máquina levou |
| `acerto` | a mão acabou, e uma pessoa levou algo |
| `carta` | uma vez, quando a mesa ganha cartas |
| `vitoria`, `derrota` | a partida acabou, no lugar dos dois de cima, antes de a tela `fim` abrir |
| `escolher` | cada mudança do valor do aumento; e as listas do menu, pelo molde |
| `clique` | **Aumentar**, **Voltar**, **Próxima mão** e **Ver minhas cartas**; os botões do menu e da pausa, pelo molde |
| `erro` | a regra recusou a jogada |

## 8. O teste da tela

`testes/tela.lua` joga `scripts/jogo.lua` no motor de mentira, que o [passo a passo do truco](../truco/COMO-FOI-FEITO.md#8-o-teste-da-tela) explica:

- de dois a seis à mesa, com uma, duas e todas as pessoas, e escolhas sorteadas. A cada passo confere cada carta aberta, o que a máquina recebeu e a soma das fichas;
- ao passar o aparelho, abre a mesma mesa com **outras cartas em todas as mãos**, e as duas telas têm de ser iguais;
- com 20 fichas para cada pessoa, para as cegas acabarem a partida: ela chega ao fim, e conta uma vez só, também se o jogo fecha antes da tela do fim;
- com a mão que fecha nas cegas, lê as placas e o pote letra por letra: primeiro as cegas, depois a mesa, e só então **sem fichas**;
- fecha e abre o jogo em qualquer passo, sorteado, e a partida tem de acabar;
- ao reabrir, confere a mão que se mostrou no fim e as falas de quem jogou desde a última vez; e, com mais pessoas pedidas do que lugares, o aviso.

Chame `coroutine.yield()` a cada passo, e antes de abrir outro motor. Quebre de propósito: em `arruma`, troque `visao()` por `t`; em `nova_mao`, tire `ve_se_acabou()`; em `da_as_cartas`, chame sempre `atualiza()`. Os três têm de cair.

## 9. O percurso

As ordens estão no alto de `ferramentas/demo.py`. A conferência abre o jogo sempre com a semente 7, e é dela que saem as duas de `comeco` e quem dá as cartas. Para escrever o percurso,
tire uma foto, veja o que há na mesa e escreva a ordem seguinte. O sorteio se grava com a partida, e continua de onde estava depois de `reabrir`. Mudou a regra, a máquina ou a ordem dos
sorteios, e a partida é outra: escreva o percurso de novo. Os toques são para 1280x720; como ele serve em outro tamanho, diz [docs/demos.md](../../docs/demos.md).

Em `testes/percurso.txt`, duas partidas no nível fácil. A primeira tem três à mesa e uma pessoa, do menu até alguém ficar com tudo, e sai no meio do aumento. A segunda é de duas pessoas, que
apostam tudo na primeira mão. Entre as duas, cada botão da pausa, da tela de passar e da do fim é apertado uma vez, e a foto seguinte mostra o que ele fez. Rode
`python3 ferramentas/conferir.py demo demos/poquer --fotos FOTOS`, olhe as fotos, e de novo com `--tela 480x800` e com `--tela 640x360`.
