# Como foram feitas as damas

Passo a passo para refazer do zero, com o Ateliê compilado. As regras vieram antes da tela, e foram provadas sem ela.

## 1. As regras e a máquina

Em `regras/rules.lua` e `regras/machine.lua`. O [README](README.md) diz cada regra, com o artigo, e como se chamam as funções. O tabuleiro é uma lista de 32 números, só com
as casas escuras: 1 e 2 são pedra e dama brancas, -1 e -2, as pretas.

## 2. O que a tela precisa a mais

Em `regras/caminhos.lua`, três contas que a regra não faz, porque só a tela quer saber:

- `ways.name(10)` é `"c3"`, e `ways.number("c3")` é 10.
- `ways.all(board, lance)`: todas as voltas de uma tomada, parada por parada. A regra junta as que dão no mesmo, e a pessoa pode querer ir pelo outro lado.
- `ways.between(board, de, para)`: as casas com peça entre duas da mesma diagonal. É por elas que a tomada se apaga.
- `ways.why(board, lado, lances, de, para)`: por que um lance não vale. `must` é a captura obrigatória; `most`, a lei da maioria; `stuck`, peça trancada; `far`, casa aonde ela não
  chega.

`most` segue a tomada em série até o fim: a casa onde acaba uma menor também é dela. Em `testes/caminhos.lua`, um teste para cada uma, e a contagem das voltas contra um segundo gerador, em 400 posições sorteadas.

## 3. O resto da pasta

```
python3 ferramentas/novo.py "Damas" --demo mesa --em demos
```

A pasta já existia, com as regras: entrou só o que faltava, com menu, pausa, opções, telas, dois idiomas e sons. `comum/` não se muda.

## 4. A arte

Em `arte/tabuleiro.py`, o que serve a qualquer jogo de oito por oito: o tabuleiro com a beira, as letras em traços, e as marcas das casas. Em `arte/pintar.py`, as cores e as
pedras. Tudo com o dobro do tamanho que tem na cena, para ficar nítido numa tela grande:

| Imagem | Na cena | O que é |
|---|---|---|
| `tabuleiro.png`, `tabuleiro-virado.png` | 688 por 688 | casas de 80, com a1 escura, e uma beira de 24 com as letras e os números |
| `pedra-branca.png`, `pedra-preta.png` | 80 por 80 | um disco visto um pouco de cima, com o lado à mostra e dois sulcos |
| `dama-branca.png`, `dama-preta.png` | 80 por 80 | dois discos empilhados, com uma coroa dourada |
| `pode.png`, `escolhida.png` | 80 por 80 | a beira da casa: verde, e amarela |
| `destino.png`, `ultimo.png` | 80 por 80 | a bolinha, e a casa amarelada do último lance |

Apague `palito.png`, rode `python3 arte/pintar.py` e escreva a ficha de cada uma em `fichas.toml`.

## 5. O tabuleiro na tela

Em `scripts/tabuleiro.lua`, que não conhece regra nenhuma e vai igual para o xadrez. A casa é um texto, como `"c3"`.

1. `abre` põe a imagem, e diz à mesa as 64 casas. Casa clara também é lugar: as setas andam de uma em uma.
2. `confere` recebe casa e imagem, e deixa as peças exatamente assim. É chamada no fim de todo lance: o que a animação fez errado some ali.
3. `leva`, `desbota`, `tira`, `volta` e `coroa` animam. `marca` e `ultimo` trocam as marcas.
4. `passo` chama `mesa.passo` e olha o dedo: se ele anda mais de 12 pontos, é arrasto, e a peça vai com ele. Devolve `"toca"`, `"pega"`, `"larga"` ou `"desiste"`, e a casa.

## 6. A tela do jogo

Em `scripts/jogo.lua`, com as funções do molde:

1. `comeco` recupera a partida, e `passo` a refaz de 100 em 100 lances: inteira, não cabe numa chamada. Sem partida, começa uma: as brancas são de quem se escolheu e, dali em
   diante, de um de cada vez. Quem está de pretas vê o tabuleiro virado.
2. `pega` guarda a peça em `escolha`, com todas as voltas dela. `vai` anda por elas: enquanto só há um caminho, segue; se eles se separam, para, marca as casas e espera.
3. `explica` chama `ways.why` e põe o recado na tela. No meio de uma tomada, a conta é feita com a peça na casa em que ela parou.
4. `conclui` aplica a regra, soma no placar se acabou, **guarda** e, quando a peça chega, tira as tomadas e mostra a coroação.
5. `continua` confere as peças, marca o último lance e as que podem jogar e, se é a vez da máquina, chama `maquina` ao lado. A semente dela volta com o lance, e vai na partida.
6. `desfaz` solta a peça escolhida, se há uma; senão, volta um lance, ou dois contra a máquina. Se ela ainda pensa, `para` joga fora a conta, e volta só o da pessoa.
   O dedo que já está na tela também se solta: senão, ele escolheria entre os lances de antes. Confira antes se há lance a desfazer: calar a máquina e não desfazer deixa a partida parada.
7. O que pede a mesa parada, como virar, vai em `pendente`, e `passo` o faz. Com uma tela que prende aberta não há passos: feche-a antes.

### O que se guarda

