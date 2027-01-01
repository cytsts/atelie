# Como foi feito o Empurra-caixas

Passo a passo para refazer do zero, com o Ateliê compilado. As regras e as fases vieram antes da tela, e foram provadas sem ela.

## 1. As regras

Em `regras/rules.lua`, funções que recebem a fase e a partida e devolvem outra partida: `new_game`, `move`, `undo`, `steps`, `pushes`, `is_solved`, `stuck`, `restore` e `distance`. A partida
guarda os passos num texto, uma letra por passo, maiúscula quando empurrou: desfazer e contar saem dele.

As casas vão de 1 a largura vezes altura, da esquerda para a direita e de cima para baixo. A partida é `{drawing, moves, player, boxes}`: o desenho da fase, os passos, a casa da pessoa e a
lista das casas das caixas.

| Função | Devolve |
|---|---|
| `new_game(level)` | a partida no começo |
| `move(level, game, direction)` | a partida depois e o movimento; ou `nil` e o motivo. `direction` é `"left"`, `"right"`, `"up"` ou `"down"` |
| `undo(level, game)` | a partida de antes e o movimento ao contrário; ou `nil` e o motivo |
| `restore(level, saved)` | a partida guardada, com os passos refeitos e conferidos um a um; ou `nil` e o motivo. Estragada, ou de um desenho que mudou, não serve |
| `steps(game)`, `pushes(game)`, `is_solved(level, game)` | quantos passos, quantos empurrões, e se acabou |
| `stuck(level, game)` | a lista dos números das caixas presas num canto |
| `distance(level, way)` | de uma casa à do lado: -1, 1, menos a largura ou a largura. `way` é o nome do lado ou a letra do passo |

O movimento é `{from, to, box, solved}`: de onde e para onde foi a pessoa, a caixa que andou, e se a fase acabou. `box` é `nil`, ou `{index, from, to, stuck}`: o número dela, de onde, para
onde, e se parou num canto fora do lugar.

## 2. As fases

