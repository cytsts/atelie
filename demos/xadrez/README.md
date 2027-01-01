# Xadrez

Xadrez completo, do menu ao fim: contra a máquina, em três níveis, ou contra outra pessoa no mesmo aparelho, com a lista dos lances, desfazer, placar, a partida em
FEN e PGN, e dois idiomas. Regras, máquina e peças são nossas, escritas e desenhadas do zero.

![Xeque: a casa do rei fica vermelha, e a beira verde mostra as peças que podem tirá-lo dali](../../docs/imagens/xadrez.jpg)

## As regras

- Cada peça anda e toma como na regra oficial. Quem está em xeque tem de sair dele, e nenhum lance pode deixar o próprio rei em xeque.
- **Roque:** o rei anda duas casas para o lado da torre, e ela pula para o outro lado dele. Só se nenhum dos dois andou ainda, se não há peça no
  meio e se o rei não está em xeque, não passa por casa atacada e não chega numa.
- **Tomada de passagem:** o peão que andou duas casas pode ser tomado como se tivesse andado uma, só no lance seguinte.
- **Promoção:** o peão que chega à última linha vira dama, torre, bispo ou cavalo.
- **Mate:** o rei está em xeque e não há lance. Quem deu o xeque vence.
- **Empate:** afogamento (não há lance, e não há xeque); a mesma posição pela terceira vez; cinquenta lances de cada lado sem tomada nem peão;
  e falta de peças: rei contra rei, com um cavalo ou um bispo só, ou com bispos que andam todos na mesma cor.

Na regra oficial, a terceira repetição e os cinquenta lances só empatam se um jogador pedir. Aqui `Chess.status` já diz que empatou, e quem decide
parar é o jogo: a tela para na hora, e diz o motivo. `Chess.play` continua aceitando lances depois disso, para ler partidas em que ninguém pediu. A regra oficial também empata
qualquer posição em que o mate é impossível, como a de peões todos travados; isso não é reconhecido.

## Como jogar

```
build/jogador/jogador demos/xadrez
```

| Para | Toque ou mouse | Teclado | Controle |
|---|---|---|---|
| escolher a peça, e depois a casa | nela, ou arrastando a peça até a casa | setas, e **espaço** ou **Enter** | direcional, e **A** |
| soltar a peça escolhida | nela de novo | **Backspace** | **B** |
| desfazer | no botão | **Backspace** | **B** |
| pausar, virar o tabuleiro, partida em texto | no botão | **Esc** | **Start** |

- As peças com a beira verde podem jogar. A escolhida fica com a beira laranja; a bolinha é para onde ela vai, e a beira vermelha, o que ela toma.
- **Roque:** leve o rei duas casas para o lado; a torre vai sozinha. **Tomada de passagem:** leve o peão à casa em diagonal, que está vazia e marcada de vermelho.
- **Promoção:** o peão chega ao fim, e a tela pergunta em que peça ele vira. Dá para voltar atrás.
- **Xeque:** a casa do rei fica vermelha, e o lado avisa.
- Quem começa joga de brancas. Se não é você, o tabuleiro já vem virado. Em **De novo**, quem começa se alterna.
- **B** e **Start** dentro de uma tela: na pausa, voltam ao jogo; no fim, vão ao menu; na promoção, na partida em texto e na pergunta antes de abrir outra, pausam. Nenhum dos dois desfaz lance ali.
- Contra a máquina, desfazer tira o lance dela e o seu; enquanto ela pensa, só o seu. O lance com que ela abre a partida não se desfaz, nem a partida que acabou. Com uma
  peça escolhida, ou no dedo, desfazer só a solta. A partida é guardada a cada lance: saia quando quiser, e volte em **Continuar**.

**A partida em texto**, na pausa, também depois do fim, mostra a posição em FEN e todos os lances:

- **Guardar esta partida** grava o FEN e o PGN no espaço 1 da [pasta de partidas](../../docs/salvar.md), `~/.local/share/atelie/Xadrez/espaco-1.partida.toml`, e escreve o PGN no terminal: é dele
  que se copia. O script ainda não alcança a área de transferência do sistema, nem escreve um `.pgn` solto.
- **Abrir a guardada** põe essa partida na mesa, no lugar da que está lá. Se há uma em curso, pergunta antes.
- **Abrir partidas/abrir.txt** lê o arquivo [partidas/abrir.txt](partidas/abrir.txt), na pasta do jogo. Troque o texto dele por um PGN ou por uma posição em FEN, e abra o jogo de novo.

