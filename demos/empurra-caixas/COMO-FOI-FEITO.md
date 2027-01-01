# Como foi feito o Empurra-caixas

Passo a passo para refazer do zero, com o Ateliê compilado. As regras e as fases vieram antes da tela, e foram provadas sem ela.

## 1. As regras

Em `regras/rules.lua`, funções que recebem a fase e a partida e devolvem outra partida: `new_game`, `move`, `undo`, `steps`, `pushes`, `is_solved`, `stuck` e `restore`. A partida
guarda os passos num texto, uma letra por passo, maiúscula quando empurrou: desfazer e contar saem dele. `move` devolve também o movimento, com a caixa que andou.

## 2. As fases

Cada uma é um texto em `fases/`, com a licença, o nome e o desenho. `regras/reader.lua` o lê, e recusa com a linha e o motivo; `regras/levels.lua` abre a de número pedido. O formato e
o jeito de fazer uma nova estão no [README](README.md#o-formato-da-fase). `testes/levels.lua` prova a solução de cada uma.

## 3. O caminho até o toque

Em `regras/path.lua`, uma busca em largura a partir da pessoa, que não passa por parede nem por caixa, e devolve a lista de direções. O teste é `testes/path.lua`. Rode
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

- `telas/fases.tela.toml`: ao lado da grade, o título, quantas estão feitas e **Pausa**.
- `telas/placar.tela.toml`: o número e o nome da fase, os passos e o melhor; **Desfazer**, **Recomeçar** e **Pausa**; e, no outro canto, uma `grade` de duas linhas por três colunas com os
  quatro botões de direção, nas casas 2, 4, 5 e 6.
- `telas/fim.tela.toml`: **Fase seguinte**, **Jogar de novo**, **Escolher a fase** e **Ir para o menu**, com o aviso em cima e os botões embaixo, para não tapar o armazém em pé.
  `volta = "menu"`, como no molde: **Esc** e **Start** nunca passam de fase.
- `telas/pausa.tela.toml`: a do molde, com **Recomeçar** e **Escolher a fase** a mais, que o script esconde quando não há fase aberta.

Em `idiomas/`, o nome de cada fase é `fases.nome_1` a `fases.nome_20`.

As caixas dos lados têm 320 de largura: assim nada cobre a fase, nem numa janela de 640 por 360.

## 7. A tela do jogo

Em `scripts/jogo.lua`. A grade e a fase são a mesma cena: troca-se o que está posto.

1. `comeco` recupera a partida e vai direto à fase que ficou no meio, ou à grade.
2. `abre_grade` põe vinte cartões em cinco colunas, a 126 pontos um do outro. Cada um é um lugar de `mesa.lugares`: dedo, mouse, setas e controle já saem prontos. O foco começa na primeira
   que falta.
3. `abre_fase` lê a fase e a monta no meio da tela. A casa tem 96 pontos, ou menos, até a fase caber num quadrado de 630: assim sobram os lados, com a janela deitada, e em cima e embaixo, em pé.
4. `anda` aplica a regra, **guarda** e desliza a pessoa e a caixa. Quando chegam, `veste` troca a imagem de cada caixa conforme o lugar dela.
5. `tocada` diz a casa em que o dedo encostou e soltou sem arrastar. `vai` empurra, se é a caixa encostada, ou segue o caminho de `regras/path.lua`, um passo por vez.
6. `teclas`: a batida vale já, e apressa o que ainda anda; segurada, repete depois de 0,22 segundo. O mesmo para desfazer.
7. `acaba` guarda o melhor em `sempre.melhores`, faz as caixas pularem e, quando param, abre a tela `fim`.

## 8. O som

Do molde ficam `clique`, `vitoria` e `voltar`, e os outros se apagam; de `arte/sons` vêm `passo-1`, `passo-2`, `empurrar`, `acerto`, para a caixa no lugar, `aviso`, para a presa, e `erro`, para o lugar
aonde não se chega.

## 9. As provas

`testes/screen.lua` roda o script da tela com um jogador de mentira, e joga as vinte soluções. `testes/percurso.txt` faz quatro fases com o dedo, o mouse, o teclado e o controle, prende uma
caixa e desfaz, **sai** no meio e volta. Rode `python3 ferramentas/conferir.py demo demos/empurra-caixas --fotos FOTOS`, olhe as fotos, e de novo com `--tela 480x800`.
