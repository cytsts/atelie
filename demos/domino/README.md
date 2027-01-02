# Dominó

O dominó brasileiro contra a máquina: em dupla, cada um por si, ou um contra um, com ou sem comprar do monte. É uma das [onze demos](../../docs/demos.md), e prova
informação escondida: a máquina não vê a mão de ninguém.

![A mesa em curva, com a pedra escolhida servindo nas duas pontas](../../docs/imagens/domino.jpg)

## Como jogar

```
build/jogador/jogador demos/domino
```

Antes de começar se escolhe em dupla, com Beto, cada um por si, ou x1, comprando do monte ou não, e o nível da máquina. Você joga a mão de baixo.

- **As pedras claras servem,** e ficam um pouco mais altas. As escuras não encaixam agora.
- **Escolha uma pedra** com o dedo, o mouse, ou as setas e **Espaço**; no controle, o direcional e **A**. Se ela serve numa ponta só, vai sozinha.
- **Se serve nas duas pontas,** aparecem dois sinais de mais na mesa: escolha um. Escolher de novo a mesma pedra, ou **Backspace**, desiste.
- **Se nada serve,** só resta o botão **Passar**. No x1 com monte, o botão é **Comprar**, até vir uma que sirva ou o monte acabar.
- Em volta estão os outros três, na ordem da vez, com o parceiro em frente, e uma pedra virada para cada uma que têm na mão. No x1 só há Beto, e o
  monte fica à direita, com o número de pedras em cima. O anel branco marca a vez; o aro amarelo é do seu lado, e o coral, do outro.
- Em cima, à esquerda, ficam a vez e os pontos. Quem passou ou comprou aparece embaixo, um aviso por vez, que some sozinho.
- No fim da rodada as mãos se abrem, e a conta diz como acabou, o que sobrou em cada mão e quanto vale. A rodada e a meta estão na pausa.

**Esc**, **Start** ou o botão pausam em qualquer momento, também no passe e no fim da rodada.

A partida é guardada a cada jogada. Não há desfazer: voltar atrás mostraria o que os outros têm.

## As regras