O arquivo que falta, passa de 1 MB, não é UTF-8 ou tem defeito é recusado com o motivo, em português, e a partida da mesa continua.

## Como está feito

| Arquivo | O que tem |
|---|---|
| [regras/board.lua](regras/board.lua) | tabuleiro, lances possíveis, fazer, desfazer, mate e empates |
| [regras/notation.lua](regras/notation.lua) | posição em FEN, partida em PGN, lance como se escreve, e o que se guarda |
| [regras/machine.lua](regras/machine.lua) | a máquina |
| [scripts/jogo.lua](scripts/jogo.lua) | a tela: escolhe, anima, pergunta a promoção, escreve os lances, chama a máquina ao lado e diz como acabou |
| [scripts/tabuleiro.lua](scripts/tabuleiro.lua) | o tabuleiro de oito por oito: peças que andam, marcas, virar e arrastar. Igual nas [damas](../damas/README.md) |
| [arte/pintar.py](arte/pintar.py), [arte/tabuleiro.py](arte/tabuleiro.py) | as peças, o tabuleiro e as marcas, pintados por programa. O segundo é igual nas damas |
| `comum/` | o menu, a pausa, a partida nova, a mesa e o pincel, iguais em todas as demos |
| `testes/` | um teste por regra e as contagens de sequências; em `longos/`, as contagens cheias e as partidas entre os níveis |

## As regras no seu script

```lua
local Chess, Machine = incluir("regras/notation.lua"), incluir("regras/machine.lua")
local game = Chess.read_position()                          -- do começo; ou de uma posição, em FEN
Chess.play(game, Chess.read_move(game, "e4"))               -- devolve false se o lance não é possível
local moves = Chess.moves(game, Chess.square("e7"))         -- para onde pode ir a peça tocada
local from, to, promotion = Chess.parts(moves[1])           -- as casas do lance; Chess.name(to) dá "e5"
Chess.unmake(game)                                          -- desfaz
dizer(Chess.status(game))                                   -- playing, mate, stalemate, material, repetition ou fifty

local thinking = Machine.start(game, Machine.Levels[2])     -- a máquina, no nível médio
local move = Machine.continue(thinking, 50)                 -- a cada quadro, até vir o lance

local writing = Chess.write_game(game, {{"White", "Ana"}, {"Black", "Máquina"}})
local text, why = Chess.continue(writing, 20)               -- PGN, também em fatias: nil até acabar; aí o texto, ou false e o motivo
local reading = Chess.read_game(text)
local again, tags, result = Chess.continue(reading, 20)     -- o mesmo para ler: a partida, ou false e o motivo em `tags`
```

Para guardar a partida no meio, `Chess.save(game)` devolve onde ela começou e a lista dos lances, só texto e números, e `Chess.load` a refaz
numa chamada só, conferindo cada lance: um arquivo estragado volta `nil` e o motivo. A tabela `game` inteira também é só de números e textos,
mas tem inteiros de 64 bits, que não cabem num campo da cena sem perder os últimos algarismos.

**Tamanho:** uma partida vai até 1.000 meios lances, 500 de cada lado. Daí em diante `Chess.play` devolve `false` e o motivo, e uma partida
guardada, ou em PGN, maior que isso é recusada. O teto do motor é um milhão de instruções por chamada: abrir a guardada desse tamanho gasta cerca
de 470 mil, e cada fatia de vinte passos do PGN, até 200 mil numa partida ao acaso.

O PGN só é gravado se der para ler de volta: etiqueta repetida, com quebra de linha ou de nome com espaço ou acento é recusada com o motivo.

Do PGN lido, comentários, variantes e notas são pulados, e não voltam ao gravar. Um texto com várias partidas é recusado: lê-se uma por vez.

## A máquina

Ela olha os lances à frente com corte alfa-beta, segue as trocas até o fim e dá nota pela soma das peças e do lugar de cada uma. Pensa por **número
de contas**, não por tempo: uma conta é uma posição olhada. Com as mesmas contas, o lance é sempre o mesmo, em qualquer aparelho. Por isso duas
partidas com os mesmos lances da pessoa saem iguais.

Em cem partidas, cinquenta começos sorteados jogados dos dois lados, medidas em 01/01/2027:

| Nível | Contas por lance | Contra o de baixo |
|---|---|---|
| 1, fácil | 60 | — |
| 2, médio | 600 | 98 pontos: 98 vitórias e 2 derrotas |
| 3, difícil | 6.000 | 90,5 pontos: 87 vitórias, 7 empates e 6 derrotas |

