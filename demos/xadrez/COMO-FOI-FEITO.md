# Como foi feito o xadrez

Passo a passo para refazer do zero, com o Ateliê compilado e as [damas](../damas/COMO-FOI-FEITO.md) **prontas**, com a tela delas: são o ponto de partida. Daqui se copiam quatro
arquivos sem mudar, `scripts/tabuleiro.lua`, `arte/tabuleiro.py`, `testes/apoio/motor.lua` e `testes/apoio/caixas.lua`. A ordem importa: as regras vêm antes da tela, e são
provadas sem ela.

Leia antes, no [README](README.md): **As regras**, que diz quais são e o que é automático; **Como jogar**; **As regras no seu script**, com um exemplo de cada função; e **A
máquina**. O que vale para toda demo está em [docs/demos.md](../../docs/demos.md): o molde, os nomes de botão que ele já atende, como se faz o motor de mentira dos testes e como
se vê o percurso noutro tamanho de tela.

## 1. As regras e a máquina, antes de criar a pasta

Escreva primeiro `demos/xadrez/regras/` e os testes dela: `novo.py`, rodado depois, vê que há regras e não põe as do molde, que são as dos palitos.

- `regras/board.lua`: o tabuleiro e os lances. É uma lista de 120 números, as 64 casas com uma beirada em volta: a1 é 22, h1 é 29, a8 é 92, e uma fileira soma 10. Peão é 1,
  cavalo 2, bispo 3, torre 4, dama 5 e rei 6; preta é negativa, e casa vazia, 0. Um lance é um número só: de onde sai, mais 128 vezes para onde vai, mais 16.384 vezes a peça da
  promoção. Roque é o rei andando duas casas.
- `regras/notation.lua`: recebe `board.lua`, junta a ele o que lê e escreve FEN, lances e PGN, e devolve a mesma tabela, `Chess`. Os outros arquivos incluem este.
- `regras/machine.lua`: devolve a tabela `Machine`.

O que outros arquivos chamam:

| Função | O que dá |
|---|---|
| `Chess.read_position(fen)`, `Chess.write_position(s)` | a partida, `{board, turn, count, moves, kings, passing, number, start}` e mais; sem texto, a do começo; errada, `nil` e o motivo. E a posição em FEN |
| `Chess.square("e4")`, `Chess.name(55)`, `Chess.squares` | o número da casa, o nome, e as 64 |
| `Chess.moves(s, casa)` | os lances possíveis; com a casa, só os da peça dali |
| `Chess.parts(lance)` | de onde, para onde e a peça da promoção, ou 0 |
| `Chess.play(s, lance)` | joga: verdadeiro, ou falso e o motivo. Não recusa pelo empate: quem para a partida é quem chama |
| `Chess.make(s, lance)`, `Chess.unmake(s)` | joga sem conferir; e desfaz, devolvendo o lance |
| `Chess.generate(s, lista, tomadas)` | enche a lista, e devolve quantos são e se há xeque; com `tomadas` verdadeiro, só as tomadas e o peão que vira dama. É o que a máquina usa |
| `Chess.in_check(s)`, `Chess.times(s)` | se a vez está em xeque; e quantas vezes esta posição já apareceu |
| `Chess.status(s)` | `playing`, `mate`, `stalemate`, `material`, `repetition` ou `fifty`. O nome é metade de uma chave de texto: não o mude |
| `Chess.write_move(s, lance)`, `Chess.read_move(s, texto)` | como se escreve, `Nf3`: chame antes de jogar; e o lance, ou nada e o motivo |
| `Chess.save(s)`, `Chess.load(salvo)` | o que se guarda, `{start, moves}`; e a partida de volta, ou `nil` e o motivo. Até 1.000 meios-lances, cabe numa chamada |
| `Chess.copy(s)` | outra partida igual |
| `Chess.write_game(s, etiquetas)`, `Chess.write_moves(s)`, `Chess.read_game(texto)` | um trabalho: o PGN, a lista dos lances escritos, ou a partida |
| `Chess.continue(trabalho, fatia)` | `nil` enquanto não acaba; depois, o resultado, ou falso e o motivo. Um passo da fatia é um lance |
| `Machine.start(s, contas)`, `Machine.continue(conta, fatia)` | a máquina aos poucos: `nil` enquanto pensa, e o lance |
| `Machine.think(s, contas)` | o lance, de uma vez |

