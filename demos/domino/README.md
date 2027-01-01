# Dominó

O dominó brasileiro de quatro jogadores, em dupla ou cada um por si, contra a máquina. É uma das [onze demos](../../docs/demos.md), e prova
informação escondida: a máquina não vê a mão de ninguém.

**Por enquanto só as regras e a máquina.** Ainda não há tela, som nem menu: não dá para jogar com o mouse ou com o toque.

## Regras

Não há uma regra oficial só: cada mesa combina a sua. Estas seguem as mais comuns, descritas na
[Wikipédia](https://pt.wikipedia.org/wiki/Domin%C3%B3) (lida em 01/01/2027). O que ela deixa em aberto, e nós decidimos, está marcado com *nossa escolha*.

- São 28 pedras, de 0-0 a 6-6, sete para cada um. Não sobra pedra para comprar.
- Em dupla, os jogadores 1 e 3 jogam contra 2 e 4. Sozinho, é cada um por si.
- Na primeira rodada sai quem tem o duplo seis, e com ele. Nas outras, sai quem ganhou a anterior, com a pedra que quiser.
- Na sua vez, encaixe uma pedra numa das pontas. Só passa quem não tem pedra que sirva, e todos veem em que números ele passou.
- Bate quem fica sem pedras. Quando os quatro passam em seguida, o jogo está trancado.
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

Ela recebe só o que um jogador vê: a própria mão, a mesa, quantas pedras cada um tem, em que números cada um passou e o placar. Quem monta isso é
`rules.view`, e o estado da partida nunca chega a ela.

| Nível | Como joga |
|---|---|
| 1 | qualquer pedra que sirva |
| 2 | solta as pesadas e as carroças, e guarda números variados |
| 3 | imagina muitas divisões das pedras que não vê, sem contrariar quem passou, joga cada uma até o fim e fica com a jogada que rende mais |

Medido em 01/01/2027, com as sementes dos testes:

| O quê | Resultado |
|---|---|
| mil partidas, metade em dupla | 7.199 rodadas; 24% trancaram com dono e 2% empataram |
| mão escondida trocada | 1.224 posições, três níveis, nenhuma decisão mudou |
| nível 2 contra o 1, cem partidas em dupla | 75 vitórias; em duas mil, fora dos testes, 70% |
| nível 3 contra o 2, cem partidas em dupla | 74 vitórias; em quatrocentas, fora dos testes, 74% |
| gravar, abrir e jogar até o fim | 172 partidas, nos três níveis, e todas acabam como a de quem não parou |
| a vez mais cara | 748.000 instruções; em 77 mil posições, fora dos testes, 759.200 |

A vez é a visão, a decisão e a jogada, na mesma chamada. O teto do Ateliê é de um milhão de instruções por [chamada de script](../../docs/scripts.md), e
o teste para em oitocentas mil, para sobrar o que a tela gasta.

## Usar as regras

```lua
local rules = incluir("regras/rules.lua")
local machine = incluir("regras/machine.lua")(rules)
local state = rules.new("pairs", seed, machine_seed)         -- ou "single"; dois inteiros sorteados fora das regras
local view = rules.view(state, state.turn)                   -- o que o jogador da vez vê
for _, move in ipairs(rules.moves(view.hand, view.line, view.round)) do end
rules.play(state, {tile = 63, side = "left"})                -- ou {pass = true}; recusada, devolve false e o porquê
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

## Testes

```
build/nucleo/testar demos/domino                  # as regras, duzentas partidas e a mão escondida, em 40 segundos
build/nucleo/testar demos/domino --longos         # mil partidas, e cada nível contra o de baixo, em 40 segundos
```

Rodam [no mesmo script do jogo](../../docs/testar-o-jogo.md), com os tetos dele, sem placa de vídeo nem janela. O `ctest` roda os
primeiros; os demorados são à mão, depois de mexer aqui.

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

Regras e código escritos do zero para o Ateliê, com licença MIT. Não há arte, letra nem som ainda.
