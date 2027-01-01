# Como foram feitas as damas

Passo a passo para refazer do zero, com o Ateliê compilado. A ordem importa: as regras vêm antes da tela, e são provadas sem ela.

Leia antes, no [README](README.md): **As regras**, que diz cada uma, com o artigo, e o que foi preciso interpretar; **Como jogar**; **As regras no seu script**, com as funções; e
**A máquina**. O que vale para toda demo está em [docs/demos.md](../../docs/demos.md): o molde, os nomes de botão que ele já atende, como se faz o motor de mentira dos testes e
como se vê o percurso noutro tamanho de tela.

## 1. As regras e a máquina, antes de criar a pasta

Escreva primeiro `demos/damas/regras/` e os testes dela: `novo.py`, rodado depois, vê que há regras e não põe as do molde, que são as dos palitos.

- `regras/rules.lua` devolve a tabela `draughts`. O tabuleiro é uma lista de 32 números, só com as casas escuras: a1 é a 1, c1 a 2, b2 a 5 e h8 a 32. Casa vazia é 0; 1 e 2 são
  pedra e dama brancas; -1 e -2, as pretas. O lado também é 1 ou -1.
- `regras/machine.lua` devolve uma **função**, que recebe `draughts` e devolve a tabela `machine`.

O que outros arquivos chamam:

| Função | O que dá |
|---|---|
| `draughts.new(posicao, semente)` | a partida, `{board, turn, log, start, machine_seed}` e as contas de empate; sem posição, a do começo. Errada, `nil` e o motivo |
| `draughts.moves(jogo)` | a lista dos lances que valem, com `most`, quantas peças se tomam. Cada um é `{from, to}` e, na tomada, também `taken`, as casas tomadas, e `path`, as paradas |
| `draughts.play(jogo, lance)` | verdadeiro, ou falso e o motivo. Depois do fim recusa tudo |
| `draughts.undo(jogo)` | volta um lance. `jogo.log[i]` é `{move, out}`; `out` são as peças tomadas, na ordem de `move.taken` |
| `draughts.outcome(jogo)` | nada, se continua; senão o lado que ganhou, ou 0 no empate, e o motivo |
| `draughts.text(lance)` | `c3-d4`, e na tomada `c3:e5:g7` |
| `draughts.record(jogo)` | o que se guarda, só textos: a posição do começo, a semente, e cada lance |
| `draughts.replaying(lista)` | uma função que refaz a partida aos poucos: recebe quantos lances, e devolve nada enquanto falta; no fim a partida, ou falso e o motivo |
| `draughts.draw(semente, n)` | um inteiro de 1 a `n`, e a semente seguinte |
| `draughts.generate(board, lado)`, `make(board, lance)`, `unmake(board, lance, peca, out)` | o mesmo, só no tabuleiro: é o que a máquina usa. `make` devolve a peça que andou e as tomadas |
| `machine.choose({board, turn}, contas, semente)` | o lance e a semente seguinte, de uma vez |
| `machine.thinking(jogo, contas, semente)` | o mesmo, aos poucos, como `replaying` |

`draughts.SLICE` é 100, `draughts.LONGEST`, 1.000 meios-lances, `machine.LEVELS`, `{40, 400, 4000}`, e `machine.SLICE`, 400. Os motivos de `outcome` são `no_pieces`, `no_moves`,
`repetition`, `three_kings`, `kings_only`, `balance`, `long_diagonal`, `few_pieces` e `too_long`. O nome é metade de uma chave de texto: não o mude.

**Como a máquina escolhe.** Embaralha os lances pela semente, e olha um lance à frente, depois dois, e assim por diante, com corte alfa-beta, até gastar as contas: uma conta é
listar os lances de uma posição. No meio de uma troca não para. Entre uma profundidade e outra, o melhor lance passa para a frente; quando as contas acabam, vale ele. A pedra
vale 100, mais 2 por fileira andada, ou mais 8 enquanto não sai da primeira; a dama, 300. Não usa relógio.

