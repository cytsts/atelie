# Empurra-caixas

Empurre cada caixa até um lugar marcado. É uma das [onze demos](../../docs/demos.md), e prova fase escrita em arquivo de texto.

![A fase 20 no começo, com os botões de direção](../../docs/imagens/empurra-caixas.jpg)

## As regras

- A pessoa anda uma casa por vez, para os quatro lados. Parede não deixa passar.
- Andar contra uma caixa a empurra uma casa. Só uma por vez, e só se a casa de trás dela está livre. Caixa não se puxa.
- A fase acaba quando todas as caixas estão nos lugares. Qualquer caixa serve em qualquer lugar.

O que nós decidimos:

- **Desfazer vai até o começo**, um passo por vez, e vale também depois do fim, no botão da tela que aparece ali. O recorde daquela vez fica. Recomeçar não se desfaz.
- **Contam os passos e os empurrões.** Empurrar é também um passo, e passo que não pode não conta.
- **O aviso de caixa presa** é só para a que parou num canto fora do lugar: dali ela não sai mais. Ele não impede de jogar. Caixas também se
  prendem de outros jeitos, como duas lado a lado na parede, e disso o jogo não avisa.
- Uma partida tem no máximo 5.000 passos. A fase mais comprida sai em 173.

## Como jogar

```
build/jogador/jogador demos/empurra-caixas
```

Escolha qualquer uma das vinte fases. O cartão verde é o da que você já fez, com o seu menor número de passos.

| Para | Toque ou mouse | Teclado | Controle |
|---|---|---|---|
| andar e empurrar | nos botões de direção, ou arrastar para o lado: cada arrasto é um passo | setas, ou **W** **A** **S** **D** | direcional, ou a alavanca |
| ir até um lugar | no chão, se o caminho está livre | | |
| empurrar a caixa encostada | nela | contra ela | contra ela |
| desfazer | no botão | **Backspace**; segurado, volta até o começo | **B**, também segurado |
| recomeçar, ou escolher outra fase | no botão, ou na pausa | na pausa | na pausa |
| pausar | no botão | **Esc** | **Start** |

Na tela do fim, tudo se faz pelos botões dela, também desfazer. Ali, **Esc**, **Start** e **B** levam ao menu.

A caixa muda de cara: madeira, fora do lugar; verde, com um certo, no lugar; cinza, com um xis, presa num canto. Cada passo é guardado: saia quando quiser, e volte em
**Continuar**. O que acaba a fase também, com o recorde, antes de as caixas pararem. Os recordes ficam, também se você começar outra fase.

## Como está feito

| Arquivo | O que oferece |
|---|---|
| [regras/rules.lua](regras/rules.lua) | `new_game`, `move`, `undo`, `steps`, `pushes`, `is_solved`, `stuck`, `restore`, e `distance`, de uma casa à do lado |
| [regras/reader.lua](regras/reader.lua) | `read`: do texto à fase, ou o motivo de ela não servir |
| [regras/levels.lua](regras/levels.lua) | `COUNT` e `open(número)` |
| [regras/path.lua](regras/path.lua) | o caminho mais curto até uma casa, sem empurrar: é o que faz o toque no chão |
| [scripts/jogo.lua](scripts/jogo.lua) | a tela: a grade das fases, a fase, o toque, as teclas, e o que se guarda |
| [arte/pintar.py](arte/pintar.py) | o armazém, as caixas, a pessoa, os cartões e os algarismos, pintados por programa |
| `telas/`, `idiomas/` | os botões e os textos, com o nome de cada fase |
| `comum/` | o menu, a pausa, a mesa e o pincel, iguais em todas as demos |
| `fases/01.txt` a `fases/20.txt` | as fases, em texto |

```lua
local level = levels.open(1)                                 -- ou nil e o motivo, com o arquivo e a linha
local game = rules.new_game(level)                           -- recomeçar é isto de novo
local after, motion = rules.move(level, game, "right")       -- ou "left", "up", "down"; recusado, nil e o motivo
local before, back = rules.undo(level, after)                -- sem passo, nil e o motivo
rules.stuck(level, after)                                    -- o número de cada caixa presa num canto

guardar({fase = 1, partida = after})
local saved = recuperar()                                    -- nil se não há partida guardada
local level, why = levels.open(saved and saved.fase)         -- fase que não existe: nil e o motivo
local game
if level then game, why = rules.restore(level, saved.partida) end  -- estragada, ou a fase mudou: nil e o motivo
if not game then level = levels.open(1); game = rules.new_game(level) end  -- `why` diz por que recomeçou
```