`turn` é 1, a vez das brancas, ou -1. `Machine.Levels` é `{60, 600, 6000}`, e `Chess.Longest`, 1.000.

**Como a máquina escolhe.** Olha um lance à frente, depois dois, com corte alfa-beta, até gastar as contas: uma conta é uma posição olhada. No fundo, segue só as tomadas, até não
haver; em xeque, olha um lance a mais; posição que se repete vale empate. Peão vale 100, cavalo 320, bispo 330, torre 500 e dama 900, mais o lugar: peão que avança, peça no
centro, rei no canto e, no final, no centro. Não usa relógio nem sorteio: com as mesmas contas, o lance é sempre o mesmo.

**Os testes das regras**, em `testes/`: `rules.lua`, um por regra, com a posição em FEN e as casas esperadas; `notation.lua`, FEN, lances e PGN de ida e volta, e os errados,
recusados com o motivo; `count.lua`, quantas sequências de lances há em seis posições, contra os números publicados; e `machine.lua`, que acha o mate, gasta só as contas que
recebe e cabe no teto de instruções. O que eles dividem está em `testes/apoio/comum.lua`. Os demorados vão em `testes/longos/`, e só rodam com `--longos`: `count.lua`, um lance
mais fundo; e `levels.lua`, 16 partidas de cada nível contra o de baixo, em oito começos de seis lances sorteados, cada um jogado dos dois lados. Os números do README são com
`GAMES = 100`.

As seis posições de `count.lua`, com as sequências da profundidade 1 em diante. São as da Chess Programming Wiki; a última de cada linha só roda em `longos/`:

| Posição, em FEN | Sequências |
|---|---|
| a do começo | 20, 400, 8.902, 197.281, 4.865.609 |
| `r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1` | 48, 2.039, 97.862, 4.085.603 |
| `8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1` | 14, 191, 2.812, 43.238 |
| `r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1` | 6, 264, 9.467, 422.333 |
| `rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8` | 44, 1.486, 62.379, 2.103.487 |
| `r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10` | 46, 2.079, 89.890, 3.894.594 |

## 2. O resto da pasta

```
python3 ferramentas/novo.py "Xadrez" --demo mesa --em demos
```

Entra só o que falta: menu, pausa, opções, telas, dois idiomas e sons. `comum/` não se muda. O menu já abre; **Jogar**, só depois do passo 4. Do molde, sai:

- `arte/palito.png`, a ficha dele em `fichas.toml`, a função `stick` de `arte/pintar.py`, e as peças `[palito-1]` a `[palito-10]` de `cenas/menu.cena.toml`;
- nos dois arquivos de `idiomas/`, `jogo.vez_voce`, `jogo.vez_maquina`, `jogo.vez_um`, `jogo.vez_dois`, `fim.ganhou`, `fim.perdeu`, `fim.ganhou_um` e `fim.ganhou_dois`. Mudam de
  texto `menu.nome`, `nova.comeca` e os dois `jogo.pontos_`, que ganham as vitórias de cada um e os empates;
- o miolo de `scripts/jogo.lua`, e `testes/percurso.txt` inteiro;
- o `README.md` e o `COMO-FOI-FEITO.md`, que falam dos palitos: escreva os seus. `conferir.py demo` recusa os do molde.

Nenhum botão do molde sai. `cenas/jogo.cena.toml` fica como veio.

