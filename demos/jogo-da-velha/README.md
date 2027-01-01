# Jogo da velha

O jogo mais simples das [demos](../../docs/demos.md). **Por enquanto só há as regras, o placar e a máquina que joga.** Tela, menu, som, salvar e
exportar vêm depois, com o molde das demos: ainda não dá para jogar com a mão.

## As regras

- A mesa tem nove casas, três por três. Um joga com o xis, o outro com a bola.
- Cada um, na sua vez, marca uma casa vazia. Marca posta não sai.
- Quem fecha três marcas em linha, na horizontal, na vertical ou na diagonal, ganha.
- Mesa cheia sem linha é velha: ninguém ganha.
- No placar, cada vitória e cada velha contam um. A primeira partida começa com o xis; dali em diante, quem começa se alterna.

## Como jogar

Contra outra pessoa ou contra a máquina. As casas têm número:

```
1 2 3
4 5 6
7 8 9
```

| Nível | Contas por lance, no máximo | O que ela vê |
|---|---|---|
| fácil | 9 | fecha a própria linha; não vê a sua |
| médio | 81 | fecha a dela e tapa a sua; cai em armadilha de duas linhas |
| difícil | 6.045 | a partida inteira: não perde nunca |

Uma conta é uma posição olhada. Perto do fim sobram poucas casas, e o médio também passa a ver tudo.

## Como está feito

| Arquivo | O que oferece |
|---|---|
| [regras/rules.lua](regras/rules.lua) | `rules.new_game`, `legal_moves`, `play`, `undo`, `result`, `new_score`, `add_result` |
| [regras/machine.lua](regras/machine.lua) | `machine.levels`, `best_moves`, `choose` |

```lua
local game = rules.new_game()                                    -- {cells = {0, 0, ...}, turn = 1, moves = {}}
game = rules.play(game, 5)                                       -- outro estado; o de antes continua como era
game = rules.play(game, machine.choose(game, machine.levels.hard, draw))  -- draw(n) devolve um inteiro de 1 a n
local result = rules.result(game)                                -- nil, {winner = 1, line = {1, 5, 9}} ou {winner = 0}
```

Lance recusado devolve `nil` e o motivo, em português. O estado e o placar são só números e listas de números.

## Testar

Com um Lua 5.4 qualquer, sem tela:

```
lua demos/jogo-da-velha/testes/run.lua
```

Os testes percorrem as 255.168 partidas possíveis e conferem quantas cada um ganha. Depois põem a máquina difícil contra todos os lances do outro
lado, começando e jogando depois, com todos os lances que ela pode sortear: ela não perde em nenhuma.

Os mesmos arquivos rodam como [script do Ateliê](../../docs/scripts.md), dentro dos tetos dele; o começo de [testes/run.lua](testes/run.lua) diz como.
O lance mais caro, o difícil na mesa vazia, gasta cerca de metade do teto de um milhão de instruções por chamada.

## O que a linguagem precisou

**Foi fácil**

- Devolver `nil` e o motivo no lance recusado: dois valores, sem criar estrutura.
- Receber o sorteio como função.
- Operações de bits para a busca. Com a mesa em dois números de nove bits, olhar uma posição não copia lista nenhuma.
- Corrotina, para dividir um teste longo em pedaços que cabem no teto de instruções.

**Faltou**

- Vários arquivos. O script do Ateliê não tem `require`, então cada arquivo põe uma tabela global, `rules` ou `machine`, e quem carrega junta os
  textos na ordem certa. A linha que o erro diz passa a ser a do texto junto, e não a do arquivo.
- Tipo conferido antes de rodar. Campo com nome errado vira `nil` e só aparece quando alguém passa por ali.
- Valor que não muda. Nada impede a tela de mexer no estado que recebeu; só um teste garante que as regras não mexem.

**Ficou feio**

- Copiar o estado à mão, campo por campo, a cada lance.
- Enumeração: 0, 1 e 2 são casa vazia, xis e bola, e só o comentário diz isso.

## Créditos

Código do Ateliê, com licença MIT. Ainda não há arte nem som.
