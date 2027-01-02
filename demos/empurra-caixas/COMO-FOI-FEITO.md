# Como foi feito o Empurra-caixas

Passo a passo para refazer do zero, com o Ateliê compilado. Leia antes o [README](README.md), que diz o que o jogo é, como se joga e como se escreve uma fase. As regras e as fases
vieram antes da tela, e foram provadas sem ela: escreva `regras/`, `fases/` e os testes delas primeiro, e só depois chame o `novo.py`.

## 1. As regras

O que elas dizem:

- A pessoa anda uma casa por vez, para os quatro lados. Parede não deixa passar.
- Andar contra uma caixa a empurra uma casa, se a de trás está livre: sem parede e sem outra caixa. Só uma por vez, e caixa não se puxa.
- Passo que não pode é recusado e não conta. Empurrar é também um passo.
- A fase acaba quando todas as caixas estão em lugares, qualquer uma em qualquer um. Dali não se anda mais: todo passo é recusado, e só se desfaz.
- Desfaz-se até o começo, um passo por vez, também depois do fim. Recomeçar é outra partida, e não se desfaz.
- Caixa presa é a que está num canto fora do lugar: uma parede à esquerda ou à direita, e outra em cima ou embaixo. Só avisa, e não impede de jogar.
- Uma partida tem no máximo 5.000 passos, e o seguinte é recusado: abrir a guardada refaz todos, e isso tem de caber numa chamada do script.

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

