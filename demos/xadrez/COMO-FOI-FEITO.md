# Como foi feito o xadrez

Passo a passo para refazer do zero, com o Ateliê compilado. As regras vieram antes da tela, e foram provadas sem ela. As [damas](../damas/COMO-FOI-FEITO.md) vieram antes, e o
tabuleiro é o delas.

## 1. As regras e a máquina

Em `regras/board.lua`, `regras/notation.lua` e `regras/machine.lua`. O [README](README.md) diz cada regra e como se chamam as funções. A casa é um número, com a1 em 22, e um
lance é um número só.

## 2. O resto da pasta

```
python3 ferramentas/novo.py "Xadrez" --demo mesa --em demos
```

A pasta já existia, com as regras: entrou só o que faltava, com menu, pausa, opções, telas, dois idiomas e sons. `comum/` não se muda.

Copie das damas, sem mudar, `scripts/tabuleiro.lua` e `arte/tabuleiro.py`.

## 3. A arte

Em `arte/pintar.py`. Cada peça é uma lista de formas: `both` faz as duas metades iguais, `smooth` passa uma curva pelos pontos, e `foot` é o pé, o mesmo em todas. `piece` pinta
primeiro o contorno de todas, depois a sombra e, por cima, a face um pouco mais estreita: é o que dá volume.

| Imagem | Na cena | O que é |
|---|---|---|
| `tabuleiro.png`, `tabuleiro-virado.png` | 688 por 688 | casas de 80, claras e azuis, com a1 escura, e a beira com letras e números |
| `peao`, `cavalo`, `bispo`, `torre`, `dama`, `rei`, com `-branco` e `-preto` | 80 por 80 | as peças; a dama tem cinco pontas com bolas, e o rei, dois lóbulos largos e a cruz |
| `pode.png`, `escolhida.png`, `tomada.png` | 80 por 80 | a beira da casa: verde, laranja e vermelha |
| `destino.png`, `ultimo.png`, `xeque.png` | 80 por 80 | a bolinha, a casa amarelada do último lance, e a avermelhada do rei |

Apague `palito.png`, rode `python3 arte/pintar.py` e escreva a ficha de cada uma em `fichas.toml`.

## 4. A tela do jogo

Em `scripts/jogo.lua`, com as funções do molde:

1. `comeco` recupera a partida com `Chess.load`, ou começa uma: as brancas são de quem se escolheu e, dali em diante, de um de cada vez.
2. `marca` pede os lances às regras: sem peça escolhida, marca as que podem jogar; com ela, para onde vai e o que toma; e sempre o rei em xeque.
3. `vai` joga o lance que para naquela casa. Se são vários, é promoção: guarda em `jogo.virando` qual peão espera, e `passo` abre a tela `promocao`.
   `vira_em` escolhe entre eles. Como está guardado, sair na pergunta e voltar mostra a mesma pergunta.
4. `joga` aplica a regra, escreve o lance, soma no placar se acabou, **guarda**, e anima: a peça, a tomada, a torre no roque e, na chegada, a peça nova.
5. `continua` confere as peças e as marcas. Se é a vez da máquina, `pede` chama `maquina` ao lado, com `mesa.pensa`: o quadro não trava, e os pontos do texto andam.
6. `desfaz` volta um lance, ou dois contra a máquina. Se ela ainda pensa, `para` joga fora a conta, e volta só o da pessoa.
   O dedo que já está na tela também se solta. Confira antes se há lance a desfazer.
7. `escritos` põe cada lance na língua da pessoa: `Nf3` vira `@lance.n`, que em português é `C`.

### O que se guarda

`salvar.guarda(partida)`, de `comum/partida.lua`, a cada lance, antes de animar. Se não deu, o texto `sem-guardar` toma o lugar das vitórias, no `placar` e no `fim`. `escolhas` e `placar` seguem o molde:

| Campo | O que é |
|---|---|
| `escolhas` | `adversario`, 1 a máquina e 2 outra pessoa; `nivel`, de 1 a 3; `comeca`, 1 você e 2 o outro |
| `placar` | `vitorias`, da pessoa 1 e da 2; `empates`; e `brancas`, quem está de brancas: troca em cada partida |
| `acabou` | verdadeiro desde o lance que acaba |
| `jogo.brancas`, `jogo.virado` | quem está de brancas nesta, e se o tabuleiro está virado: começa virado se é a pessoa 2 |
| `jogo.salvo` | o que `Chess.save` devolve: a posição do começo, em FEN, e os lances, em número |
| `jogo.escritos` | os lances como se escrevem, `Nf3`: calculá-los de novo a cada vez seria caro |
| `jogo.virando` | `{de, para}` do peão que espera a pessoa dizer em que vira |

No espaço 1, a partida guardada à parte é `{fen, pgn}`.

### Medidas, tempos e camadas

A cena tem 720 pontos de altura, com o zero no meio e o y para baixo. A casa de coluna `c` e linha `l`, de 1 a 8, fica em `((c - 4,5) × 80, (4,5 - l) × 80)`; virado o tabuleiro, os
dois trocam de sinal.

| Camada, em `imagem.ordem` | O que fica nela |
|---|---|
| 0 | o tabuleiro |
| 1 | as duas casas do último lance |
| 2 | a casa do rei em xeque; na 3, a beira verde e a da escolhida |
| 9, 10 | a peça tomada que some, e as peças paradas |
| 40 | a peça que anda |
| 50 | a bolinha de destino e a beira do que se toma |
| 60 | a peça no dedo |
| 1000 | o foco, que é da mesa |