Para desenhar a fase, `level` tem `width`, `height` e listas de sim ou não, uma resposta por casa: `walls`, parede; `inside`, chão de dentro; `goals`,
lugar. Casa que não é parede nem chão de dentro é o lado de fora.

Toda função devolve outra partida, e a que recebeu continua como era. A partida é só isto:

| Campo | O que é |
|---|---|
| `moves` | os passos, uma letra cada: `l`, `r`, `u`, `d`, esquerda, direita, cima e baixo; maiúscula, se empurrou |
| `player`, `boxes` | a casa da pessoa e a de cada caixa, contadas da esquerda para a direita e de cima para baixo, a partir de 1 |
| `drawing` | o desenho da fase, para saber se ela mudou depois |

`restore` refaz os passos todos e confere se levam àquelas casas. Para a tela animar, `motion` tem `from` e `to`, da pessoa; `box`, com `index`,
`from`, `to` e `stuck`, se uma caixa andou; e `solved`, no passo que acaba a fase. O de `undo` não traz `box.stuck`: depois de desfazer,
pergunte a `rules.stuck`.

## O formato da fase

```
; SPDX-License-Identifier: MIT
nome: O primeiro empurrão
#######
#@ $ .#
#######
```

É texto puro, que o jogo abre com [`ler_texto`](../../docs/scripts.md#vários-arquivos). Antes do desenho, linha que começa com `;` é recado, e a
primeira diz a licença. Depois vem o nome. O desenho usa os sinais comuns do gênero:

| Sinal | O que é | Sinal | O que é |
|---|---|---|---|
| `#` | parede | `@` | a pessoa |
| `$` | caixa | `+` | a pessoa num lugar |
| `.` | lugar | `*` | caixa num lugar |
| espaço | chão, ou o lado de fora | | |

A fase errada é recusada, e o motivo diz o arquivo e a linha dele:

```
fases/21.txt, linha 6: a fase está aberta: andando, a pessoa sai do desenho por aqui
```

É recusada a fase sem nome, sem desenho, sem pessoa ou com duas, sem caixa, com caixas e lugares em número diferente, aberta para fora, já
resolvida, com caixa ou lugar aonde a pessoa não chega, com outro sinal, com linha vazia no meio, ou com mais de 32 casas de lado.

Cada linha tem até 200 letras, contados os recados e os espaços do fim, e o arquivo, até 8.192. "Letras" aí são bytes: a com acento conta por duas. O fim de
linha do Windows e a marca invisível que alguns editores põem no começo do arquivo, o BOM, são aceitos.

## Fazer uma fase nova

1. Copie `fases/20.txt` para `fases/21.txt`, mude o nome e desenhe. Comece pelas paredes e pelos lugares, com o lado de fora todo fechado.
2. Ponha as caixas pensando de trás para a frente: uma caixa no lugar só pode ter vindo de uma casa com chão livre atrás, para a pessoa caber.
3. Em `regras/levels.lua`, aumente `COUNT` para 21. Em `idiomas/`, ponha `fases.nome_21` nos dois arquivos: em português, igual ao nome do arquivo da fase. A
   grade ganha outra linha de cartões; com mais de 25 fases, diminua `CARTAO` em `scripts/jogo.lua`.
4. Rode os [testes](#testar). Eles caem de propósito, e dizem a solução mais curta, ou que não há nenhuma:

   ```
   fase 21, A minha: falta a solução em testes/apoio/solutions.lua. A mais curta tem 31 passos: rrUUl...
   ```


   No jogo, a fase com o arquivo errado não abre: a grade avisa, e o motivo sai no terminal.
5. Jogue essa solução na cabeça. Curta demais, ou sem nenhuma escolha? Mude uma parede ou um lugar e volte ao passo 4.
6. Ponha a solução em [testes/apoio/solutions.lua](testes/apoio/solutions.lua), em três campos: `moves`, a solução; `floor`, quantos
   passos ela tem; e `pushes`, quantos empurrões, que são as maiúsculas dela. Rode de novo. As fases ficam em ordem de
   passos: se a sua pede menos que a 20, mude os números dos arquivos.

Quem procura a solução, [testes/apoio/solver.lua](testes/apoio/solver.lua), olha todas as situações. Aguenta até 58 casas de chão, e com mais de cinco
caixas num salão aberto pode passar da memória que o teste tem.

## As vinte fases

| Fase | Caixas | Passos | Empurrões | Fase | Caixas | Passos | Empurrões |
|---|---|---|---|---|---|---|---|
| 1. O primeiro empurrão | 1 | 3 | 2 | 11. O gancho | 3 | 62 | 23 |
| 2. A esquina | 1 | 7 | 4 | 12. O funil | 3 | 75 | 19 |
| 3. A volta por trás | 1 | 9 | 3 | 13. O ferrolho | 4 | 83 | 25 |
| 4. A porta | 2 | 12 | 6 | 14. A cauda | 3 | 85 | 25 |
| 5. Um de cada lado | 2 | 16 | 4 | 15. A prateleira | 4 | 93 | 35 |
| 6. O cotovelo | 2 | 17 | 7 | 16. Os dois pilares | 3 | 103 | 27 |
| 7. A garrafa | 2 | 36 | 14 | 17. O armazém | 5 | 114 | 40 |
| 8. Duas salas | 2 | 38 | 11 | 18. A estante | 5 | 140 | 44 |
| 9. A gangorra | 2 | 43 | 16 | 19. O quintal | 4 | 144 | 40 |
| 10. A chaminé | 2 | 58 | 17 | 20. O moinho | 4 | 173 | 39 |

Os passos são os da solução mais curta, e provados: com um passo a menos, o teste percorre tudo o que ainda poderia chegar ao
fim, e nada chega. Os empurrões são os dessa solução. Pode haver outra com menos empurrões e mais passos.

## Testar

```
build/nucleo/testar demos/empurra-caixas                     # todos, em poucos segundos
python3 ferramentas/conferir.py demo demos/empurra-caixas    # tudo: também o percurso do menu ao fim, nos dois idiomas, e o pacote exportado
```

Os primeiros rodam [no mesmo script do jogo](../../docs/testar-o-jogo.md), com os tetos dele, sem placa de vídeo nem janela. O `ctest` os roda.

[testes/screen.lua](testes/screen.lua) joga com a tela de verdade e um jogador de mentira: a solução das vinte fases passo a passo, com todas as peças dentro da tela, entradas ao acaso em qualquer passo,
o toque, o arrasto, o desfazer até o começo, o recorde, e cada botão da tela do fim.

## O que a linguagem precisou

**Foi fácil**

- A história da partida num texto só, uma letra por passo: guardar, contar e desfazer saem dele.
- O inteiro de 64 bits, que guarda uma situação inteira: que casas têm caixa e onde está a pessoa.
- A fase em texto puro, que se escreve como se vê: `ler_texto` a abre, e os padrões do Lua separam as linhas.
- Função guardada numa variável: o passo pedido cedo demais espera a vez.
- Corrotina, para dividir a procura da solução em pedaços que cabem no teto de instruções.

**Faltou**

- Saber que arquivos há numa pasta: o número de fases é escrito à mão em `regras/levels.lua`.
- Valor que não muda. Só os testes garantem que as regras não mexem na partida que receberam.
- Comparar e copiar tabelas: escritos à mão.
- Fila: `table.remove(caminho, 1)` tira o primeiro passo e empurra todos os outros.

**Ficou feio**

- Contar casas a partir de 1: a linha da casa `c` é `(c - 1) // largura + 1`.
- Os quatro lados aparecem como nome, como letra e como distância, e a tradução é feita à mão.

## Origem das fases

As vinte fases foram feitas para esta demo, e têm a licença MIT do projeto. As cinco primeiras foram desenhadas à mão. Nas outras, desenhamos uma
sala, e um programa foi mudando paredes e lugares e procurando, de trás para a frente, o começo que pede mais trocas de caixa e de direção. Ele não
ficou aqui. Nós escolhemos entre o que ele achou, demos nome e pusemos em ordem.

Nenhuma foi tirada nem adaptada de outro jogo ou coleção. Também não as comparamos com as que existem: fase tão pequena pode ter uma parecida por
aí, sem que a gente saiba.

## Créditos

O gênero nasceu com um jogo japonês dos anos 80, cujo nome é marca registrada; daí o nome desta demo. Os sinais do desenho são os que os
programas do gênero usam. Código do Ateliê, com licença MIT. A arte sai de [arte/pintar.py](arte/pintar.py), e os sons são os do Ateliê, todos em CC0. Cada
arquivo tem a sua ficha em [fichas.toml](fichas.toml).