**Os testes das regras**, em `testes/`: `regras.lua`, um por artigo, com a posição escrita em texto e os lances esperados; `contagem.lua`, as sequências até a profundidade 8 e
quatrocentas partidas sorteadas, conferidas com um segundo gerador, lento e sem nada do primeiro, em `testes/apoio/conferidor.lua`; `gravar.lua`, que grava no meio, abre e chega
ao mesmo fim; e `teto.lua`, que mede as instruções e recusa passo de mais de 800 mil. Os demorados vão em `testes/longos/maquina.lua` e só rodam com `--longos`: 40 partidas de
cada nível contra o de baixo, trocando de lado, com a semente igual ao número da partida. Os números do README são com `GAMES = 100`.

## 2. O que a tela precisa a mais

Em `regras/caminhos.lua`, contas que a regra não faz, porque só a tela quer saber:

- `ways.name(10)` é `"c3"`, e `ways.number("c3")` é 10. Casa clara dá `nil`.
- `ways.all(board, lance)`: todas as voltas de uma tomada, cada uma a lista das paradas; sem tomada, uma volta só, com o destino. A regra junta as que dão no mesmo, e a pessoa
  pode querer ir pelo outro lado.
- `ways.between(board, de, para)`: as casas com peça entre duas da mesma diagonal, e a distância; `nil`, se não estão na mesma. É por elas que a tomada se apaga.
- `ways.why(board, lado, lances, de, para)`: por que um lance não vale, e quantas peças toma o lance que vale. Sem `para`, por que a peça não joga. `must` é a captura
  obrigatória; `most`, a lei da maioria; `stuck`, peça trancada; `far`, casa aonde ela não chega.

`most` segue a tomada em série até o fim: a casa onde acaba uma menor também é dela. Em `testes/caminhos.lua`, um teste para cada uma, e a contagem das voltas contra o segundo
gerador, em 400 posições sorteadas.

## 3. O resto da pasta

```
python3 ferramentas/novo.py "Damas" --demo mesa --em demos
```

Entra só o que falta: menu, pausa, opções, telas, dois idiomas e sons. `comum/` não se muda. O menu já abre; **Jogar**, só depois do passo 6. Do molde, sai:

- `arte/palito.png`, a ficha dele em `fichas.toml`, a função `stick` de `arte/pintar.py`, e as peças `[palito-1]` a `[palito-10]` de `cenas/menu.cena.toml`;
- nos dois arquivos de `idiomas/`, `jogo.vez_voce`, `jogo.vez_maquina`, `jogo.vez_um`, `jogo.vez_dois`, `fim.ganhou`, `fim.perdeu`, `fim.ganhou_um` e `fim.ganhou_dois`. Mudam de
  texto `menu.nome`, `nova.comeca` e os dois `jogo.pontos_`, que ganham as vitórias de cada um e os empates;
- o miolo de `scripts/jogo.lua`, e `testes/percurso.txt` inteiro;
- o `README.md` e o `COMO-FOI-FEITO.md`, que falam dos palitos: escreva os seus. `conferir.py demo` recusa os do molde.

Nenhum botão do molde sai. `cenas/jogo.cena.toml` fica como veio.

## 4. A arte

Em `arte/tabuleiro.py`, o que serve a qualquer jogo de oito por oito: o tabuleiro com a beira, as letras em traços, e as marcas das casas. Em `arte/pintar.py`, as cores e as
pedras, com o pincel de `comum/pincel.py`. Tudo, menos o fundo e o foco, com o dobro do tamanho que tem na cena, para ficar nítido numa tela grande:

| Imagem | Na cena | O que é |
|---|---|---|
| `fundo.png` | esticada pela cena | couro verde-escuro, mais claro no meio |
| `foco.png` | 40 por 40 | um canto, azul-claro; a mesa gira os outros três |
| `tabuleiro.png`, `tabuleiro-virado.png` | 688 por 688 | casas de 80, madeira clara e castanha, com a1 escura, e uma beira de 24 com as letras e os números |
| `pedra-branca.png`, `pedra-preta.png` | 80 por 80 | um disco visto um pouco de cima, com o lado à mostra e dois sulcos |
| `dama-branca.png`, `dama-preta.png` | 80 por 80 | dois discos empilhados, com uma coroa dourada |
| `pode.png`, `escolhida.png` | 80 por 80 | a beira da casa: verde, e amarela, mais grossa |
| `destino.png`, `ultimo.png` | 80 por 80 | a bolinha amarela, e a casa amarelada do último lance |