`salvar.guarda(partida)`, de `comum/partida.lua`, a cada lance, antes de animar. Se não deu, o texto `sem-guardar` toma o lugar das vitórias, no `placar` e no `fim`. `escolhas` e `placar` seguem o molde:

| Campo | O que é |
|---|---|
| `escolhas` | `adversario`, 1 a máquina e 2 outra pessoa; `nivel`, de 1 a 3; `comeca`, 1 você e 2 o outro |
| `placar` | `vitorias`, da pessoa 1 e da 2; `empates`; e `brancas`, quem está de brancas: troca em cada partida |
| `acabou` | verdadeiro desde o lance que acaba |
| `jogo.brancas`, `jogo.virado` | quem está de brancas nesta, e se o tabuleiro está virado: começa virado se é a pessoa 2 |
| `jogo.lances` | o que `draughts.record` devolve: a posição do começo, a semente da máquina e cada lance |

### Medidas, tempos e camadas

A cena tem 720 pontos de altura, com o zero no meio e o y para baixo. A casa de coluna `c` e linha `l`, de 1 a 8, fica em `((c - 4,5) × 80, (4,5 - l) × 80)`; virado o tabuleiro, os
dois trocam de sinal.

| Camada, em `imagem.ordem` | O que fica nela |
|---|---|
| 0 | o tabuleiro |
| 1 | as duas casas do último lance |
| 2 | a beira verde e a da escolhida |
| 9, 10 | a peça tomada que some, e as peças paradas |
| 40 | a peça que anda |
| 50 | a bolinha de destino |
| 60 | a peça no dedo |
| 1000 | o foco, que é da mesa |

| O que anda | Segundos |
|---|---|
| a peça, por parada | 0,28 |
| ao desfazer | 0,25 |
| a peça solta onde não vale, de volta | 0,15 |
| as tomadas somem, no fim do lance; antes, ao passar por cada uma, ela fica com 0,35 de opacidade, em 0,15 | 0,2 |
| a dama nova, de 1,7 vez o tamanho ao normal, com a curva `mola` | 0,6 |
| a máquina espera, no mínimo | 0,4 |

O dedo que anda mais de 12 pontos arrasta; menos, toca. O dedo que encosta enquanto algo anda só apressa: até ele sair, não escolhe nada. Desfazer e virar chamam `tabuleiro.solta`, que
também o esquece.

### As funções das regras que a tela chama

| Função | O que dá |
|---|---|
| `draughts.new(posicao, semente)` | a partida, `{board, turn, log, machine_seed}`; sem posição, a do começo |
| `draughts.moves(jogo)` | a lista dos lances, com `most`, quantas peças se tomam; cada um é `{from, to, taken, path}`, e sem tomada não há os dois últimos |
| `draughts.play(jogo, lance)` | verdadeiro, ou falso e o motivo |
| `draughts.undo(jogo)` | volta um lance; `log[i]` é `{move, out}`, e `out`, as peças tomadas, na ordem de `taken` |
| `draughts.outcome(jogo)` | nada, se continua; ou o lado que ganhou, 0 no empate, e o motivo |
| `draughts.record(jogo)`, `draughts.replaying(lista)` | o que se guarda; e uma função que o refaz aos poucos: recebe quantos lances, e devolve a partida, falso e o motivo, ou nada |
| `machine.choose({board, turn}, contas, semente)` | o lance e a semente seguinte; `machine.LEVELS` são as contas de cada nível |

A máquina escolhe pelo número de contas, e nunca pelo relógio. Ela roda na função global `maquina`, em que não há tela: entram o tabuleiro, a vez, as contas e a semente.

## 7. As telas e os textos

- `telas/placar.tela.toml`: no alto à esquerda, a vez, as peças e as vitórias; no alto à direita, o recado, que some quando não há o que dizer; embaixo, desfazer e pausa.
- `telas/pausa.tela.toml` ganha o botão `virar`, e `telas/fim.tela.toml`, a linha `motivo`. Os botões do fim vão numa caixa própria, embaixo: em pé, o tabuleiro inteiro fica à vista.
  Um botão `pausar` leva à pausa, de onde se vira o tabuleiro também depois do fim.
- Em `cenas/menu.cena.toml`, o tabuleiro e as peças no lugar do começo, atrás do menu.
- Em `idiomas/`, um texto para cada motivo: `jogo.porque_most`, `fim.motivo_repetition`. O nome acaba como a regra o chama, e o script só junta os dois pedaços.

## 8. O som

Os do molde, e mais `captura.wav`, `poder.wav` e `erro.wav`, copiados de `arte/sons`, com a ficha.

## 9. Os testes da tela

Em `testes/apoio/motor.lua`, um motor de mentira: as funções que o script chama, sem desenhar. Ele não dá passos com uma tela que prende aberta, e demora a responder pela máquina. Com ele,
`testes/tela.lua` joga partidas ao acaso, com a mão um passo de cada vez (`motor.mexe`), e de tempos em tempos compara as peças da tela com as da partida.
Teste comprido chama `coroutine.yield()` entre uma jogada e outra, para
não passar do teto de instruções.

## 10. O percurso

Em `testes/percurso.txt`. A partida foi achada por um programa que sorteou milhares e guardou a mais curta em que aparecem a lei da maioria, um caminho a escolher e uma
coroação. Rode `python3 ferramentas/conferir.py demo demos/damas --fotos FOTOS`, olhe as fotos, e de novo com `--tela 480x800`.
