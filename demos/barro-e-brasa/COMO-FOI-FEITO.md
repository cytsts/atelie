# Como foi feito

O passo a passo para refazer Barro e Brasa do zero, com o Ateliê compilado. Cada passo termina com algo que se confere antes de ir ao seguinte. As regras vêm antes da tela: até o
passo 6 nada se vê, e tudo se prova com `build/nucleo/testar`.

Leia antes o [README](README.md), que tem as regras, as letras das salas e o que cada bicho faz, e [docs/demos.md](../../docs/demos.md), que diz o que é de toda demo: os nomes de botão que `comum/` já atende,
como se testa a tela sem janela, e o percurso noutro tamanho. Crie só `regras/`, `salas/`, `fichas/` e `testes/`: o `novo.py` vem no passo 6.

Medidas em pontos da cena e tempos em segundos. Um azulejo tem 16 pontos; `x` cresce para a direita e `y`, para baixo. O lugar de quem anda é sempre o meio do **pé**.

## 1. O mapa e o caminho

Desenhe as salas no papel e responda três perguntas: o que cada habilidade abre, em que ordem se pode pegá-las, e como se volta de cada lugar. O mapa deste jogo está no
[README](README.md#as-regras).

Passe o desenho para `regras/route.lua`:

- `route.places`: lugar → `{at = {coluna, fileira}, has = {coisas}}`. `at` é uma casa vazia dele. Uma parte da sala que só se alcança de outro jeito é outro lugar: `c2.fundo` fica
  em `c2`. As coisas: `duplo`, `garra`, `peso`, as alavancas `A`, `B` e `C`, `cantaro1` e `cantaro2`.
- `route.links`: `{de, para, o que pede para ir, o que pede para voltar}`, com os pedidos separados por espaço. `""` é nada, e sem o quarto não se volta. `a` é a porta aberta, e `%b2`, o chão de
  b2 já quebrado. `breaks` diz o que a ida quebra.
- `route.moves(lugar, tem)` dá `{place, have}` de cada saída; `route.explore(sem)` anda por todos os estados, e devolve a lista; `route.stuck(estados)` diz de quais não se chega ao fim.

**Confere:** os três primeiros testes de `testes/route.lua`. Apague uma volta, e o teste diz onde se fica preso.

## 2. As salas em texto

Uma tela tem 20 por 11 azulejos: 320 por 176 pontos, que cabe quatro vezes em 1280 por 720. Cada sala é um texto em `salas/`, com as letras do [README](README.md#mexer-no-jogo), e
`salas/mundo.txt` diz o lugar de cada uma: `b2  1 1  2 1  barreiro` é nome, coluna e fileira em telas, largura e altura em telas, e área. Linha com `;` é comentário.

Todas ficam no mesmo mundo, lado a lado. Por isso o lugar da Moringa não muda quando ela troca de sala.

`regras/rooms.lua`:

- `rooms.load(texto do mundo, leitor)` devolve `{order = {nomes}, rooms = {nome -> sala}}`. A sala: `{id, x, y, w, h, area, rows, cols, lines, left, top, right, bottom}`, os quatro últimos
  em pontos do mundo. Desenho errado é recusado com a linha.
- `rooms.letter(sala, coluna, fileira)`, contadas do zero. Fora da sala vale a letra da beira: o chão continua até a vizinha.
- `rooms.solid(sala, estado, x, y, grade fechada)`, `rooms.hazard(sala, x, y)`, `rooms.at(mundo, x, y)`, `rooms.things(sala)`. O perigo ocupa só a metade de baixo da casa.
- `rooms.boxes(sala, serve, sobra)` junta casas em retângulos, para o chão não ter emenda em que se tropece.
- `rooms.passages(mundo)`: cada abertura entre duas salas, `{from, to, side}`.

**Confere:** `testes/rooms.lua`, e o resto de `testes/route.lua`: o teste inunda o desenho, e compara com o passo 1. Abertura nova sem ligação escrita, ele diz entre quais salas.

## 3. O estado, que é o que se guarda

`regras/state.lua`. `state.new()` devolve:

| Campo | O que é |
|---|---|
| `version` | a do formato, `3`. `state.load(guardado)` devolve `nil` e o motivo se ela for outra |
| `room`, `x`, `y` | onde se acorda: o último forninho. Zero e zero é o `@` desenhado em b1 |
| `life`, `top` | quantas brasas tem, e quantas cabem: começam em 4 |
| `skills`, `doors`, `cracked`, `jugs`, `seen` | tabelas de nome → `true`: habilidades; portas abertas, `a` a `c`; salas do chão quebrado; do cântaro pego; e as já vistas |
| `boss`, `ended` | o Fole caiu; o fim já se viu. São dois, porque entre um e outro passam quatro segundos |
| `time`, `falls` | segundos de jogo, e quantas vezes a brasa se apagou |

`state.mark(tabela, nome)` marca, e diz se era novidade. `hurt`, `heal`, `jug`, `rest` e `back` fazem o que se faz a ela: ferir, curar, pegar o cântaro, descansar no forninho e
apagar-se. `back(jogo, guardado)` devolve o guardado, com o tempo de agora e uma queda a mais.

Bicho e jarro não entram: voltam quando se entra na sala.

**Confere:** `testes/state.lua`.

## 4. Andar, pular e bater

A física é do motor: ela já tem a tolerância de borda, o pulo guardado e o corte ao soltar a tecla. `fisica.gravidade = 620` em `projeto.toml`, 45 pontos de pulo e 104 por segundo
em `fichas/moringa.tipo.toml` dão um pulo de três quartos de segundo.

`regras/hero.lua` decide o resto. `hero.new(lado)` faz os relógios dela, e `hero.step(h, quer, está, habilidades, ficha, dt)` devolve o que pedir à física:

- `quer` é `{way, jump, held, down, strike}`, e `está`, `{ground, wall, vx, vy}`.
- Volta `{way, jump, cut, drop, launch = {x, y}, heavy, events}`. Os acontecimentos, `jump`, `steam`, `kick`, `heavy`, `slam` e `strike`, viram som e poeira.
- O pulo na parede trava o lado por 0,13. Sem isso a pessoa, que ainda segura para a parede, volta a ela e não sobe.
- O golpe dura 0,15, e outro só depois de 0,3; `hero.reach(h, x, y)` diz onde ele alcança. Ferida, ela fica a salvo por 1,2: `hero.hurt_by(h, x, x do perigo)` devolve o tranco, ou nada.
- A caixa dela tem 10 por 18.

**Confere:** `testes/hero.lua`.

## 5. Bichos e chefe

Os números ficam em `fichas/`: o `.tipo.toml` diz os campos, com limite, padrão e explicação; o `.fichas.toml`, só o que cada um tem de diferente.

- `regras/foes.lua`: `foes.new(nome, ficha, x, y)`; `foes.step(bicho, ficha, mundo, alvo, dt)` o move e pode devolver um tiro; `foes.hit(bicho, quanto, de onde)` diz se acabou com ele;
  `foes.touch` compara duas caixas; `foes.fly` leva o tiro. Ele só pergunta ao mundo `solid(x, y)`.
- `regras/boss.lua`: `boss.new(ficha, x, y, esquerda, direita)`; `boss.step(b, ficha, alvo, dt)` devolve a lista do que aconteceu, e `boss.hit(b, quanto)`, `"down"`, `"phase"` ou nada.

A regra de todos: nenhum golpe sem aviso. Os golpes do Fole vêm numa ordem fixa, `boss.plans`, e quem a aprende, ganha:

| Fase | Vida | Golpes, na ordem | Aviso | Descanso |
|---|---|---|---|---|
| 1 | mais de 16, de 24 | rajada, rajada, salto | 0,85 | 1,5 |
| 2 | de 9 a 16 | salto, rajada, chuva | 0,7 | 1,2 |
| 3 | até 8 | chuva, salto, rajada, rajada, salto | 0,55 | 0,9 |

Na terceira a rajada vem em dobro, com 0,8 entre uma e outra: dá para pousar e pular de novo.

**Confere:** `testes/foes.lua` e `testes/boss.lua`, que mede o tempo entre cada aviso e o golpe, em cada fase.

## 6. O resto da pasta

```
python3 ferramentas/novo.py "Barro e Brasa" --demo acao --em demos
```

A pasta já existia, com as regras: entra só o que faltava. `comum/` é igual em todas as demos, e não se muda. O molde traz um jogo de moedas; dele saem:

- `arte/heroi.quadros.toml`, `arte/azulejos.png`, `ceu.png`, `heroi.png`, `moeda.png` e `serras.png`; `mapas/fase.mapa.toml`; `scripts/heroi.lua` e `scripts/moeda.lua`;
- `som/derrota.wav`, `escolher.wav`, `moeda.wav` e `vitoria.wav`;
- as fichas de todos eles, em `fichas.toml`.

O que se troca: `scripts/jogo.lua`, as duas cenas, as telas `menu`, `pausa`, `fim` e `placar`, os idiomas, `arte/pintar.py`, o percurso e os dois documentos.

## 7. A arte e o som

`arte/pintar.py` pinta ponto por ponto: `Cell` é a `Picture` de `comum/pincel.py`, mais `dot` e `box`, que põem cor inteira, sem alisar.

| Imagem | Tamanho de cada quadro | O que tem |
|---|---|---|
| `terreno.png` | 16 por 16 | 47 desenhos por área, um para cada jeito de ter vizinhos, na ordem de [mapa de azulejos](../../docs/mapa-de-azulejos.md) |
| `fundo-barreiro.png`, `fundo-cisterna.png`, `fundo-fornalha.png` | 320 por 180 | o fundo, que se repete de lado |
| `moringa.png` | 24 por 24 | 13 poses, viradas para a direita, com o pé embaixo no meio |
| `bichos.png` | 24 por 24 | dez quadros dos quatro bichos |
| `fole.png` | 72 por 56 | oito poses do chefe |
| `coisas.png` | vários | forninho, portas, perigos, tiros e enfeites, arrumados em prateleiras |
| `balsa.png` | 48 por 10 | a tábua que anda |
| `placar.png` | 24 por 24 | brasa acesa e apagada, vida do chefe, as marcas do mapa e as habilidades |
| `mapa.png` | 40 por 24 | 81 pedaços por área: em cada lado, parede, passagem ou a mesma sala |
| `vazio.png` | 16 por 16 | nada: é o azulejo dos mapas de `mapas/`, que dizem à câmera o tamanho da sala |

Ele escreve também as folhas `.quadros.toml`. Faça primeiro a heroína, com a silhueta legível em 24 pontos, e escureça o fundo até ela saltar aos olhos.

`arte/toques.py` faz os 20 sons e as quatro músicas. Cada arquivo tem a sua ficha em `fichas.toml`.

| Quando | Som |
|---|---|
| pulo, pulo no ar, pulo na parede, golpe | `pulo`, `vapor`, `parede`, `golpe` |
| começa a cair com o peso, bate no chão, quebra o chão | `vapor`, `queda`, `racha` |
| acerta bicho ou chefe; acaba com o bicho, ou quebra o jarro | `acerta`; `quebra` |
| ela se fere, ou cai no perigo; a brasa se apaga | `fere`; `apaga` |
| forninho, achado, alavanca | `salva`, `achado`, `alavanca` |
| a fuligem cospe; o Fole avisa o sopro ou a chuva, e sopra | `cospe`; `puxa`, `sopra` |
| o Fole avisa o salto, e a grade se fecha; ele salta; cai, muda de fase ou é vencido | `alavanca`; `salta`; `tomba` |
| o Grande Forno acende; um botão | `vence`; `clique` |

A música é a da área, e a do chefe desde que a grade se fecha. Cala-se quando a brasa se apaga e quando o Fole cai, e a do Barreiro volta com o fim.

**Confere:** os seus olhos, com a imagem ampliada quatro vezes; `python3 arte/toques.py conferir`, que compara os sons; e `python3 arte/pintar.py conferir`, que compara as folhas `.quadros.toml`. As imagens quem compara é
a conferência da demo.

## 8. As cenas

`cenas/jogo.cena.toml` tem só o que fica em toda sala. As peças têm estes números, que os scripts usam:

| Peça | O que é |
|---|---|
| `heroi` | `corpo.tipo = "personagem"`, `corpo.medida = [10, 18]`, ordem 25 |
| `corte` | o golpe de brasa, que aparece na frente dela |
| `camera` | `camera.altura = 176`, `camera.largura = 200`, `camera.segue = "olho"` e `camera.limite = "limite"` |
| `olho`, `limite` | uma peça vazia, para onde a câmera vai; e o mapa do tamanho da sala, de que ela não sai |
| `fundo`, `fundo-meio`, `fundo-alto` | o fundo, com paralaxe de 0,35 de lado; os dois de cima vão sem a parte de baixo da pintura |
| `pausa` | o script `comum/pausa.lua`, igual em todas as demos |

A largura de 200 é para a janela em pé: em 480 por 800, a imagem dobra em vez de quadruplicar, e cabem 240 pontos. Na sala do Fole ela passa a 320, que é a sala inteira, com `camera.livre = true`: o zoom vira 1,5, e ele nunca fica de fora. Deitada, a janela
mostra o mesmo de sempre.

`cenas/menu.cena.toml` tem por script `comum/menu.lua`. A peça `forno` leva `scripts/menu.lua`: o que só esta demo tem.

## 9. O jogo

`scripts/view.lua` cria as peças da sala como filhas de uma só, `sala`; apagá-la limpa tudo:

| Função | O que faz |
|---|---|
| `view.build(sala, estado)` | apaga a sala de antes e monta esta. Devolve `{things, doors, cracked}`: as coisas do desenho, `{kind, letter, col, row, x, y}`; letra → peças da porta fechada; e as peças do chão rachado, ou nada |
| `view.put(quadros, x, y, ordem, nome, folha)` | uma figura com o pé em `x`, `y`, e devolve a peça. Sem `nome`, ela se chama como os quadros; sem `folha`, é a de `coisas` |
| `view.shut(sala)` | fecha a grade do chefe, as casas `x`, e devolve as peças dela |
| `view.remove(peças)` | apaga essas |

A parede tem um corpo só por retângulo de `rooms.boxes`, e passa da sala: 400 pontos de cada lado, 200 em cima e embaixo. É o que se vê na janela em pé. A ordem, em `imagem.ordem`, de trás para a frente:

| 1 | 10 a 13 | 14 a 16 | 20 a 22 | 25 e 26 | 27 e 28 | 30 |
|---|---|---|---|---|---|---|
| Grande Forno | parede, beira, enfeite, tábua | porta, forninho, jarro, alavanca, achado | bicho, balsa, chefe | Moringa e golpe | tiro e aviso da chuva | água, brasa e espinho |

`scripts/controls.lua` é o único que pergunta ao motor o que se apertou, e é uma função só: `controls.read(perto)` devolve o `quer` do passo 4, e
`jogo.lua` a chama uma vez por passo, menos na espera. `perto(x, y)` diz se há ali algo em que bater: `jogo.lua` a dá. Tocar num bicho, jarro ou alavanca, de perto, é golpe; noutro lugar, é pulo.

`scripts/jogo.lua` liga tudo. A cada `passo`: lê o que a pessoa quer, move a balsa, a Moringa, o golpe, os bichos, o chefe e os tiros; vê o perigo, o que se encosta e se ela saiu da sala; e
move a câmera. O que não se adivinha:

- **`wait`** é uma pausa do jogo, `{time, act}`: enquanto ela dura, a Moringa fica parada no ar, e no fim `act` roda. Nenhuma regra espera por um efeito: o relógio é nosso, e por isso desligar
  tudo nas Opções não muda a partida. A pausa da pessoa para os dois, e eles seguem de onde estavam.

  | Quando | Escurece em | Espera |
  |---|---|---|
  | troca de sala | 0,22 | 0,24 |
  | caiu no perigo: volta ao último chão firme | 0,25 | 0,3 |
  | a brasa se apagou: volta ao último forninho | 0,4, depois de 0,7 parada | 0,7 e mais 0,5 |

  Depois de cada uma, clareia em 0,3.
- **Trocar de sala** monta a vizinha e devolve a velocidade que ela tinha. Quem sobe por um alçapão ganha um empurrão, 250 para cima, para não cair de volta.
- **O último chão firme** tem parede sob o pé e a 12 pontos de cada lado, sem perigo.
- **A câmera**, em `regras/camera.lua`, olha 26 pontos à frente e não sobe a cada pulo: só quando ela pisa em outra altura, ou cai. Quem a segura na beira da sala é o motor.
  `camera.new(x, y, lado)` devolve a câmera, `{x, y, look, floor}`, já no lugar, e se chama a cada sala montada. `camera.step(câmera, x, y, lado, no chão, dt)` a move e devolve `x, y`, que vão para a peça `olho`. `lado` é
  1 ou -1, e `x`, `y`, o pé dela. Ela fica 34 pontos acima do chão; do alvo, percorre por segundo 7 vezes a distância de lado e 5 a de altura, e o olhar à frente, 1,8. Pulo de mais de 68 a leva junto.
- **O fim** corre num relógio dele, `ending`, desde que o Fole cai: aos 1,4 o forno acende, aos 4,2 vem a tela. A vitória se guarda na hora; quem fecha o jogo antes do fim o vê ao voltar. A
  grade da sala só abre com ele. Ela se fecha quando a Moringa passa de três casas e meia da entrada, e é aí que a luta começa.
- **Mapa:** `chart.cells(mundo, vistas, x, y)` devolve uma lista, com uma entrada por tela de cada sala vista: `{house, piece, area, here, save}`. `house` é a casa da grade de 7 por 4, de 1 a 28, da esquerda para a direita e
  de cima para baixo. `piece`, de 0 a 80, é o desenho em base três: cima vale 27, direita 9, baixo 3 e esquerda 1, vezes 0 para parede, 1 para passagem e 2 para a mesma sala. `area` vai de 1 a 3, e é a fileira de
  `mapa.png`. `here` e `save` dizem se ela está ali, pelo `x`, `y` do pé, e se há forninho.

`scripts/hud.lua` é o único que escreve nas telas. Só manda o que mudou:

| Função | Quando `jogo.lua` a chama |
|---|---|
| `hud.open()` | ao começar: abre o placar |
| `hud.life(estado)` | toda vez que `life` ou `top` muda |
| `hud.boss(chefe)` | a cada passo da luta. Com `nil`, a vida dele some |
| `hud.tip(chave, ação, ação...)` | na primeira visita a uma sala com dica: seis segundos embaixo, com o nome das teclas em `{1}`, `{2}` |
| `hud.say(chave, segundos)` | porta aberta e partida guardada; 2,5 se não se diz |
| `hud.unsaved()` | não deu para guardar |
| `hud.step(dt)` | a cada passo, também na espera: apaga a linha de baixo na hora dela |
| `hud.found(nome)` | habilidade ou `cantaro`: abre a tela `achado` |
| `hud.again()` | na volta da pausa: escreve de novo a dica e o achado |
| `hud.map(estado, mundo, x, y)` | quando se pausa: enche o mapa |
| `hud.finish(estado, mundo)` | no fim: abre a tela `fim`, com a conta |

As dicas são de b1, b2, b3, c2, c4 e f3, na tabela `TIPS`.

**O que se guarda** é `{jogo = estado, acabou = estado.ended}`, no lugar que o menu comum lê. Guarda-se ao começar, ao encostar num forninho, ao vencer e ao ver o fim. Se não deu, a linha
de baixo diz `guardar.titulo` e `guardar.porque`, que são textos do Ateliê, por oito segundos.

**Confere:** ande de b1 a b3 e volte.

## 10. As telas e os textos

| Tela | Prende? | O que muda da do molde |
|---|---|---|
| `menu` | sim | a linha `guardada`, com o tempo e as salas; e o botão se chama `novo`, e não `jogar`, para `scripts/menu.lua` perguntar antes |
| `nova` | sim | é a pergunta "Começar de novo apaga a partida guardada?", com os botões `voltar` e `comecar`, que `comum/menu.lua` atende |
| `pausa` | sim | é o mapa: uma `grade` de 7 por 4, as três habilidades e a conta das salas |
| `achado` | sim | só desta demo: a figura, o nome e como se usa. `volta = "pausar"`, com o botão `pausar` |
| `fim` | sim | no lugar de **Jogar de novo**, `explorar`, que fecha a tela e deixa achar o que faltou |
| `placar` | não | as brasas, o botão **Mapa**, que se chama `pausar`, e embaixo a dica e a vida do chefe |

As peças que `hud.lua` e `scripts/menu.lua` mexem têm de ter estes nomes:

| Tela | Peças |
|---|---|
| `placar` | `brasa1` a `brasa6`, na caixa `canto`; `chefe`, a caixa da vida dele, e nela `fole1` a `fole12`; `rodape`, a caixa da linha de baixo, e nela `dica` |
| `achado` | `figura`, `nome`, `como` |
| `pausa` | `mapa`, a grade, em que entram e saem as imagens `m1`, `m2`...; `tem_duplo`, `tem_garra`, `tem_peso`; `vistas` |
| `fim` | `conta`, `achou` |
| `menu` e `nova` | `guardada`, `continuar`; e `pergunta` |

A caixa `canto` tem 440 de largura: seis brasas de 60 e os cinco vãos de 14 do motor pedem 430. Numa caixa estreita o motor as põe uma embaixo da outra.

Os textos do molde que sobram nos dois idiomas, e saem: `fim.de_novo`, `fim.detalhe`, `fim.ganhou`, `fim.perdeu` e `jogo.placar`.

`comum/pausa.lua` abre a pausa com **Esc**, **Start** ou o botão `pausar`, em qualquer momento, e fecha. O script da cena ouve cada aviso antes dele: por isso a função `pausa` de `jogo.lua` só enche o mapa, com
`hud.map`. O botão `pausar` não passa por `pausa()` nos outros scripts, só por `acionou`: `jogo.lua` ouve os dois. Ele atende também `explorar`, e `seguir` na tela `achado`, e fecha a tela ali mesmo, porque com ela aberta
não há `passo`.

O menu comum só deixa continuar o que não acabou. Aqui quem venceu também continua: `scripts/menu.lua`, que ouve depois dele, liga o botão outra vez. Partida estragada, ou de um jogo mais novo, não
abre, e **Jogo novo** pergunta antes de gravar por cima dela.

As dicas citam a tecla que a pessoa escolheu, por `opcao("teclas.pular")`, e se escrevem de novo na volta da pausa: as Opções podem ter mudado a tecla ou o idioma.

O menu não começa escurecido: a tela dele segura o jogo, e com uma tela assim aberta o escuro fica parado onde está. Quem clareia a cena do jogo, na entrada, é `comum/pausa.lua`.

**Confere:** `build/nucleo/idiomas demos/barro-e-brasa` diz se falta texto em algum idioma.

## 11. O percurso

Só aqui se sabe se cada pulo cabe. Não se escreve à mão: `testes/apoio/player.lua` joga no lugar de `controls.lua`, numa cópia do jogo, e [barro.py](../../testes/jogador/barro.py) anota o que ele aperta. Depois
grava as ordens em `testes/percurso.txt`:

```
python3 testes/jogador/barro.py build/testes/jogador/atelie_walk_test motor/fonts/NotoSans-Regular.ttf --refazer
```

**Quem joga** é um script que devolve uma tabela com `read`, como `controls.lua`. O caminho se escreve de cima para baixo, numa corrotina; cada `read` a retoma uma vez, e ela para em
`coroutine.yield(teclas)`, com as ações apertadas naquele passo: `{direita = true, pular = true}`. `read` faz três coisas com isso:

- diz `TECLAS direita pular`, com `dizer`, também quando não há nenhuma: `TECLAS`. Os nomes são os das ações: `esquerda`, `direita`, `baixo`, `pular` e `agir`;
- devolve o mesmo `quer` do passo 4: `way` é -1, 0 ou 1; `jump`, `strike` e `down` só valem no passo em que a tecla começa, e `held` é `pular` apertado;
- na primeira vez, escolhe a parte do caminho pela partida guardada: sem a garra, com ela, ou com o peso. São três, porque a corrotina morre quando se volta do menu e quando o jogo se fecha.

Ele vê o que a pessoa vê: o lugar e a velocidade da peça `heroi`, `no_chao`, `na_parede`, e as filhas de `sala`, pelo nome e pelos quadros. As suas funções: `go(9)` anda até a coluna 9 e bate em quem está na frente;
`leap(21, 7)` pula para a coluna 21, em cima da fileira 7, e usa o segundo pulo se preciso; `leave("direita")` sai da sala; `climb` sobe entre duas paredes; `smash` quebra o chão; `save` espera no forninho;
`fight` luta. Cada uma tem um limite de passos, e diz em que sala e casa parou.

Duas linhas mais, para `barro.py`:

- `TELA nome`: aqui entra o que `SCREENS`, no alto de `barro.py`, aperta nessa tela. `duplo`, `achado` e `fim` abrem sozinhas: o aviso vem antes, e as ordens entram no passo em que ele deixa de ser chamado. Uma troca de sala também o
  cala: diga `TELA achado` já na sala do achado. `sair` e `pausa` abrem ali mesmo, com Esc, e `reabrir` fecha o programa.
- `FOTO nome`: uma foto, seis quadros depois.

**`barro.py --refazer`** joga do começo, com as ordens que já tem e mais doze mil quadros de espera. Vira em ordens as linhas `TECLAS` até a primeira `TELA` nova, acrescenta as da tela e joga outra vez, até `fim`. Depois de uma tela,
quem joga precisa ficar parado uns dez passos, com `rest(10)`: enquanto ela se fecha, o que se aperta ainda não conta. Em `reabrir`, ele joga as ordens no jogo de verdade e compara as duas partidas guardadas.

Nada no jogo se sorteia: a semente da conferência não muda o percurso. Ele passa pelas quinze salas, e pega tudo, para as fotos terem as seis brasas. Ele achou uma alavanca fora de alcance e um sopro em dobro que não deixava pousar entre um e outro.

**Confere:** `python3 ferramentas/conferir.py demo demos/barro-e-brasa --fotos FOTOS`. Olhe as fotos, e de novo com `--tela 640x360` e `--tela 480x800`.

## 12. O que só esta demo prova

O mesmo `barro.py`, sem `--refazer`, prova o que a conferência comum não cobra:

- com todos os efeitos e sons desligados, o percurso acaba na mesma partida;
- joga-se só com o dedo, e só com o controle;
- o jogo pausa e volta também na troca de sala, na luta, com a brasa se apagando e entre a vitória e o fim;
- o fim aparece para quem corre para a saída e para quem fecha o jogo antes dele, e a grade do Fole só se abre com ele;
- partida estragada não some sem pergunta;
- **entradas ao acaso**: dezoito partidas, de nove pontos do jogo, em que se aperta qualquer coisa e se fecha o programa num passo qualquer. `testes/apoio/watch.lua` vigia: ninguém fica preso, fora do mapa ou
  sem comando, e o que se abre é o que se guardou. Quatro desses pontos são b5, c1, c3 e c5, a que o acaso não chega: a partida guardada é posta lá. Outras sementes: `--acaso 100 50` joga cinquenta, a partir da cem.

## 13. Os documentos

Reescreva o README, com as seções que a conferência pede: as regras, como jogar, testar, o que a linguagem precisou e os créditos. Só o que o jogo faz. E este, com o que você decidiu de outro jeito.