O nível 1 é fraco para outra máquina; se ele é fácil para uma pessoa que está aprendendo, ninguém conferiu ainda.

## Testar

```
build/nucleo/testar demos/xadrez                  # cada regra, FEN, PGN, a máquina e as contagens menores, em 6 segundos
build/nucleo/testar demos/xadrez --longos         # as contagens cheias e as partidas entre os níveis, em um minuto
python3 ferramentas/conferir.py demo demos/xadrez # tudo: também o percurso do menu ao fim, nos dois idiomas, e o pacote exportado
```

O percurso joga com o dedo, tocando e arrastando, o mouse, o teclado e o controle: passa por tomada de passagem, promoção, roque, xeque e mate, guarda a partida em
texto, abre uma de arquivo, sai no meio e volta.

[testes/tela.lua](testes/tela.lua) joga a tela sem placa de vídeo, com um motor de mentira: aperta cada botão da promoção, da partida em texto e da pergunta antes de trocar,
abre textos com defeito, e joga 40 partidas ao acaso, do começo ou de posições com promoção, roque e tomada de passagem: o dedo encosta, anda e solta aos poucos, e no meio se desfaz, pausa, vira e abre texto,
desde antes de a máquina abrir. De tempos em tempos tudo para, e as peças da tela têm de ser as da partida, e ela ainda andar. O sorteio não lê os recados da tela.

[testes/caixas.lua](testes/caixas.lua) confere que o placar e a tela do fim cabem ao lado do tabuleiro em 640 por 360, e em cima e embaixo dele em 480 por 800, com o texto mais
comprido de cada linha, nas duas línguas.

Os das regras rodam [no mesmo script do jogo](../../docs/testar-o-jogo.md), com os tetos dele, sem placa de vídeo nem janela. O `ctest` roda os
primeiros; os demorados são à mão, depois de mexer aqui.

Entre os níveis são 16 partidas de cada vez. As cem da tabela levam sete minutos: ponha `GAMES = 100` em
[testes/longos/levels.lua](testes/longos/levels.lua), e rode assim ao mexer na máquina.

As contagens batem com as seis posições de [docs/demos.md](../../docs/demos.md#como-se-confere), em todas as profundidades até a da tabela.

## O que falta

- Copiar e colar pela área de transferência: o motor a tem, e o script não.
- A máquina responde sempre igual aos mesmos lances, porque não sorteia nada.
- Nada disto foi medido num celular.

## Exportar

```
python3 ferramentas/exportar.py build/jogador/jogador demos/xadrez
```

Sai um pacote que abre em outra máquina, sem instalar nada: [como exportar](../../docs/exportar.md).

## Créditos

Regras, máquina, telas e testes são do Ateliê, sob a licença MIT. A arte sai de [arte/pintar.py](arte/pintar.py), e os sons são os do Ateliê, todos em CC0: cada arquivo tem a sua ficha
em [fichas.toml](fichas.toml). As seis posições e as contagens vêm da
[Chess Programming Wiki](https://www.chessprogramming.org/Perft_Results).

## O que a linguagem precisou

**Foi fácil**

- Inteiro de 64 bits com operações de bits: um lance é um número só, e a marca da posição, que acha a repetição, é um ou exclusivo.
- Devolver mais de um valor: `nil` e o motivo, em toda leitura de texto.
- Corrotina: a busca é recursiva e para no meio, no fim da fatia, sem virar máquina de estados.
- Padrões de texto bastaram para ler FEN e PGN.

**Faltou**

- Constante de verdade e enumeração: as peças são números de 1 a 6, e o código tem `piece == 6` onde queria dizer rei.
- Pular uma volta do laço: sem `continue`, o gerador de lances ficou com um `if` dentro do outro.
- Tipo conferido antes de rodar: um nome de campo errado só aparece como `nil`, longe de onde nasceu.

**Ficou feio**

- A velocidade pediu código repetido: chamar função para cada casa custa caro, e cada peça tem o seu laço.
- Lista começa em 1, e por isso a casa a1 é 22, e não um número que se adivinhe.
- O teto de um milhão de instruções por chamada obriga a partir em fatias não só a máquina, mas também ler e gravar uma partida longa em PGN. Com
  50 contas por fatia, a máquina gastou no máximo 213 mil.
- `a and b or c` no lugar de escolher entre dois valores.
- Duas escritas do mesmo lance: a regra diz `Nf3`, e a tela, `Cf3`. Cada letra de peça virou um texto de `idiomas/`.
- Uma tela aberta para o jogo, e com ele o PGN que se escreve em fatias: a tela só abre quando o texto está pronto.