Cada uma é um texto em `fases/`, com a licença, o nome e o desenho. `regras/reader.lua` o lê, e recusa com a linha e o motivo; `regras/levels.lua` abre a de número pedido, com `open(número)`, e diz quantas há, em `COUNT`. O formato e
o jeito de fazer uma nova estão no [README](README.md#o-formato-da-fase). `testes/levels.lua` prova a solução de cada uma.

A fase lida é `level`:

| Campo | O que é |
|---|---|
| `name`, `drawing` | o nome, e as linhas do desenho num texto só |
| `width`, `height` | o tamanho, em casas |
| `walls`, `inside`, `goals`, `corners` | uma resposta de sim ou não por casa: parede, chão de dentro, lugar de caixa, e canto fora do lugar, de onde caixa não sai |
| `player`, `boxes` | a casa da pessoa e a de cada caixa, no começo |

## 3. O caminho até o toque

Em `regras/path.lua`, uma busca em largura a partir da pessoa, que não passa por parede nem por caixa, e devolve a lista de direções.
O arquivo é uma função só, `path(level, game, to)`: `{"left", "up"}`, a lista vazia se a pessoa já está lá, ou `nil` se não há caminho livre. O teste é `testes/path.lua`. Rode
`build/nucleo/testar demos/empurra-caixas`.

## 4. O resto da pasta

```
python3 ferramentas/novo.py "Empurra-caixas" --demo mesa --em demos
```

A pasta já existia, com as regras: entrou só o que faltava. `comum/` não se muda. A fase se escolhe dentro do jogo: apague `telas/nova.tela.toml` e a linha `menu.escolhas` de
`cenas/menu.cena.toml`.

## 5. A arte

Em `arte/pintar.py`, troque o palito do molde por estas, e apague `palito.png`:

| Imagem | Tamanho | O que é |
|---|---|---|
| `chao.png`, `parede.png` | 128 por 128 | piso de areia e blocos verde-azulados, pintados até a beira, para não haver fresta |
| `lugar.png` | 128 por 128 | um alvo vermelho, transparente em volta |
| `caixa.png`, `caixa-no-lugar.png`, `caixa-presa.png` | 128 por 128 | madeira; verde, com um certo; cinza, com um xis |
| `pessoa-baixo.png`, `pessoa-cima.png`, `pessoa-lado.png` | 128 por 128 | capacete amarelo e macacão azul; a do lado olha para a direita, e a cena a espelha |
| `alvo.png` | 128 por 128 | um anel azul, onde se tocou |
| `cartao.png`, `cartao-feito.png` | 118 por 118 | o cartão de cada fase |
| `feita.png`, `passos.png` | 36 e 40 de lado | o certo e as pegadas do cartão |
| `algarismos.png` | 440 por 64 | de 0 a 9, cada um em 44 por 64; a cena mostra um pedaço |
| `seta-cima.png`, `seta-baixo.png`, `seta-esquerda.png`, `seta-direita.png` | 150 por 150 | os botões de direção |
| `fundo.png` | 256 por 256 | verde-azulado escuro; a cena o estica |

Rode `python3 arte/pintar.py`, e escreva uma ficha por arquivo em `fichas.toml`.

Em `cenas/menu.cena.toml`, atrás do menu, ponha um armazém: fileiras de chão e de parede, cada uma uma peça só, com `imagem.repete`, e a pessoa, caixas e lugares por cima.

## 6. As telas e os textos

- `telas/fases.tela.toml`: ao lado da grade, o título, quantas estão feitas, a dica, o aviso de fase estragada, que toma o lugar dela, e **Pausa**.
- `telas/placar.tela.toml`: o número e o nome da fase, os passos e o melhor; **Desfazer**, **Recomeçar** e **Pausa**; e, no outro canto, uma `grade` de duas linhas por três colunas com os
  quatro botões de direção, nas casas 2, 4, 5 e 6.
- `telas/fim.tela.toml`: **Fase seguinte**, **Jogar de novo**, **Desfazer**, **Escolher a fase** e **Ir para o menu**, com o aviso em cima e os botões embaixo, três num canto
  e dois no outro, para não tapar o armazém em pé.
  `volta = "menu"`, como no molde: **Esc**, **Start** e **B** vão para o menu, e nunca passam de fase.
- `telas/pausa.tela.toml`: a do molde, com **Recomeçar** e **Escolher a fase** a mais, que o script esconde quando não há fase aberta.

Em `idiomas/`, o nome de cada fase é `fases.nome_1` a `fases.nome_20`.

As caixas dos lados têm 320 de largura: assim nada cobre a fase, nem numa janela de 640 por 360.

## 7. A tela do jogo

Em `scripts/jogo.lua`. A grade e a fase são a mesma cena: troca-se o que está posto.

1. `comeco` recupera a partida e vai direto à fase que ficou no meio, ou à grade.
2. `abre_grade` põe vinte cartões em cinco colunas, a 126 pontos um do outro. Cada um tem 118, e é um lugar de `mesa.lugares`: dedo, mouse, setas e controle já saem prontos. O foco começa na primeira
   que falta.
3. `abre_fase` lê a fase e a monta no meio da tela. A casa tem 96 pontos, ou menos, até a fase caber num quadrado de 630: assim sobram os lados, com a janela deitada, e em cima e embaixo, em pé.
   A que tem o arquivo errado não abre: fica-se na grade, com o aviso.
4. `anda` aplica a regra, **guarda** e desliza a pessoa e a caixa. Quando chegam, `veste` troca a imagem de cada caixa conforme o lugar dela. No passo que acaba a fase, guarda também o
   melhor e a partida acabada: quem fecha o jogo ali não perde nada, e só a animação e a tela esperam.
5. `pelo_dedo` ouve o dedo, e o mouse apertado, que também é um. Cada gesto vale uma vez. Andou mais de 20 pontos da cena: é um passo, para o lado em que andou mais, e vale já, sem
   esperar soltar. Soltou antes disso: é um toque naquela casa. O jogador manda o arrasto também como seta, até o passo em que o dedo solta: ali as teclas não se ouvem.
6. `vai` empurra, se é a caixa encostada, ou segue o caminho de `regras/path.lua`, um passo por vez. Na própria pessoa, nada faz.
7. `teclas`: a batida vale já; segurada, repete. O mesmo para desfazer.
8. `pede` põe cada pedido numa fila de três. Enquanto há algum, `apressar_movimento` leva ao fim o que anda, e eles vêm em ordem. Cada um que sai da fila acaba com o caminho que se seguia.
   `larga` esquece a fila, o caminho com o anel, a tecla segurada e o gesto do dedo. Chame-a sempre que a tela ou a fase muda: no fim, na pausa, em cada botão dessas telas e ao abrir fase
   ou grade. Sem isso, a pessoa anda sozinha depois.
9. Com a fase acabada, `pula` faz as caixas crescerem de 0,75 ao tamanho delas. Com tudo parado e a fila vazia, `mostra_fim` abre a tela `fim`. Ela prende: não há mais passo, e um pedido
   na fila nunca sairia dela. Por isso os botões dela agem na hora, em `acionou`. Os da pausa esperam na fila, porque pode haver peça andando quando ela fecha.

| Tempo | Segundos |
|---|---|
| um passo | 0,13 |
| um passo do caminho tocado, e desfazer | 0,08 |
| até a tecla segurada repetir | 0,22 |
| o pulo das caixas, com a curva `mola` | 0,5 |

| Camada, em `imagem.ordem` | O que fica nela |
|---|---|
| 0 | parede e chão, com dois pontos a mais que a casa, para não haver fresta |
| 1 | lugares; na grade, os cartões |
| 2 | o anel de onde se tocou; na grade, algarismos, certos e pegadas |
| 3 | caixas |
| 4 | a pessoa |
| 1000 | o foco, de `comum/mesa.lua` |

O que se guarda, a cada passo, é `{jogo = {fase, partida}, acabou, sempre = {melhores}}`: o número da fase e a partida das regras; se ela acabou, e então o menu não oferece **Continuar**; e,
de cada fase, o menor número de passos, com 0 na que ainda não se fez. `comum/menu.lua` mantém `sempre` quando se começa outra partida.

## 8. O som

Do molde ficam `clique`, `vitoria` e `voltar`, e os outros se apagam; de `arte/sons` vêm `passo-1`, `passo-2`, `empurrar`, `acerto`, para a caixa no lugar, `aviso`, para a presa, e `erro`, para o lugar
aonde não se chega.

## 9. As provas

`testes/screen.lua` roda o script da tela com um jogador de mentira, e joga as vinte soluções. Como o de verdade, ele não dá passo com uma tela que prende aberta: aperte nele
cada botão dessas telas. O último teste dele sorteia teclas, toques, arrastos e botões em qualquer passo, também com as peças andando, e confere que cada botão fez só o que pede, e que o que se vê é
o que se guardou. `testes/percurso.txt` faz quatro fases com o dedo, o mouse, o teclado e o controle, prende uma
caixa e desfaz, passa por todos os botões do fim, **sai** no meio e volta. Rode `python3 ferramentas/conferir.py demo demos/empurra-caixas --fotos FOTOS`, olhe as fotos, e de novo com `--tela 480x800`.
