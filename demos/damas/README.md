# Damas

Damas brasileiras, do menu ao fim: contra a máquina, em três níveis, ou contra outra pessoa no mesmo aparelho, com desfazer, placar, partida guardada e dois
idiomas. Quem tenta um lance que não vale fica sabendo na hora se é a captura obrigatória ou a lei da maioria.

![A dama no meio de uma tomada, com as duas paradas possíveis marcadas](../../docs/imagens/damas.jpg)

## As regras

Tabuleiro de 64 casas, só as escuras, com a casa escura do canto à esquerda de quem joga. Doze pedras de cada lado; as brancas saem.

A fonte é o regulamento de damas-64 da federação mundial, a FMJD:
[Official Rules of the game in draughts-64](https://www.fmjd.org/downloads/64cb/Official_Rules_of_the_game_in_64_classic_draughts.pdf), com o
artigo 5, da versão brasileira, lido em 1/1/2027. O código cita o artigo de cada regra, e cada uma tem o seu teste em
[testes/regras.lua](testes/regras.lua).

| Regra | Artigo |
|---|---|
| a pedra anda uma casa em diagonal, só para a frente | 3.5 |
| a dama anda quantas casas livres quiser, para a frente e para trás | 3.8 |
| tomar é obrigatório, e a pedra toma também para trás | 4.1 e 4.2 |
| a dama toma de longe e para onde quiser depois da peça tomada | 4.3 |
| a tomada segue enquanto houver o que tomar | 4.5 e 4.6 |
| a mesma peça não se pula duas vezes, e as tomadas só saem do tabuleiro no fim | 4.8 e 4.11 |
| **lei da maioria:** vale o lance que toma mais peças, e dama e pedra contam igual | 5.1 |
| a pedra que **para** na última fileira vira dama; a que só passa por ela, tomando, continua pedra | 3.6, 5.2 e 5.3 |
| quem fica sem peças, ou sem lance, perde | 7.1 |

A partida empata quando:

| Caso | Artigo |
|---|---|
| a mesma posição, com a mesma vez, aparece pela terceira vez | 8.2 |
| três damas ou mais contra uma dama sozinha, 15 lances de cada lado | 8.3 |
| 15 lances de cada lado só de damas, sem tomada | 8.4 |
| os dois têm dama, ninguém toma nem faz dama nova: 30 lances de cada lado com 4 ou 5 peças, 60 com 6 ou 7 | 8.5 |
| três damas, duas e uma pedra, ou uma e duas pedras, contra uma dama sozinha na diagonal grande, 5 lances de cada lado | 8.6 |
| duas damas, dama e pedra, ou uma dama, contra uma dama sozinha, 5 lances de cada lado | 8.7 |

O regulamento deixa dúvida em quatro pontos, e escolhemos assim:

- **A conta é de lances dos dois lados**, e o empate vem sozinho quando ela acaba. Ele fala no 15º e no 5º lance; não pede que ninguém reclame.
  Depois do fim, `play` recusa qualquer lance, com o motivo.
- **Quem ganha no último lance da conta ganha.** A ressalva "se não há posição ganha", dos artigos 8.6 e 8.7, pede um juiz, e ficou de fora.
- **As contas de final** (8.3, 8.6 e 8.7) começam no lance que deixou aquelas peças. Fazer dama sem mudar de caso não as recomeça. A da diagonal
  grande para quando a dama sozinha sai dela, e recomeça se ela volta.
- **Empate combinado e desistência** (7.1.1 e 7.2.1) ficaram de fora: quem desiste sai para o menu e começa outra.

Dois artigos ficaram de fora: o 8.1, empate quando nenhum dos dois consegue ganhar, que pede um juiz; e o 8.8, que dá o empate sem jogar certos
finais quando o relógio não acrescenta segundos por lance, porque a demo não tem relógio.

Textos em português, como o da [Wikipédia](https://pt.wikipedia.org/wiki/Damas), falam em 20 lances só de damas, e não em 15. Não achamos o texto
da confederação brasileira para tirar a dúvida, e seguimos o da FMJD inteiro, em vez de misturar os dois. Quem preferir o outro muda
`KINGS_ONLY` em `regras/rules.lua`.

## Como jogar

```
build/jogador/jogador demos/damas
```

| Para | Toque ou mouse | Teclado | Controle |
|---|---|---|---|
| escolher a peça, e depois a casa | nela, ou arrastando a peça até a casa | setas, e **espaço** ou **Enter** | direcional, e **A** |
| soltar a peça escolhida | nela de novo | **Backspace** | **B** |
| desfazer | no botão | **Backspace** | **B** |
| pausar, virar o tabuleiro, opções | no botão | **Esc** | **Start** |

- As peças com a beira verde são as que podem jogar. A escolhida fica com a beira amarela, e cada bolinha é uma casa para onde ela vai.
- **Tomada em série:** a peça anda parada por parada, e a tomada se apaga, mas só sai da mesa no fim, como na regra. Enquanto há um caminho só, ela segue sozinha; se
  há mais de um, para e espera a escolha. Até o fim do lance, **Backspace** volta tudo.
- **Lance que não vale:** o recado diz por quê: tomar é obrigatório; há um lance que toma mais, e quantas; a peça está trancada, ou não chega lá.
- Tocar direto na última casa de uma tomada também vale, se só há um caminho até ela; se há mais de um, o recado pede a próxima parada.
- Quem começa joga de brancas. Se não é você, o tabuleiro já vem virado, com as suas peças embaixo. Em **De novo**, quem começa se alterna.
- Contra a máquina, desfazer tira o lance dela e o seu; enquanto ela pensa, só o seu. O lance com que ela abre a partida não se desfaz, nem a partida que acabou. Com uma
  peça escolhida, ou no dedo, desfazer só a solta.
- **B** e **Start** dentro de uma tela: na pausa, voltam ao jogo; no fim, vão ao menu. Nenhum dos dois desfaz lance ali.
- Tocar na mesa enquanto uma peça anda a faz chegar logo, e só isso: esse toque não escolhe nada.
- A partida é guardada a cada lance: saia quando quiser, e volte em **Continuar**.

## Como está feito

| Arquivo | O que oferece |
|---|---|
| [regras/rules.lua](regras/rules.lua) | os lances, jogar, desfazer, como acabou, gravar e abrir |
| [regras/machine.lua](regras/machine.lua) | a máquina |
| [regras/caminhos.lua](regras/caminhos.lua) | por onde passa uma tomada, parada por parada, e por que um lance não vale: é o que a tela mostra |
| [scripts/jogo.lua](scripts/jogo.lua) | a tela: escolhe, anima, explica, chama a máquina ao lado, guarda e diz como acabou |
| [scripts/tabuleiro.lua](scripts/tabuleiro.lua) | o tabuleiro de oito por oito: peças que andam, marcas, virar e arrastar. Igual no [xadrez](../xadrez/README.md) |
| [arte/pintar.py](arte/pintar.py), [arte/tabuleiro.py](arte/tabuleiro.py) | as pedras, as damas, o tabuleiro e as marcas, pintados por programa. O segundo é igual no xadrez |
| `comum/` | o menu, a pausa, a partida nova, a mesa e o pincel, iguais em todas as demos |

## As regras no seu script

O lance se escreve com a casa de onde a peça sai e a de onde ela para: `c3-d4`. A tomada leva todas as paradas: `c3:e5:g7`. Uma posição se
escreve `W:Wa1,Kc3:Bb6`: a vez, as brancas e as pretas, com K na dama.

```lua
local game = draughts.new(nil, machine_seed)                -- um inteiro sorteado fora; ou draughts.new("W:WKa1:Bd4", machine_seed)
local list = draughts.moves(game)                           -- {from = 9, to = 13}, e mais `taken` e `path` numa tomada
draughts.play(game, list[1])
draughts.undo(game)
local winner, why = draughts.outcome(game)                  -- nada, se a partida continua
local saved = draughts.record(game)                         -- lista de textos, com a semente; false e o motivo, se a partida é comprida demais
local read = draughts.replaying(saved)                      -- joga tudo de novo, aos poucos
local again, wrong = read(draughts.SLICE)                   -- a cada passo do jogo: nil enquanto falta; no fim, a partida, ou false e o motivo

local machine = load_machine(draughts)                      -- a função que regras/machine.lua devolve
local move, after = machine.choose(game, machine.LEVELS[2], game.machine_seed)
game.machine_seed = after                                   -- guarde a semente seguinte, e depois draughts.play(game, move)
```

**A semente.** As regras não sorteiam nada. A máquina sorteia entre lances que valem o mesmo, e só por `draughts.draw(seed, n)`, que devolve um
inteiro de 1 a `n` e a semente seguinte. A semente fica na partida, em `game.machine_seed`, e vai na lista de `record`. Por isso a partida
gravada no meio e aberta depois segue igual até o fim, desde que se guarde a que `choose` devolve. Ela tem 52 bits, porque o Ateliê grava
número como `double`. Entre duas pessoas, não precisa dela.

**Partida comprida.** A regra deixa uma partida durar milhares de lances. Aqui ela tem no máximo 1.000 meios-lances, em `draughts.LONGEST`: daí em
diante `play`, `record` e `replaying` recusam, com o motivo, e `outcome` responde empate, `too_long`, se ninguém venceu no último lance. Abrir uma desse tamanho gasta 2 milhões de
instruções, o dobro do teto de um script, e por isso vai de 100 em 100 meios-lances: a fatia mais cara gastou 210 mil. Gravar cabe numa chamada, com
17 mil. `draughts.replay(saved)` faz tudo de uma vez, e serve fora do script ou para partida curta: trezentos meios-lances gastam 592 mil.

A partida é uma tabela só de números, sim ou não, textos e outras tabelas assim. Dois caminhos de tomada que saem da mesma casa, param na mesma e
tomam as mesmas peças são um lance só, e `path` traz um deles: a tela compara a origem, o destino e as peças tomadas, em qualquer ordem.

## A máquina

Ela olha os lances à frente até gastar as contas que recebe; uma conta é listar os lances de uma posição. Não usa relógio, e por isso joga igual
num aparelho lento.

| Nível | Contas por lance | Cem partidas contra o nível de baixo, trocando de lado |
|---|---|---|
| 1 | 40 | |
| 2 | 400 | 84,5 pontos: 78 vitórias, 13 empates e 9 derrotas |
| 3 | 4.000 | 87,5 pontos: 79 vitórias, 17 empates e 4 derrotas |

Vitória vale um ponto e empate, meio. O mínimo é 60. Gravada no meio, aberta e jogada até o fim, a partida acabou igual à de quem não parou nas
96 vezes, nos três níveis: uma parte gravada no meio da conta, outra depois de um lance, e outra na lista de `record`.

Um lance do nível forte não cabe no teto de um milhão de instruções que um script tem por chamada. `machine.thinking(game, contas, semente)` pensa
aos poucos: devolve uma função que se chama a cada passo do jogo, com quantas contas fazer, e dá o mesmo lance e a mesma semente seguinte.
Gravada no meio da conta, a partida ainda tem a semente de antes: quem a abre pensa de novo, e chega ao mesmo lance.

Use `machine.SLICE`, de 400 contas por passo. O passo mais caro, com a conta, a jogada, o fim da partida e os lances do outro na mesma chamada,
gastou 601 mil instruções em doze partidas inteiras do nível 3, medidas fora dos testes, e 626 mil num tabuleiro com doze damas de cada lado,
que não acontece num jogo. O teste para em 800 mil, para sobrar o que a tela gasta. As regras não têm uma visão à parte: nas damas não há nada
escondido.

A máquina não sabe das contas de empate: ganhando, ela pode deixar os lances acabarem.

## Testar

```
build/nucleo/testar demos/damas                   # as regras, as contagens, gravar e abrir, em meio minuto
build/nucleo/testar demos/damas --longos          # as partidas entre os níveis, em um minuto e meio
python3 ferramentas/conferir.py demo demos/damas  # tudo: também o percurso do menu ao fim, nos dois idiomas, e o pacote exportado
```

[testes/caixas.lua](testes/caixas.lua) confere que o placar e a tela do fim cabem ao lado do tabuleiro em 640 por 360, e em cima e embaixo dele em 480 por 800, com o texto mais
comprido de cada linha, nas duas línguas.

Os das regras rodam [no mesmo script do jogo](../../docs/testar-o-jogo.md), com os tetos dele, sem placa de vídeo nem janela. O `ctest` roda os
primeiros; os demorados são à mão, depois de mexer aqui. Entre os níveis são 40 partidas de cada vez; as cem levam dois minutos e meio: ponha
`GAMES = 100` em [testes/longos/maquina.lua](testes/longos/maquina.lua), e rode assim ao mexer na máquina.

O percurso joga com o dedo, tocando e arrastando, o mouse, o teclado e o controle; tenta um lance que a lei da maioria não deixa, sai no meio e volta.

**A tela**, sem placa de vídeo: em [testes/tela.lua](testes/tela.lua), um motor de mentira chama o script do jogo. Testes com nome conferem
desfazer, virar, apressar, a volta inteira e os recados. E há sessenta partidas ao acaso, de posições sorteadas com damas e tomadas em série: o dedo encosta, anda e solta aos poucos,
e no meio se desfaz, pausa e vira, desde antes de a máquina abrir. De tempos em tempos tudo para, e as peças da tela têm de ser as da partida, e ela ainda andar. O sorteio não lê os
recados: o motivo de um lance recusado só os testes com nome conferem.

**As voltas da tomada**, que a tela mostra, são tantas quantas o segundo gerador acha, em 400 posições sorteadas.

**Contar sequências de lances.** Da posição inicial, sem repetir a tomada que tem dois caminhos:

| Profundidade | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| Sequências | 7 | 49 | 302 | 1.469 | 7.473 | 37.628 | 187.302 | 907.830 |

Os números são publicados: estão nos testes do [ludi-dctl](https://github.com/rhalbersma/ludi-dctl/blob/e0e4c282b489669ed4571d90c6ffd818aaca4477/test/src/perft/initial/board_08x08.cpp), de
Rein Halbersma, que os tirou de uma conversa entre autores de programas no fórum shashki.com. O
[polish-draughts-java](https://github.com/czlonkowski/polish-draughts-java#readme), que é outro programa, chega aos mesmos.

Até essa profundidade quase não há dama. Por isso um segundo gerador, lento e sem nada do primeiro, confere lance por lance as posições de 400
partidas sorteadas, metade delas com damas espalhadas desde o começo. Ele também chega à outra contagem publicada, a que conta cada caminho de
tomada: 907.836 na profundidade 8.

## O que a linguagem precisou

Foi fácil:

- **Tabela para tudo.** Partida, lance e tabuleiro são a mesma coisa, e gravar é só percorrer.
- **Operações de bits**, para saber se dois caminhos tomam as mesmas peças.
- **Função que para e continua**, a corrotina: a máquina pensa aos poucos sem mudar a conta dela.
- **Devolver dois valores**: quem ganhou e por quê, ou o lance e a semente seguinte.

Faltou:

- **Um sorteio com a semente à vista.** O `math.random` a esconde, e a partida gravada precisa dela.
- **Sair de dois laços de uma vez e pular uma volta** pedem `goto`; aqui deu para escapar.
- **Tipo conferido.** Errar o nome de um campo dá `nil`, e o erro só aparece longe dali, ou não aparece.
- **Lista que não muda.** `moves` e `outcome` mexem no tabuleiro e o devolvem como estava; nada na linguagem garante isso.

Ficou feio:

- **Lista que começa em 1.** Achar a fileira e a coluna de uma casa vira `(at - 1) // 4`.
- **O lado como 1 e -1**, para a conta ser rápida. Uma enumeração diria melhor, e cobraria os dois casos.
- **Fazer e desfazer o lance no mesmo tabuleiro**, porque copiar 32 casas a cada conta custa caro.
- **A função que pensa ao lado** tem de ser global, e se chama pelo nome, entre aspas.
- **Dois nomes para a mesma casa.** A regra usa números de 1 a 32, e a tela, "c3": a conversão aparece em toda parte.

## Exportar

```
python3 ferramentas/exportar.py build/jogador/jogador demos/damas
```

Sai um pacote que abre em outra máquina, sem instalar nada: [como exportar](../../docs/exportar.md).

## Créditos

Código do Ateliê, com licença MIT. A arte sai de [arte/pintar.py](arte/pintar.py), e os sons são os do Ateliê, todos em CC0. Cada arquivo tem a sua ficha em
[fichas.toml](fichas.toml).