Cada uma é um texto em `fases/`, com a licença, o nome e o desenho. `regras/reader.lua` o lê, com `read(texto)`: devolve a fase, ou `nil` e um texto com a linha e o
motivo. `regras/levels.lua` abre a de número pedido, com `open(número)`, que põe o nome do arquivo antes do motivo, e diz quantas há, em `COUNT`. O formato e
o jeito de fazer uma nova estão no [README](README.md#o-formato-da-fase). `testes/levels.lua` prova a solução de cada uma.

Antes de desenhar, escreva dois arquivos, porque sem eles não se sabe se uma fase presta:

- `testes/apoio/solver.lua` acha a solução mais curta, com uma busca em largura: todas as situações a um passo do começo, depois a dois, até a primeira resolvida. Situação é a casa da pessoa
  e as casas que têm caixa, sem dizer qual é qual. Cabe num inteiro, com 58 bits para as casas de chão e 6 para a pessoa: daí o limite de 58 casas. Ele não chama as regras do jogo, e assim
  uns conferem os outros. Chame `coroutine.yield()` de tempos em tempos, porque são muitas situações.
- `testes/apoio/solutions.lua` devolve uma lista, com uma linha por fase, na ordem: `{floor = 3, pushes = 2, moves = "rRR"}`. `moves` é a solução, com as letras da partida; `floor`, quantos
  passos ela tem; e `pushes`, quantos empurrões, que são as maiúsculas. O teste procura solução com menos passos que `floor`, e não pode achar. Se falta a linha de uma
  fase, ele cai e diz a solução mais curta, ou que não há nenhuma.

São vinte fases, de `fases/01.txt` a `fases/20.txt`. Para este mesmo jogo, copie-as. Para fazer outras:

1. Desenhe a sala fechada, com os lugares, e ponha as caixas **nos lugares**, como no fim.
2. Ande de trás para a frente: a pessoa, encostada numa caixa, dá um passo para longe dela e a puxa junto. A casa para onde ela recua tem de estar livre. Entre um puxão
   e outro, ela anda até onde vai puxar de novo, sem atravessar parede nem caixa. Trocar de caixa e de lado deixa a
   fase mais difícil.
3. Onde parar é o começo. Passe o buscador: a solução mais curta pode ser menor que o caminho que você fez.
4. Curta demais? Puxe mais, ou mude uma parede. O alvo são os passos da [tabela do README](README.md#as-vinte-fases), de 3 na primeira a 173 na última, sem diminuir de uma para a outra.
   À mão, é só um alvo: da sexta em diante, quem achou o começo foi um programa.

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

A pasta já existia, com as regras: entrou só o que faltava, e as regras do molde, que são de outro jogo, ficaram de fora. Na pasta vazia elas entrariam, e seria preciso apagar
`regras/jogo.lua` e `testes/jogo.lua`. O `scripts/jogo.lua`, o `testes/percurso.txt`, o `README.md` e este passo a passo vêm falando do jogo do molde: escreva os seus no lugar. `comum/`
não se muda. A fase se escolhe dentro do jogo: apague `telas/nova.tela.toml` e a linha `menu.escolhas` de
`cenas/menu.cena.toml`.

## 5. A arte

Em `arte/pintar.py`, troque o palito do molde por estas, e apague `arte/palito.png`, a ficha dele em `fichas.toml` e as peças `palito-1` a `palito-10` de
`cenas/menu.cena.toml`:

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
| `foco.png` | 40 por 40 | o canto do foco, que já vem do molde e fica: aparece na grade |

Rode `python3 arte/pintar.py`, e escreva uma ficha por arquivo em `fichas.toml`.

Em `cenas/menu.cena.toml`, atrás do menu, ponha um armazém. São treze fileiras, de 96 em 96 pontos, a do meio na altura zero: sete de chão, e três de parede em cima e três embaixo.
Cada uma é uma peça só, de 98 por 98, com `imagem.repete`. Por cima vão a pessoa, nove caixas e quatro lugares: uns dos lados do menu, que aparecem com a janela deitada, e outros a 288 pontos
acima e abaixo do meio, que aparecem em pé.

## 6. As telas e os textos

- `telas/fases.tela.toml`: em cima, à esquerda, o título, quantas estão feitas, a dica e o aviso de fase estragada, que começa escondido e toma o lugar dela; embaixo, à esquerda, **Pausa**.
- `telas/placar.tela.toml`, em três cantos:
  - em cima, à esquerda, o número e o nome da fase, os passos e o melhor, que só aparece em fase já feita. Na mesma caixa, escondidos, a dica, que só aparece na fase 1 enquanto ela não foi
    feita, e o aviso de caixa presa no canto, que aparece enquanto houver alguma;
  - embaixo, à esquerda, **Desfazer**, **Recomeçar** e **Pausa**. Os dois primeiros ficam apagados enquanto não há passo;
  - embaixo, à direita, uma `grade` de duas linhas por três colunas, com os botões `cima`, `esquerda`, `baixo` e `direita` nas casas 2, 4, 5 e 6.
- `telas/fim.tela.toml`: **Fase seguinte**, **Jogar de novo**, **Desfazer**, **Escolher a fase** e **Ir para o menu**, com o aviso em cima, à esquerda, e os botões embaixo, os três
  primeiros à direita e os outros dois à esquerda, para não tapar o armazém em pé. Eles se chamam `seguinte`, `recomecar`, `desfazer`, `escolher` e `menu`. **Jogar de novo** não pode ser
  `de-novo`: esse nome [o molde já atende](../../docs/demos.md#nomes-de-botão-que-o-molde-atende), e a cena abriria outra vez, na grade. `menu` fica com ele.
  O aviso diz os passos; e, se a fase já tinha sido feita, também o melhor: o de antes, se você o bateu.
  Na última fase não há seguinte: o script esconde o botão, e põe o foco em **Escolher a fase**, pelo `comeca` da tela.
  `volta = "menu"`, como no molde: **Esc**, **Start** e **B** vão para o menu, e nunca passam de fase.
- Em `fases`, `placar` e `fim` fica, na caixa de cima, o texto `sem-guardar` do molde. `salvar.guarda` recebe o nome das três.
- `telas/pausa.tela.toml`: a do molde, com **Recomeçar** e **Escolher a fase** a mais, que o script esconde quando não há fase aberta.

Em `idiomas/`, o nome de cada fase é `fases.nome_1` a `fases.nome_20`, em português igual ao do arquivo dela. Os textos do molde que sobram se apagam dos dois: todos os de `nova.`, os de
`jogo.vez_` e `jogo.pontos_`, `fim.ganhou`, `fim.perdeu`, `fim.ganhou_um` e `fim.ganhou_dois`.

As caixas dos lados têm 320 de largura: assim nada cobre a fase, nem numa janela de 640 por 360.

## 7. A tela do jogo

Em `scripts/jogo.lua`. A grade e a fase são a mesma cena: troca-se o que está posto.
`passo` chama `mesa.passo(segundos)` sempre, em todo passo, antes de olhar a fila: é lá que se vê que tudo chegou, e sem isso o que se deu a `mesa.depois` nunca acontece. Na grade, ele devolve
o cartão escolhido.

1. `comeco` recupera a partida e vai direto à fase que ficou no meio, ou à grade.
2. `abre_grade` põe vinte cartões em cinco colunas, a 126 pontos um do outro. Cada um tem 118, e é um lugar de `mesa.lugares`: dedo, mouse, setas e controle já saem prontos. O foco começa na fase
   que ficou no meio, ou na primeira que falta. O cartão tem o número; o da feita é verde, com o certo no canto e o menor número de passos embaixo.
3. `abre_fase` lê a fase e a monta no meio da tela. A casa tem 96 pontos, ou menos, até a fase caber num quadrado de 630: assim sobram os lados, com a janela deitada, e em cima e embaixo, em pé.
   A que tem o arquivo errado não abre: fica-se na grade, com o aviso. Se a partida guardada não se restaura, a mesma fase começa do zero, sem aviso.
4. `anda` aplica a regra, **guarda** e desliza a pessoa e a caixa. Quando chegam, `veste` troca a imagem de cada caixa conforme o lugar dela. No passo que acaba a fase, guarda também o
   melhor e a partida acabada: quem fecha o jogo ali não perde nada, e só a animação e a tela esperam.
5. `pelo_dedo` ouve o dedo, e o mouse apertado, que também é um. Cada gesto vale uma vez. Andou mais de 20 pontos da cena: é um passo, para o lado em que andou mais, e vale já, sem
   esperar soltar. Soltou antes disso: é um toque naquela casa. O jogador manda o arrasto também como seta, até o passo em que o dedo solta: ali as teclas não se ouvem.
6. `vai` empurra, se é a caixa encostada, ou segue o caminho de `regras/path.lua`, um passo por vez. Na própria pessoa, nada faz.
7. `teclas`: a batida, que se lê com `apertou`, vale já. Segurada, o que se vê com `acao`, repete depois de 0,22 s, sem outro intervalo: um passo assim que o anterior chega. O mesmo para desfazer.
8. `pede` põe cada pedido numa fila de três: passo, toque, e também desfazer, pela tecla ou pelo botão. Com três à espera, o quarto se perde. Enquanto há algum, `apressar_movimento` leva ao fim o que anda, e eles vêm em ordem. Cada um que sai da fila acaba com o caminho que se seguia.
   `larga` esquece a fila, o caminho com o anel, a tecla segurada e o gesto do dedo. Chame-a sempre que a tela ou a fase muda: no fim, na pausa, em cada botão dessas telas e ao abrir fase
   ou grade. Sem isso, a pessoa anda sozinha depois. A pausa chega de dois jeitos, e o script atende os dois: a função `pausa()`, que o jogador chama com **Esc** e **Start**, e
   `acionou("pausar")`, do botão. Quem abre a tela é `comum/pausa.lua`.
9. Com a fase acabada, `pula` faz as caixas crescerem de 0,75 ao tamanho delas. Com tudo parado e a fila vazia, `mostra_fim` abre a tela `fim`. Ela prende: não há mais passo, e um pedido
   na fila nunca sairia dela. Por isso os botões dela agem na hora, em `acionou`. Os da pausa esperam na fila, porque pode haver peça andando quando ela fecha.
   Trocar de fase apaga as peças, e só se faz com `mesa.ocupada()` falso. Desfazer enquanto as caixas pulam vale, e então a tela `fim` não vem.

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

O que se guarda, a cada passo, com `salvar.guarda`, de `comum/partida.lua`, é `{jogo = {fase, partida}, acabou, sempre = {melhores}}`: o número da fase e a partida das regras; se ela acabou, e então o menu não oferece **Continuar**; e,
de cada fase, o menor número de passos, com 0 na que ainda não se fez. `comum/menu.lua` mantém `sempre` quando se começa outra partida.

## 8. O som

Do molde ficam `clique`, `vitoria` e `voltar`; `derrota`, `escolher` e `peca` se apagam, com as fichas deles. Os outros vêm de `arte/sons`, com a ficha que têm em `arte/fichas.toml`.

| Som | Quando | Volume |
|---|---|---|
| `passo-1`, `passo-2` | um passo sem caixa; um de cada vez | 0,5 |
| `empurrar` | um passo que empurra, no lugar do de passo | 0,7 |
| `acerto` | a caixa chegou a um lugar, e a fase não acabou | 1 |
| `aviso` | a caixa chegou a um canto, e ficou presa | 1 |
| `erro` | tocou-se onde não se chega, ou a fase não abre | 0,5 |
| `voltar` | desfez | 0,6 |
| `vitoria` | as caixas começam a pular | 1 |
| `clique` | o cartão escolhido, **Recomeçar**, **Jogar de novo**, **Escolher a fase** e **Fase seguinte**; nos botões do molde, quem toca é `comum/` | 1 |

Passo recusado não faz som: a pessoa só vira para aquele lado.

## 9. As provas

`testes/screen.lua` roda o script da tela com um jogador de mentira, e joga as vinte soluções. O último teste dele sorteia teclas, toques, arrastos e botões em qualquer passo, também com as
peças andando, e confere que cada botão fez só o que pede, e que o que se vê é o que se guardou.

O jogador de mentira se faz como ensina [Testar a tela sem janela](../../docs/demos.md#testar-a-tela-sem-janela). Aqui ele precisa também de `crescer`, que avisa como `deslizar`, e de
`comum/pausa.lua`, para os botões da pausa e do fim. Faça o que anda demorar alguns passos, e não um só: é assim que se prova a fila.

`testes/percurso.txt` faz quatro fases com o dedo, o mouse, o teclado e o controle, prende uma caixa e desfaz, passa por todos os botões do fim, **sai** três vezes no meio e volta. As ordens
estão no começo de `ferramentas/demo.py`. Os passos dele são os das soluções, e nada aqui se sorteia. Depois de um botão como **Recomeçar**, saia e volte: **Continuar** só aparece se ele deu certo.

Rode `python3 ferramentas/conferir.py demo demos/empurra-caixas --fotos FOTOS`, olhe as fotos, e de novo com `--tela 480x800` e `--tela 640x360`.

## 10. Os textos da pasta

Escreva o `README.md`, com as partes **As regras**, **Como jogar**, **Testar**, **O que a linguagem precisou** e **Créditos**, e o `COMO-FOI-FEITO.md`, que é este. A conferência recusa a demo sem
eles, sem uma dessas partes, ou com o texto do molde.