Copie das damas, sem mudar, `scripts/tabuleiro.lua` e `arte/tabuleiro.py`. O que cada função do primeiro faz, e o que um gesto do dedo vale, está na
[parte 5 do guia delas](../damas/COMO-FOI-FEITO.md#5-o-tabuleiro-na-tela).

## 3. A arte

Em `arte/pintar.py`, com o pincel de `comum/pincel.py`. Cada peça é uma lista de formas: `both` faz as duas metades iguais, `smooth` passa uma curva pelos pontos, e `foot` é o
pé, o mesmo em todas. `piece` pinta primeiro o contorno de todas, depois a sombra e, por cima, a face um pouco mais estreita: é o que dá volume. Tudo, menos o fundo e o foco, com
o dobro do tamanho que tem na cena, para ficar nítido numa tela grande:

| Imagem | Na cena | O que é |
|---|---|---|
| `fundo.png` | esticada pela cena | azul-escuro, mais claro no meio |
| `foco.png` | 40 por 40 | um canto, laranja; a mesa gira os outros três |
| `tabuleiro.png`, `tabuleiro-virado.png` | 688 por 688 | casas de 80, claras e azuis, com a1 escura, e uma beira de 24 com as letras e os números |
| `peao`, `cavalo`, `bispo`, `torre`, `dama`, `rei`, com `-branco` e `-preto` | 80 por 80 | as peças; a dama tem cinco pontas com bolas, e o rei, dois lóbulos largos e a cruz |
| `pode.png`, `escolhida.png`, `tomada.png` | 80 por 80 | a beira da casa: verde, laranja e vermelha |
| `destino.png`, `ultimo.png`, `xeque.png` | 80 por 80 | a bolinha, a casa amarelada do último lance, e a avermelhada do rei |

Por isso toda peça diz o tamanho, em `imagem.tamanho`: sem ele, a imagem aparece em dobro. `arte/` não lê nada de fora da pasta da demo, nem das damas: `conferir.py demo` a copia
antes de pintar.

Rode `python3 arte/pintar.py` e escreva a ficha de cada uma em `fichas.toml`.

Em `cenas/menu.cena.toml`, no lugar dos palitos, o tabuleiro em 688 por 688 e as 32 peças no lugar do começo, com `imagem.ordem = 10`.

## 4. A tela do jogo

Em `scripts/jogo.lua`, com as funções do molde. `passo` chama `tabuleiro.passo` em **todo** passo, também com a máquina pensando: é ele que faz andar a mesa. Só não chama
enquanto há um `trabalho`, da parte 5.

1. `comeco` recupera a partida com `Chess.load`, ou começa uma: as brancas são de quem se escolheu e, dali em diante, de um de cada vez. Quem está de pretas vê o tabuleiro
   virado. O foco começa em e2 ou, virado, em d7.
2. `marca` pede os lances às regras: sem peça escolhida, marca as que podem jogar; com ela, para onde vai e o que toma; e sempre o rei em xeque. A peça que não joga não fica
   escolhida: o recado diz `jogo.presa`, e a que estava escolhida continua. A recusada é esquecida: o toque seguinte numa casa vazia se explica para a que estava:
   `jogo.nao_vale`; sem nenhuma, `jogo.escolha_uma`.
3. `vai` joga o lance que para naquela casa. Se são vários, é promoção: guarda em `jogo.virando` qual peão espera, e `passo` abre a tela `promocao`.
   `vira_em` recebe o nome do botão e escolhe entre eles; `voltar` não é peça nenhuma, e o peão volta. Como está guardado, sair na pergunta e voltar mostra a mesma pergunta.
4. `joga` aplica a regra, escreve o lance, soma no placar se acabou, **guarda**, e anima: a peça, a tomada, a torre no roque e, na chegada, a peça nova. O lance da máquina passa
   pelo mesmo caminho.
5. `continua`, com tudo parado, confere as peças, as marcas e os textos e, se acabou, abre o fim. Depois, `passo` vê que é a vez da máquina, e `pede` chama `maquina` ao lado, com
   `mesa.pensa`.
6. `desfaz` solta a peça escolhida, se há uma; senão, volta um lance, ou dois contra a máquina. Se ela ainda pensa, `para` joga fora a conta, e volta só o da pessoa. O dedo que
   já está na tela também se solta. Confira antes se há lance a desfazer: não há, se a partida acabou ou se só há o lance com que a máquina abriu.
7. `escritos` faz uma linha da lista para cada meio-lance, na língua da pessoa. A conta é o número e um ponto nas brancas, `4.`, e o mesmo número e reticências nas pretas, `4…`;
   ele sobe depois das pretas. Uma partida aberta de um FEN começa do número e da vez dele. O lance se escreve assim:
   - peça, `Nf3`: `@lance.n|1.|f3`, que em português é `1. Cf3`. A chave é a letra, minúscula: `lance.n`, `b`, `r`, `q` e `k`;
   - promoção, `exd8=Q+`: `@lance.vira_q|5.|exd8|+`; são `vira_n`, `vira_b`, `vira_r` e `vira_q`;
   - peão e roque não têm chave, porque se escrevem igual em toda língua: `1. e4`, `8. O-O`.

`maquina(entrada)` é global e roda ao lado, sem tela: recebe `{salvo, contas}`, com o que `Chess.save` devolve, e devolve o lance.

`acionou(nome, valor, tela)` atende `desfazer`, `virar`, `texto`, e tudo o que se aperta em `promocao`, `partida` e `trocar`, menos `pausar`, que é do molde. Virar e a partida em
texto pedem a mesa parada: fecham as telas que prendem, porque com elas não há passos, e vão em `pendente`, que `passo` faz, calando a máquina antes. A peça
escolhida se solta ao virar, e a máquina recomeça a conta.

### Os casos de beira

- **O lance que acaba:** `acabou`, o placar e a partida são guardados na hora. Só a animação e a tela `fim` esperam: quem fecha no meio dela acha **Continuar** apagado no menu, e
  o placar já contado.
- **A partida que não se refaz**, por um arquivo mexido: `Chess.load` devolve `nil` e o motivo, e o script para com ele, como erro. Não começa outra por cima.
- **Não deu para guardar:** no meio do jogo, `guardar` devolve o motivo, que vai para o terminal, e a partida segue. Na tela `partida`, o motivo aparece na linha `feito`.
- **Pedido enquanto algo anda:** não há fila de lances. O toque e **espaço** só apressam, e **Backspace** não conta. `pendente` guarda um pedido só: outro tomaria o lugar.
- **Tecla segurada:** a seta anda de novo depois de 0,35 segundo, e daí a cada 0,12, como faz a mesa. **Espaço** e **Backspace** valem uma vez por batida.
- **Tomada de passagem:** é a única em que a peça tomada não está na casa de chegada, e sim ao lado de onde o peão saiu. Vale também ao desfazer.

### O que se guarda

`salvar.guarda(partida)` a cada lance, antes de animar, e ao desfazer e virar. `escolhas` e `placar` seguem o molde:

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
| a tomada some, enquanto a outra anda | 0,2 |
| a peça da promoção, de 1,7 vez o tamanho ao normal, com a curva `mola` | 0,6 |
| a máquina espera, no mínimo | 0,4 |

Enquanto a máquina pensa, os pontos do texto mudam a cada 0,25 segundo, de nenhum a três.

## 5. A partida em texto

Escrever ou ler um PGN comprido passa do teto de uma chamada. Por isso há um `trabalho`, e `passo` faz vinte lances dele por vez, sem ouvir a mão. `abre_texto` escreve o PGN e,
quando acaba, abre a tela `partida`; `guarda_texto` o grava no espaço 1, com o título "Xadrez em PGN", e o diz no terminal; `abre_outra` lê um texto, PGN ou FEN, escreve de novo
os lances e troca a partida da mesa. O placar fica, e o aviso diz quantos lances vieram.

As etiquetas são `Event`, "Xadrez do Ateliê", e `White` e `Black`, "Pessoa", "Máquina" ou "Outra pessoa".

`ler_texto` é erro se o arquivo falta, passa de 1 MB ou não é UTF-8: `pcall` o segura, e `nao_deu_por` encurta o motivo a 60 letras, porque ele pode trazer um pedaço do arquivo.
Inteiro, ele sai no terminal. Texto que não se abre não muda a partida da mesa: o motivo aparece no aviso ou, no fim, na linha `detalhe`. Com uma partida em curso, a tela
`trocar` pergunta antes: `ficar` a fecha, e volta à tela `partida`, que ficou aberta embaixo; `trocar` fecha as duas, e abre a outra.

Em `partidas/abrir.txt` vai uma partida pequena de exemplo, em que se pode tomar de passagem: `1. e4 a6 2. e5 d5`, com um comentário e o resultado `*`.

## 6. As telas e os textos

- `telas/placar.tela.toml` tem quatro caixas de 280, com `fundo = 0` e `prende = false`. No alto à esquerda, `vez`; no alto à direita,
  `historico`, com a lista `lances`, de três linhas e o último à vista, escondida antes do primeiro lance; embaixo à esquerda, `desfazer` e `pausar`; e embaixo à direita,
  `recado`, com o texto `aviso`, que some quando não há o que dizer. Desfazer se apaga quando não há o que desfazer. Enquanto a máquina pensa, `vez` mostra `jogo.pensando`.
- `telas/promocao.tela.toml`, com 820: a pergunta, uma fileira de quatro botões de figura, `dama`, `torre`, `bispo` e `cavalo`, de 170 por 170, e `voltar` e `pausar`. O script
  troca a cor das figuras. O foco começa na dama.
- `telas/partida.tela.toml`, com 900: `posicao`, em FEN, a lista `todos`, e os botões `guardar`, `abrir`, `de-fora`, `fechar` e `pausar`; por fim, `feito`, o que aconteceu.
  `abrir` se apaga sem partida guardada. O nome da posição, `nome-posicao`, e `feito` têm `tamanho = "pequeno"`.
- `telas/trocar.tela.toml`, com 640: a pergunta, `ficar`, `trocar` e `pausar`. O foco começa em `ficar`.
- `telas/pausa.tela.toml` ganha `pontos`, as vitórias, debaixo do título, e `virar` e `texto`, depois de `seguir`.
- `telas/fim.tela.toml` tem três caixas de 280: no alto à esquerda, `resultado` e `detalhe`, este com `tamanho = "pequeno"`; no alto à direita, `motivo`; e embaixo à direita os
  botões `de-novo`, `pausar` e `menu`, com os textos `@fim.de_novo`, `@jogo.pausar` e `@fim.menu`: o "Ir para o menu" da pausa não cabe. `pausar` leva à pausa: dali se vira o
  tabuleiro, ou se vê o texto, também depois do fim. `resultado` não leva `tamanho`, e sai no do corpo: no de título, "ganharam!" não cabe.
- Em `promocao`, `partida` e `trocar`, `volta = "pausar"`: **Esc** e **Start** pausam ali também, e não decidem nada. Em `fim` vai só o botão, e a `volta` continua `menu`.

As caixas têm 280 de largura, e não mais, para caberem ao lado do tabuleiro também em 640 por 360: ali tudo cresce até o botão ter 9 mm. Em pé, em 480 por 800, elas ficam em cima
e embaixo dele, e cada uma pode ter 334 de altura.

`testes/caixas.lua` diz que textos cada linha pode mostrar, e chama `testes/apoio/caixas.lua`, que lê as telas e os dois idiomas e faz a conta, nas unidades de `largura`:

- a caixa tem até 285 de largura e 334 de altura, e as do mesmo lado, com 14 entre elas, somam até 706;
- a altura é 28 de margem em cima e embaixo, 72 por botão ou linha de lista, e 14 entre uma coisa e outra;
- o texto tem letra de 30, ou de 23 no pequeno; a linha, 1,42 vez isso. Cada letra conta como meia de largura, na caixa menos as duas margens;
- o nome do botão tem de caber na caixa menos quatro margens.

A tela do fim mostra, com o tabuleiro à vista:

| Linha | Contra a máquina | Duas pessoas |
|---|---|---|
| `resultado` | `fim.maquina_1`, você ganhou, ou `fim.maquina_2`, você perdeu | `fim.pessoa_brancas` ou `fim.pessoa_pretas` |
| `motivo` | `fim.motivo_` e o nome que `Chess.status` dá | o mesmo |
| `detalhe` | `jogo.pontos_maquina`: as vitórias de cada um e os empates | `jogo.pontos_pessoa` |

No empate, `resultado` é `fim.empate` nos dois casos.

Os recados do `aviso`:

| Chave | Quando |
|---|---|
| `jogo.xeque` | o rei de quem joga está em xeque |
| `jogo.saia_do_xeque` | qualquer recusa, estando em xeque |
| `jogo.presa` | a peça tocada é sua e não tem lance |
| `jogo.nao_vale` | a escolhida não vai para aquela casa |
| `jogo.escolha_uma` | tocou numa casa sem peça sua, e nenhuma está escolhida |
| `jogo.aberta` | abriu outra partida |
| `partida.nao_deu` | não abriu, com o motivo |

`jogo.vez_` e `fim.pessoa_` acabam em `brancas` ou `pretas`: `jogo.vez_maquina_brancas`, contra a máquina, diz "sua vez"; `jogo.vez_pessoa_brancas` serve a duas pessoas.

Estes são os textos que não vêm do molde, ou mudam, em `idiomas/pt-BR.idioma.toml`; em `en.idioma.toml` vão as mesmas chaves, em inglês. `{1}` é o que o script põe depois do `|`:

```toml
menu.nome = "Xadrez"
nova.comeca = "Quem começa, com as brancas"
jogo.pensando = "A máquina pensa{1}"
jogo.vez_maquina_brancas = "Sua vez, de brancas"
jogo.vez_maquina_pretas = "Sua vez, de pretas"
jogo.vez_pessoa_brancas = "Vez das brancas"
jogo.vez_pessoa_pretas = "Vez das pretas"
jogo.pontos_maquina = "Vitórias: você {1}, máquina {2}\nEmpates: {3}"
jogo.pontos_pessoa = "Vitórias: primeira {1}, segunda {2}\nEmpates: {3}"
jogo.xeque = "Xeque!"
jogo.saia_do_xeque = "Não vale: o rei está em xeque, e o lance tem de tirá-lo dali."
jogo.presa = "Esta peça não tem lance agora."
jogo.nao_vale = "Não vale: ela não chega lá, ou o rei ficaria em xeque."
jogo.escolha_uma = "Escolha uma das suas peças marcadas."
jogo.aberta = "Partida aberta, no meio lance {1}."
lance.n = "{1} C{2}"
lance.b = "{1} B{2}"
lance.r = "{1} T{2}"
lance.q = "{1} D{2}"
lance.k = "{1} R{2}"
lance.vira_n = "{1} {2}=C{3}"
lance.vira_b = "{1} {2}=B{3}"
lance.vira_r = "{1} {2}=T{3}"
lance.vira_q = "{1} {2}=D{3}"
promocao.pergunta = "O peão chegou ao fim. Em que peça ele vira?"
promocao.voltar = "Voltar o peão"
partida.titulo = "Partida em texto"
partida.posicao = "A posição de agora, em FEN:"
partida.guardar = "Guardar esta partida, em PGN"
partida.abrir = "Abrir a guardada"
partida.de_fora = "Abrir partidas/abrir.txt"
partida.guardada = "Guardada na sua pasta de partidas, e escrita no terminal."
partida.nao_deu = "Não deu: {1}"
trocar.pergunta = "A outra toma o lugar da partida que está na mesa, e esta se perde, se você não a guardou."
trocar.ficar = "Ficar nesta"
trocar.trocar = "Abrir a outra"
pausa.virar = "Virar o tabuleiro"
pausa.texto = "Partida em texto"
fim.de_novo = "De novo"
fim.menu = "Menu"
fim.empate = "Empate"
fim.maquina_1 = "Você ganhou!"
fim.maquina_2 = "Você perdeu"
fim.pessoa_brancas = "As brancas ganharam!"
fim.pessoa_pretas = "As pretas ganharam!"
fim.motivo_mate = "Xeque-mate."
fim.motivo_stalemate = "Rei afogado: não há lance, e não há xeque."
fim.motivo_material = "Faltam peças para dar mate."
fim.motivo_repetition = "A mesma posição apareceu três vezes."
fim.motivo_fifty = "Cinquenta lances de cada lado sem tomar nem mexer peão."
```

## 7. O som

Os do molde, e mais `captura.wav`, `poder.wav`, `erro.wav` e `aviso.wav`, copiados de `arte/sons`, com a ficha.

| Som | Quando |
|---|---|
| `peca` ou `captura` | a peça começa a andar: o segundo, se toma |
| `poder` | o peão chega e vira outra peça |
| `aviso` | senão, a peça chega e dá xeque, sem acabar a partida |
| `erro` | o lance não vale, ou a peça não joga |
| `voltar` | desfez um lance; e no empate |
| `vitoria`, `derrota` | a tela do fim abre: derrota só quando a máquina ganha. Ao virar o tabuleiro no fim, não toca de novo |
| `clique`, `escolher` | os botões, e as listas antes de jogar; são do molde, menos os de virar, do texto e das telas `partida` e `trocar` |

Escolher e soltar uma peça, e escolher em que o peão vira, não fazem som de botão.

## 8. Os testes da tela

O motor de mentira, `testes/apoio/motor.lua`, é o das damas, igual, e está explicado em [docs/demos.md](../../docs/demos.md). Em `testes/tela.lua`:

- um teste com nome para cada coisa que já deu errado: desfazer com a máquina pensando, com a peça no dedo e com o dedo parado na tela; cada botão da promoção e da partida em
  texto; os textos com defeito; o toque com a peça no ar; e virar depois do fim;
- quarenta partidas ao acaso, do começo ou de posições com promoção, roque e tomada de passagem, com a mão um passo de cada vez (`motor.mexe`), e desfazer, pausar, virar e abrir
  o texto no meio do gesto. De tempos em tempos tudo para: as peças da tela têm de ser as da partida, e um lance tem de se jogar.

Ao lado, `testes/caixas.lua`, com `testes/apoio/caixas.lua`, confere que nenhuma caixa cobre o tabuleiro: a conta está na parte 6.

`motor.gesto(de, para)` põe um gesto na fila; cada `motor.mexe()` é um passo de jogo, e faz uma coisa só: encosta o dedo, anda um pedaço, de dois a seis até chegar, ou solta. Sem
gesto na fila, só passa o tempo. Assim o teste aperta **Desfazer** ou **Virar** entre duas partes do mesmo gesto.

Teste comprido chama `coroutine.yield()` entre uma jogada e outra, para não passar do teto de instruções. Veja cada um cair, com o defeito de volta numa cópia.

## 9. O percurso

Em `testes/percurso.txt`. A casa a1 está em 360 640 na tela de 1280 por 720, e cada casa tem 80. São três partidas:

1. Contra a máquina, só o começo: desfazer enquanto ela pensa, guardar a partida em texto, abri-la, e abrir a de `partidas/abrir.txt`.
2. Entre duas pessoas, a mais curta que há, `1. f3 e5 2. g4 Qh4#`, e **De novo**.
3. Entre duas pessoas, `1. e4 a6 2. e5 d5 3. exd6 Bf5 4. dxe7 Nc6 5. exd8=Q+ Rxd8 6. Nf3 Bd6 7. Be2 Nf6 8. O-O Nb8 9. Qe1 Bf8 10. Bb5#`: o fim foi achado por um programa que
   procurou o mate mais curto dali. Um `reabrir` vai na pergunta da promoção, e outro depois de `Nf3`.

Da primeira para a segunda, no menu: **baixo**, **espaço**, e a tela `nova` abre com o foco em **Jogar**. Quatro vezes **cima** chegam à primeira linha; **baixo** e **espaço**
escolhem **Duas pessoas**, e o nível some. Mais três vezes **baixo** e **espaço** começam.

**De novo** abre a partida com a outra pessoa de brancas e o tabuleiro **virado**, e ali cada toque cairia na casa oposta. O percurso só a fotografa, e volta ao menu: a partida
começada dali tem placar novo, e a terceira sai sem virar. Se a sua seguir do **De novo**, conte os lugares do outro canto: e2 passa de 680 560 para 600 160.

Na tela `partida`, as setas pulam **Abrir a guardada** enquanto está apagado. O percurso guarda antes de descer: **baixo** vai a ele, e **baixo** de novo, ao arquivo de fora.

O xadrez não sorteia nada, e a máquina responde igual em toda rodada. A semente 7, que `ferramentas/demo.py` põe em todo percurso, aqui não muda o jogo.

Rode `python3 ferramentas/conferir.py demo demos/xadrez --fotos FOTOS`, olhe as fotos, e de novo com `--tela 480x800`.
