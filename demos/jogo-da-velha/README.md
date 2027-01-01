# Jogo da velha

O jogo mais simples das [demos](../../docs/demos.md), do menu ao fim: contra a máquina, em três níveis, ou contra outra pessoa no mesmo aparelho, com
placar, desfazer, opções, partida guardada e dois idiomas.

![Uma partida contra a máquina, e a linha acesa no fim](../../docs/imagens/jogo-da-velha.jpg)

## As regras

- A mesa tem nove casas, três por três. Um joga com o xis, o outro com a bola.
- Cada um, na sua vez, marca uma casa vazia. Marca posta não sai.
- Quem fecha três marcas em linha, na horizontal, na vertical ou na diagonal, ganha.
- Mesa cheia sem linha é velha: ninguém ganha.
- No placar, cada vitória e cada velha contam um. Quem começa a primeira se escolhe; em **Jogar de novo**, quem começa se alterna.

## Como jogar

```
build/jogador/jogador demos/jogo-da-velha
```

| Para | Toque ou mouse | Teclado | Controle |
|---|---|---|---|
| escolher a casa | nela | setas, e **espaço** ou **Enter** | direcional, e **A** |
| desfazer | no botão | **Backspace** | **B** |
| pausar | no botão | **Esc** | **Start** |

Contra a máquina, você é o xis, e desfazer tira o lance dela e o seu. Quem toca enquanto uma marca anda a vê chegar logo. A partida é guardada a cada
lance: saia quando quiser, e volte em **Continuar**.

Na tela do fim não se desfaz: ali, **Esc**, **Start** e **B** vão para o menu, e **Backspace** não faz nada. A partida que se começa pelo menu tem placar novo; para manter o placar,
**Jogar de novo**.

| Nível | Contas por lance, no máximo | O que ela vê |
|---|---|---|
| fácil | 9 | fecha a própria linha; só vê a sua quando restam três casas ou menos |
| médio | 81 | fecha a dela e tapa a sua; cai em armadilha de duas linhas. Com quatro casas ou menos, vê tudo |
| difícil | 6.045 | a partida inteira: não perde nunca |

Uma conta é uma posição olhada. Antes de pensar, a máquina vê quantos lances à frente cabem no limite: com menos casas vazias, cabem mais.

## Como está feito

| Arquivo | O que oferece |
|---|---|
| [regras/rules.lua](regras/rules.lua) | `rules.new_game`, `legal_moves`, `play`, `undo`, `result`, `new_score`, `add_result` |
| [regras/machine.lua](regras/machine.lua) | `machine.levels`, `best_moves`, `choose` |
| [scripts/jogo.lua](scripts/jogo.lua) | a tela: põe as marcas, anima, chama a máquina ao lado, guarda e diz quem ganhou |
| [arte/pintar.py](arte/pintar.py) | o papel, as marcas e o fundo, pintados por programa |
| `telas/`, `idiomas/` | os botões e os textos |
| `comum/` | o menu, a pausa, a mesa e o pincel, iguais em todas as demos |

```lua
local rules, machine = incluir("regras/rules.lua"), incluir("regras/machine.lua")
local game = rules.new_game()                                    -- {cells = {0, 0, ...}, turn = 1, moves = {}}
game = rules.play(game, 5)                                       -- outro estado; o de antes continua como era
game = rules.play(game, machine.choose(game, machine.levels.hard, draw))  -- draw(n) devolve um inteiro de 1 a n
local result = rules.result(game)                                -- nil, {winner = 1, line = {1, 5, 9}} ou {winner = 0}
```

Lance recusado devolve `nil` e o motivo, em português. O estado e o placar são só números e listas de números.

## Testar

```
build/nucleo/testar demos/jogo-da-velha                     # as regras e a máquina, em um segundo
python3 ferramentas/conferir.py demo demos/jogo-da-velha    # tudo: também o percurso do menu ao fim, nos dois idiomas, e o pacote exportado
```

Os das regras rodam [no mesmo script do jogo](../../docs/testar-o-jogo.md), com os tetos dele, sem placa de vídeo nem janela. O `ctest` roda os dois
comandos.

Os testes percorrem as 255.168 partidas possíveis e conferem quantas cada um ganha. Depois põem a máquina difícil contra todos os lances do outro
lado, começando e jogando depois, com todos os lances que ela pode sortear: ela não perde em nenhuma.

O percurso joga com o dedo, o mouse, o teclado e o controle, sai no meio e volta.

O lance mais caro, o difícil na mesa vazia, gasta cerca de metade do teto de um milhão de instruções por chamada.

## Exportar

```
python3 ferramentas/exportar.py build/jogador/jogador demos/jogo-da-velha
```

Sai um pacote que abre em outra máquina, sem instalar nada: [como exportar](../../docs/exportar.md).

## O que a linguagem precisou

**Foi fácil**

- Devolver `nil` e o motivo no lance recusado: dois valores, sem criar estrutura.
- Receber o sorteio como função.
- Operações de bits para a busca. Com a mesa em dois números de nove bits, olhar uma posição não copia lista nenhuma.
- Corrotina, para dividir um teste longo em pedaços que cabem no teto de instruções.
- Vários arquivos, desde que o motor ganhou `incluir`: cada um devolve a sua tabela, e o erro diz o arquivo e a linha certos.

**Faltou**

- Tipo conferido antes de rodar. Campo com nome errado vira `nil` e só aparece quando alguém passa por ali.
- Valor que não muda. Nada impede a tela de mexer no estado que recebeu; só um teste garante que as regras não mexem.

- Constante: o tamanho das casas está no script e em `arte/pintar.py`, e só um comentário liga os dois.

**Ficou feio**

- Copiar o estado à mão, campo por campo, a cada lance.
- Enumeração: 0, 1 e 2 são casa vazia, xis e bola, e só o comentário diz isso.
- A função que pensa ao lado tem de ser global, e se chama pelo nome, entre aspas.

## Créditos

Código do Ateliê, com licença MIT. A arte sai de [arte/pintar.py](arte/pintar.py), e os sons são os do Ateliê, todos em CC0. Cada arquivo tem a sua ficha em
[fichas.toml](fichas.toml).