Rode `python3 arte/pintar.py` e escreva a ficha de cada uma em `fichas.toml`.

Em `cenas/menu.cena.toml`, no lugar dos palitos, o tabuleiro em 688 por 688 e as 24 pedras no lugar do começo, com `imagem.ordem = 10`.

## 5. O tabuleiro na tela

Em `scripts/tabuleiro.lua`, que não conhece regra nenhuma e vai igual para o xadrez. A casa é um texto, como `"c3"`.

| Função | O que faz |
|---|---|
| `tabuleiro.abre(mesa, virado)` | põe a imagem, e diz à mesa as 64 casas. Casa clara também é lugar: as setas andam de uma em uma |
| `tabuleiro.lugar(casa)` | o meio da casa, `{x, y}` |
| `tabuleiro.confere({c3 = "arte/pedra-branca.png"})` | deixa as peças exatamente assim. É chamada no fim de todo lance: o que a animação fez errado some ali |
| `tabuleiro.leva(de, para, segundos, depois)` | a peça anda, e devolve o número do movimento; com `depois`, o de outro, só sai quando ele chega |
| `tabuleiro.desbota(casa, depois)`, `tira(casa, depois)` | a tomada se apaga quase toda; e some da mesa |
| `tabuleiro.volta(casa, imagem)` | ao desfazer, a tomada reaparece |
| `tabuleiro.coroa(casa, imagem)` | a peça vira outra, cresce e solta poeira dourada |
| `tabuleiro.marca({{casa, imagem, ordem}})`, `ultimo(de, para)` | trocam as marcas; sem nada, tiram |
| `tabuleiro.passo(segundos, arrasta)` | chama `mesa.passo` e olha o dedo. Devolve `"toca"`, `"pega"`, `"larga"` ou `"desiste"`, e a casa. `arrasta(casa)` diz se a peça dali pode ir no dedo |
| `tabuleiro.devolve(casa)` | a peça solta onde não vale volta para a casa dela |
| `tabuleiro.solta()` | esquece o dedo que está na tela, até ele sair |

Um gesto vale uma coisa só:

- O dedo que anda mais de 12 pontos arrasta: dá `"pega"` uma vez, e `"larga"` ao soltar, com a casa onde ele estava, ou nenhuma, fora do tabuleiro. Não é também um toque.
  `"desiste"` é o dedo que o sistema tirou.
- O dedo que encosta enquanto algo anda, ou enquanto a máquina pensa, não escolhe nada até sair, mesmo que só saia depois. Ao soltar, apressa o que anda.
- Em `leva`, tire a peça da casa de onde sai e só depois a ponha na de chegada, em duas linhas: há tomada que acaba na casa de onde saiu.

`abre` chama `solta`, e por isso virar o tabuleiro também esquece o dedo.

## 6. A tela do jogo

Em `scripts/jogo.lua`, com as funções do molde. `passo` chama `tabuleiro.passo` em **todo** passo, também com a máquina pensando: é ele que faz andar a mesa. Só não chama
enquanto refaz a partida guardada.

1. `comeco` recupera a partida, e `passo` a refaz de 100 em 100 lances: inteira, não cabe numa chamada. Sem partida, começa uma: as brancas são de quem se escolheu e, dali em
   diante, de um de cada vez. Quem está de pretas vê o tabuleiro virado. O foco começa na primeira peça que pode jogar.
2. `pega` guarda a peça em `escolha`, `{de, em, parada, voltas}`, com todas as voltas dela. `vai(casa)` anda por elas: enquanto só há um caminho, segue; se eles se separam, para,
   marca as casas e espera. Serve a próxima parada ou uma mais adiante; se há mais de um caminho até ela, não anda, e pede a próxima. No meio de uma tomada não se troca de peça.
3. `explica` chama `ways.why` e põe o recado na tela. No meio de uma tomada, o recado é só que falta escolher a próxima parada.
4. `conclui` aplica a regra, soma no placar se acabou, **guarda** e, quando a peça chega, tira as tomadas e mostra a coroação.
5. `continua`, com tudo parado, confere as peças, marca o último lance e as que podem jogar e, se é a vez da máquina, chama `maquina` ao lado. A semente dela volta com o lance, e
   vai na partida.