Não há uma regra oficial só: cada mesa combina a sua. Estas seguem as mais comuns, descritas na
[Wikipédia](https://pt.wikipedia.org/wiki/Domin%C3%B3) (lida em 01/01/2027). O que ela deixa em aberto, e nós decidimos, está marcado com *nossa escolha*.

- São 28 pedras, de 0-0 a 6-6, sete para cada um. Com quatro, não sobra pedra para comprar.
- Em dupla, os jogadores 1 e 3 jogam contra 2 e 4. Sozinho, é cada um por si.
- No x1 sobram 14. Comprando, quem não tem pedra que sirva tira do monte, uma a uma, até servir, e só passa com o monte vazio. Sem comprar, as 14
  ficam de fora, e ninguém as vê.
- Na primeira rodada sai quem tem o duplo seis, e com ele; no x1, se ninguém o tem, quem tem a maior carroça, ou a pedra mais pesada, e com ela. Nas outras, sai quem ganhou a anterior, com a pedra que quiser.
- Na sua vez, encaixe uma pedra numa das pontas. Só passa quem não tem pedra que sirva, e todos veem em que números ele passou.
- Bate quem fica sem pedras. Quando todos passam em seguida, o jogo está trancado.
- Ganha a partida quem chega primeiro a seis pontos.

| Fim da rodada | Quando | Pontos |
|---|---|---|
| batida simples | a última pedra serve numa ponta só | 1 |
| carroça | a última é dupla, e serve numa ponta só | 2 |
| lá e lô | a última não é dupla, e serve nas duas pontas | 3 |
| cruzada | a última é dupla, e serve nas duas pontas | 4 |
| trancado | ganha a menor soma de pontos na mão | 1 |
| trancado com empate | ninguém ganha | 0 |

*Nossa escolha:*

- O trancado vale um ponto, e em dupla conta a soma dos dois parceiros. Na rodada seguinte sai o parceiro de mão mais leve; se forem iguais, o
  primeiro na ordem da vez.
- No empate, sai de novo quem tinha saído.
- Com o mesmo número nas duas pontas, toda pedra que serve, serve nas duas: é lá e lô, ou cruzada.
- Não se dá de novo a mão com muitas carroças.

## A máquina

Ela recebe só o que um jogador vê: a própria mão, a mesa, quantas pedras cada um tem e quantas há no monte, em que números cada um passou e o placar. Quem monta isso é
`rules.view`, e o estado da partida nunca chega a ela.

| Nível | Como joga |
|---|---|
| 1 | qualquer pedra que sirva |
| 2 | solta as pesadas e as carroças, e guarda números variados |
| 3 | imagina muitas divisões das pedras que não vê, sem contrariar quem passou, joga cada uma até o fim e fica com a jogada que rende mais |

Medido em 02/01/2027, com as sementes dos testes:

| O quê | Resultado |
|---|---|
| mil partidas, um quarto em cada modalidade | 7.203 rodadas; 33% trancaram com dono e 2% empataram |
| mão escondida trocada | 1.008 posições, três níveis, nenhuma decisão mudou |
| nível 2 contra o 1, cem partidas em dupla | 75 vitórias; em duas mil, fora dos testes, 70% |
| nível 3 contra o 2, cem partidas em dupla | 74 vitórias; em quatrocentas, fora dos testes, 74% |
| nível 2 contra o 1, cem partidas de x1 | 65 vitórias comprando, 77 sem comprar |
| nível 3 contra o 2, cem partidas de x1 | 71 vitórias comprando, 56 sem comprar |
| gravar, abrir e jogar até o fim | 172 partidas, nos três níveis, e todas acabam como a de quem não parou |
| a vez mais cara | 787.000 instruções |

A vez é a visão, a decisão e a jogada, na mesma chamada. O teto do Ateliê é de um milhão de instruções por [chamada de script](../../docs/scripts.md), e
o teste para em oitocentas mil, para sobrar o que a tela gasta.

## Usar as regras

```lua
local rules = incluir("regras/rules.lua")
local machine = incluir("regras/machine.lua")(rules)
local state = rules.new("pairs", seed, machine_seed)         -- ou "single", "draw" (x1 com monte), "duel" (x1 sem); dois inteiros sorteados fora das regras
local view = rules.view(state, state.turn)                   -- o que o jogador da vez vê
local stock = view.mode == "draw" and view.stock or 0        -- em "duel" há pedras de fora, mas ninguém compra
for _, move in ipairs(rules.moves(view.hand, view.line, view.round, stock)) do end
rules.play(state, {tile = 63, side = "left"})                -- ou {draw = true}, ou {pass = true}; recusada, devolve false e o porquê
local move, after = machine.decide(view, 3, state.machine_seed)   -- a jogada da máquina, no nível 3
state.machine_seed = after                                   -- guarde a semente seguinte, e depois rules.play(state, move)
if state.phase == "round_over" then rules.next_round(state) end
```

A pedra é um número de dois algarismos, com o maior na frente: `63` é a de seis e três. Na mesa, os algarismos seguem o desenho, e `36` é a mesma
pedra virada. O estado é uma tabela só de números, textos e listas. `state.phase` é `playing`,
`round_over` ou `match_over`; `state.result` diz como a rodada acabou, e `state.winner`, o lado que ganhou a partida.

**As sementes.** Todo sorteio sai de `rules.draw(seed, n)`, que devolve um inteiro de 1 a `n` e a semente seguinte, só com contas de inteiros. Há
duas, e as duas ficam na partida: `state.seed` dá as pedras, e `state.machine_seed` é da máquina. Por isso a partida gravada no meio e aberta
depois segue igual até o fim, desde que se guarde a semente que `decide` devolve.

- As duas primeiras vêm de quem cria a partida, que as sorteia uma de cada vez. Uma não pode sair da outra: quem sabe a das pedras sabe a mão de
  todos. `rules.new` recusa duas iguais, mas não tem como ver uma conta entre elas.
- A das pedras não vai na visão, e a máquina nunca a recebe.
- Elas têm 52 bits, porque o Ateliê grava número como `double`: uma de 64 perderia o fim ao gravar, e a partida tomaria outro rumo.

| Arquivo | O que tem |
|---|---|
| `regras/rules.lua` | as regras; devolve a tabela `rules` |
| `regras/machine.lua` | os três níveis; devolve uma função que recebe `rules` e devolve `machine` |
| [scripts/jogo.lua](scripts/jogo.lua) | a tela: mostra a mesa e a mão, escuta a pessoa, chama a máquina, conta a rodada e guarda |
| [scripts/caminho.lua](scripts/caminho.lua) | onde fica cada pedra da mesa, para a fila fazer curva e caber |
| [scripts/arranjo.lua](scripts/arranjo.lua) | onde fica cada jogador e o monte, e quanto sobra para a mesa, em cada janela |
| [arte/pintar.py](arte/pintar.py) | as 28 pedras e o resto da arte, pintados por programa |
| `telas/`, `idiomas/` | os botões e os textos |
| `comum/` | o menu, a pausa, a partida nova, a mesa e o pincel, iguais nas demos de mesa |

### A mesa faz curva

`caminho.lugares(mesa, esquerda, cabe)` recebe as pedras da mesa, quantas entraram pela esquerda e o espaço que há, e devolve lugar e giro de cada uma. A primeira fica no meio;
um braço sobe e o outro desce, e viram ao chegar na beira, nunca numa carroça nem ao lado de uma atravessada. O espaço tem 466 por 422 pontos na janela pequena e cresce com ela, até 1.120
de largura. As pedras encolhem quando precisa: em mil rodadas a menor teve 68 por 34, e com as 28 na mesa, 64 por 32.

### O que a tela não mostra nem conta

- A máquina recebe `rules.view` do jogador da vez, o nível e a semente dela: nunca o estado. Pensa [ao lado do jogo](../../docs/scripts.md), e a tela não para.
- A pedra virada é uma imagem só, igual para todas, e a peça dela se chama pelo lugar. O número só entra na cena quando a pedra vai à mesa ou a rodada acaba.
- O arquivo da partida guarda todas as mãos e o monte, porque precisa delas para continuar. Quem o abrir vê.

## Testar

```
build/nucleo/testar demos/domino                  # as regras, duzentas partidas e a mão escondida, em 40 segundos
python3 ferramentas/conferir.py demo demos/domino # também o percurso do menu ao fim, nos dois idiomas, e o pacote exportado
build/nucleo/testar demos/domino --longos         # mil partidas, e cada nível contra o de baixo, em 40 segundos
```

Rodam [no mesmo script do jogo](../../docs/testar-o-jogo.md), com os tetos dele, sem placa de vídeo nem janela. O `ctest` roda os
primeiros; os demorados são à mão, depois de mexer aqui.

O percurso joga uma partida inteira em dupla, com dedo, mouse e teclas. No fim da primeira rodada e num passe ele pausa, segue, sai e volta.

`testes/tela.lua` joga com `scripts/jogo.lua`, num motor de mentira: doze partidas ao acaso, em que se pausa, sai e reabre em qualquer passo. A cada mexida confere que a
cena não tem pedra dos outros e que a máquina não recebeu a mão de ninguém e, de tempos em tempos, que cada pedra está no lugar.

`testes/textos.lua` confere, nos dois idiomas, o que cada tela pode escrever de mais comprido, com a largura de cada letra que está em `testes/apoio/letra.lua`: nenhuma palavra se parte, nenhum texto de botão se corta, e nada curto sobra
sozinho na última linha. E as caixas não chegam à mesa na janela em pé.

## Exportar

```
python3 ferramentas/exportar.py build/jogador/jogador demos/domino
```

Sai um pacote que abre em outra máquina, sem instalar nada: [como exportar](../../docs/exportar.md).

## O que falta

- **Gente jogando:** se os níveis agradam e se o passo da máquina tem boa velocidade, só uma pessoa diz.
- Quatro pessoas: aqui só uma joga, e as outras três são a máquina.
- Rodar num celular de verdade. Em pé, só foi visto numa tela de 480 por 800 no Linux.

## O que a linguagem precisou

**Foi fácil**

- Devolver mais de um valor: as duas pontas da mesa, ou `false` e o porquê de uma jogada recusada.
- Estado em tabela: gravar, copiar e comparar saem em poucas linhas.
- Conta de inteiros com os bits à mão: o sorteio cabe em cinco linhas, e a partida se repete.
- Juntar arquivos, com o `incluir` do motor: `machine.lua` devolve uma função que recebe as regras, e por isso a máquina só tem o que lhe dão.
- Divisão inteira (`//`) e resto: a pedra cabe num número.

**Faltou**

- Um sorteio da linguagem com a semente à vista. O `math.random` a esconde, e a partida gravada precisa dela.
- Tabela que não se muda. A visão precisa ser cópia para a máquina não mexer na partida.
- Copiar e comparar tabelas: escritos à mão.
- Enumeração: o fim da rodada e o lado da mesa são textos, e um erro de letra só aparece rodando.
- Um tipo que proíba a máquina de receber o estado inteiro. Hoje quem garante é o teste da mão escondida.

**Ficou feio**

- Contar a partir de 1: o próximo jogador é `player % 4 + 1`, e o lado da dupla, `(player - 1) % 2 + 1`.
- Não há `continue`, nem jeito curto de saber se um item está na lista.
- `moves` devolve tabelas pequenas a cada jogada, e o nível 3 cria milhares delas por decisão.

## Créditos

Regras e código escritos do zero para o Ateliê, com licença MIT. Os nomes de quem está à mesa são inventados.
A arte sai de [arte/pintar.py](arte/pintar.py), e os sons são os do Ateliê, todos em CC0. Cada arquivo tem a sua ficha em [fichas.toml](fichas.toml).