| O que anda | Segundos |
|---|---|
| a peça, e a torre no roque | 0,28 |
| ao desfazer | 0,25 |
| a peça solta onde não vale, de volta | 0,15 |
| a tomada some | 0,2 |
| a peça da promoção, de 1,7 vez o tamanho ao normal, com a curva `mola` | 0,6 |
| a máquina espera, no mínimo | 0,4 |

O dedo que anda mais de 12 pontos arrasta; menos, toca. O dedo que encosta enquanto algo anda só apressa: até ele sair, não escolhe nada. Desfazer e virar chamam `tabuleiro.solta`, que
também o esquece.

### As funções das regras que a tela chama

| Função | O que dá |
|---|---|
| `Chess.read_position(fen)`, `Chess.write_position(s)` | a partida, `{board, turn, count, moves, kings, passing, number, start}`, ou nada e o motivo; e a posição em FEN |
| `Chess.square("e4")`, `Chess.name(55)`, `Chess.squares` | o número da casa, o nome, e as 64 |
| `Chess.moves(s, casa)` | os lances possíveis; com a casa, só os da peça dali |
| `Chess.parts(lance)` | de onde, para onde e a peça da promoção, ou 0 |
| `Chess.play(s, lance)`, `Chess.unmake(s)` | joga: verdadeiro, ou falso e o motivo; e desfaz, devolvendo o lance |
| `Chess.in_check(s)`, `Chess.status(s)` | se a vez está em xeque; e `playing`, `mate`, `stalemate`, `material`, `repetition` ou `fifty` |
| `Chess.write_move(s, lance)` | como se escreve; chame antes de jogar |
| `Chess.save(s)`, `Chess.load(salvo)` | o que se guarda, e a partida de volta, ou nada e o motivo |
| `Chess.write_game(s, etiquetas)`, `Chess.write_moves(s)`, `Chess.read_game(texto)` | um trabalho: o PGN, a lista dos lances escritos, ou a partida |
| `Chess.continue(trabalho, fatia)` | nada enquanto não acaba; depois, o resultado, ou falso e o motivo |
| `Machine.think(s, contas)` | o lance; `Machine.Levels` são as contas de cada nível |

A máquina escolhe pelo número de contas, e nunca pelo relógio nem por sorteio. Ela roda na função global `maquina`, em que não há tela: entram o que `Chess.save` devolve e as contas.

## 5. A partida em texto

Escrever ou ler um PGN comprido passa do teto de uma chamada. Por isso há um `trabalho`, e `passo` faz vinte lances dele por vez. `abre_texto` escreve o PGN e, quando acaba,
abre a tela `partida`; `guarda_texto` o grava no espaço 1; `abre_outra` lê um texto, PGN ou FEN, escreve de novo os lances e troca a partida da mesa.

`ler_texto` é erro se o arquivo falta, passa de 1 MB ou não é UTF-8: `pcall` o segura, e `nao_deu_por` encurta o motivo, que pode trazer um pedaço do arquivo. Com uma partida em curso, a
tela `trocar` pergunta antes.

Em `partidas/abrir.txt` vai uma partida pequena de exemplo, em que se pode tomar de passagem.

## 6. As telas e os textos

- `telas/placar.tela.toml`: à esquerda, a vez, as vitórias e o recado; à direita, os lances, com o último à vista; embaixo, desfazer e pausa.
- `telas/promocao.tela.toml`: uma fileira com quatro peças; o script troca a cor delas.
- `telas/partida.tela.toml`: a posição, todos os lances, e os botões de guardar e abrir.
- `telas/pausa.tela.toml` ganha `virar` e `texto`, e `telas/fim.tela.toml`, `motivo`, com os botões numa caixa própria, embaixo.
- Em `promocao`, `partida` e `trocar`, `volta = "pausar"` e um botão `pausar`: **Esc** e **Start** pausam ali também, e não decidem nada. Em `fim` vai só o botão.
- Em `cenas/menu.cena.toml`, o tabuleiro e as peças no lugar do começo, atrás do menu.

## 7. O som

Os do molde, e mais `captura.wav`, `poder.wav`, `erro.wav` e `aviso.wav`, para o xeque, copiados de `arte/sons`, com a ficha.

## 8. Os testes da tela

`testes/apoio/motor.lua` é o motor de mentira das damas, igual. Com ele, `testes/tela.lua` aperta cada botão, abre textos com defeito e joga partidas ao acaso,
com a mão um passo de cada vez (`motor.mexe`); de tempos em tempos, compara as peças da tela com as da partida. Teste comprido chama `coroutine.yield()` entre uma jogada e outra, para não passar do teto de instruções.

## 9. O percurso

Em `testes/percurso.txt`. A partida é `1. e4 a6 2. e5 d5 3. exd6 Bf5 4. dxe7 Nc6 5. exd8=Q+ Rxd8 6. Nf3 Bd6 7. Be2 Nf6 8. O-O Nb8 9. Qe1 Bf8 10. Bb5#`: o fim foi achado por um programa que
procurou o mate mais curto dali. Rode `python3 ferramentas/conferir.py demo demos/xadrez --fotos FOTOS`, olhe as fotos, e de novo com `--tela 480x800`.