6. `desfaz` solta a peça escolhida, se há uma, e no meio de uma tomada ela volta para onde estava; senão, volta um lance, ou dois contra a máquina. Se ela ainda pensa, `para`
   joga fora a conta, e volta só o da pessoa. O dedo que já está na tela também se solta: senão, ele escolheria entre os lances de antes. Confira antes se há lance a desfazer:
   calar a máquina e não desfazer deixa a partida parada. Não há, se a partida acabou ou se só há o lance com que a máquina abriu.
7. Virar pede a mesa parada: vai em `pendente`, e `passo` o faz. Com uma tela que prende aberta não há passos: feche-a antes.

`maquina(entrada)` é global e roda ao lado, sem tela: recebe `{board, turn, contas, semente}` e devolve `{lance, semente}`.

`acionou(nome)` atende só `desfazer` e `virar`; o resto é do molde. `virar` fecha `pausa` e `fim`, e no fim a tela volta com o tabuleiro virado, sem repetir o som.

### Os casos de beira

- **O lance que acaba:** `acabou`, o placar e a partida são guardados na hora. Só a animação e a tela `fim` esperam: quem fecha no meio dela acha **Continuar** apagado no menu, e
  o placar já contado.
- **A partida que não se refaz**, por um arquivo mexido: `replaying` devolve falso e o motivo, e o script para com ele, como erro. Não começa outra por cima.
- **Não deu para guardar:** no meio do jogo, `guardar` devolve o motivo, que vai para o terminal, e a partida segue.
- **Pedido enquanto algo anda:** não há fila de lances. O toque e **espaço** só apressam, e **Backspace** não conta. Virar espera em `pendente`, que guarda um pedido só: outro
  tomaria o lugar.
- **Tecla segurada:** a seta anda de novo depois de 0,35 segundo, e daí a cada 0,12, como faz a mesa. **Espaço** e **Backspace** valem uma vez por batida.
- **Mil meios-lances:** a regra dá empate, `too_long`.

### O que se guarda

`guardar(partida)` a cada lance, antes da tela do fim, e ao desfazer e virar. `escolhas` e `placar` seguem o molde:

| Campo | O que é |
|---|---|
| `escolhas` | `adversario`, 1 a máquina e 2 outra pessoa; `nivel`, de 1 a 3; `comeca`, 1 você e 2 o outro |
| `placar` | `vitorias`, da pessoa 1 e da 2; `empates`; e `brancas`, quem está de brancas: troca em cada partida |
| `acabou` | verdadeiro desde o lance que acaba |
| `jogo.brancas`, `jogo.virado` | quem está de brancas nesta, e se o tabuleiro está virado: começa virado se é a pessoa 2 |
| `jogo.lances` | o que `draughts.record` devolve |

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
| a tomada, ao passar por ela, vai a 0,35 de opacidade | 0,15 |
| as tomadas somem, no fim do lance | 0,2 |
| a dama nova, de 1,7 vez o tamanho ao normal, com a curva `mola` | 0,6 |
| a máquina espera, no mínimo | 0,4 |

Enquanto a máquina pensa, os pontos do texto mudam a cada 0,25 segundo, de nenhum a três.

## 7. As telas e os textos

- `telas/placar.tela.toml` tem três caixas de 390 pontos, com `fundo = 0` e `prende = false`. No alto à esquerda, `vez`, `pecas` e `pontos`; no alto à direita, `recado`, com o
  texto `aviso`, que some quando não há o que dizer; embaixo à esquerda, `desfazer` e `pausar`. Desfazer se apaga quando não há o que desfazer.
- `telas/pausa.tela.toml` ganha o botão `virar`, depois de `seguir`.
- `telas/fim.tela.toml` tem as duas caixas do molde, com 390, e ganha a linha `motivo` e o botão `pausar`, que leva à pausa: dali se vira o tabuleiro também depois do fim. A
  `volta` continua `menu`.

A tela do fim mostra, com o tabuleiro à vista:

| Linha | Contra a máquina | Duas pessoas |
|---|---|---|
| `resultado` | `fim.maquina_1`, você ganhou, ou `fim.maquina_2`, você perdeu | `fim.pessoa_brancas` ou `fim.pessoa_pretas` |
| `motivo` | `fim.motivo_` e o nome que a regra dá; na vitória, mais `_` e a cor de quem perdeu: `fim.motivo_no_moves_pretas` | o mesmo |
| `detalhe` | `jogo.pontos_maquina`: as vitórias de cada um e os empates | `jogo.pontos_pessoa` |

No empate, `resultado` é `fim.empate` nos dois casos.

Nos idiomas, um texto para cada motivo: `jogo.porque_must`, `_most`, `_stuck` e `_far`, e os nove de `fim.motivo_`. O script só junta os dois pedaços. Os outros recados:

| Chave | Quando |
|---|---|
| `jogo.tome`, `jogo.tome_mais` | a vez é da pessoa e há uma peça para tomar, ou várias de uma vez |
| `jogo.siga` | escolheu a peça de uma tomada de várias |
| `jogo.escolha` | há mais de um caminho |
| `jogo.escolha_uma` | tocou numa casa sem peça sua, e nenhuma está escolhida |
| `jogo.pensando` | a máquina pensa; recebe os pontos |
| `jogo.vez_maquina_`, `jogo.vez_pessoa_`, e a cor | a vez é de alguém: o primeiro, contra a máquina, diz "sua vez"; o segundo, entre duas pessoas |

## 8. O som

Os do molde, e mais `captura.wav`, `poder.wav` e `erro.wav`, copiados de `arte/sons`, com a ficha.

| Som | Quando |
|---|---|
| `peca` | a peça começa a andar; numa tomada com escolha no meio, a cada trecho |
| `captura` | a peça chega, e as tomadas somem |
| `poder` | na mesma hora, se ela virou dama |
| `erro` | o lance não vale, ou há mais de um caminho |
| `voltar` | desfez um lance; e no empate |
| `vitoria`, `derrota` | a tela do fim abre: derrota só quando a máquina ganha |
| `clique`, `escolher` | os botões, e as listas antes de jogar; são do molde, menos o de virar |

Escolher e soltar uma peça não faz som.

## 9. Os testes da tela

O motor de mentira, `testes/apoio/motor.lua`, está explicado em [docs/demos.md](../../docs/demos.md). Aqui, ele demora de 1 a 50 passos para responder pela máquina, e
`motor.mexe` faz a mão um passo de cada vez. Em `testes/tela.lua`:

- um teste com nome para cada coisa que já deu errado: desfazer com a máquina pensando no primeiro lance, com a peça no dedo e com o dedo parado na tela; a volta inteira; os dois
  caminhos; cada recado; o toque com a peça no ar; e virar depois do fim;
- sessenta partidas ao acaso, de posições sorteadas, com desfazer, pausar e virar no meio do gesto. Depois, com tudo parado, as peças da tela têm de ser as da partida, e um lance
  tem de se jogar.

Teste comprido chama `coroutine.yield()` entre uma jogada e outra, para não passar do teto de instruções. Veja cada um cair, com o defeito de volta numa cópia.

## 10. O percurso

Em `testes/percurso.txt`. A casa a1 está em 360 640 na tela de 1280 por 720, e cada casa tem 80. Primeiro, um começo contra a máquina, com desfazer e virar; depois, a partida
inteira entre duas pessoas, que não depende de sorteio:

```
e3-f4 b6-a5 c3-d4 f6-e5 d4:f6 e7:g5:e3 d2:f4 d8-e7 b2-c3 d6-c5 c3-b4 a5:c3 c1-b2 e7-f6 b2:d4:b6:d8 b8-c7 d8:h4 f8-e7 h4:d8:a5 h6-g5 f4:h6:f8 a7-b6 a5:c7 h8-g7 f8:h6
```

Foi achada por um programa que sorteou milhares e guardou a mais curta em que aparecem a lei da maioria, um caminho a escolher e uma coroação. O `reabrir` vem depois de `c3-b4`.
A semente dos sorteios é sempre 7: quem a põe é `ferramentas/demo.py`, e por isso a máquina responde igual em toda rodada.

Rode `python3 ferramentas/conferir.py demo demos/damas --fotos FOTOS`, olhe as fotos, e de novo com `--tela 480x800`.
