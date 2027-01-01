# Como foi feito o truco

Passo a passo para refazer do zero, com o Ateliê compilado. As regras vieram antes da tela, e foram provadas sem ela.

## 1. As regras, a máquina e os testes delas

Em `regras/`, como o [README](README.md#as-regras-em-lua) conta: `rules.lua` não conhece nenhuma variante pelo nome, e cada variante é uma tabela num arquivo. A tela chama:

| Função | O que faz e devolve |
|---|---|
| `rules.new_game(variant, seed, machine_seed)` | a partida nova, com a primeira mão dada. As sementes são dois inteiros diferentes |
| `rules.next_hand(variant, state)` | dá a mão seguinte; só em `"scored"`. `true`, ou `nil` e o motivo |
| `rules.actions(variant, state)` | a lista do que quem está na vez pode: `{kind = "play", card = "4P"}`, e na mão de ferro `{kind = "play", place = 2}`; `{kind = "raise"}`, `{kind = "accept"}`, `{kind = "run"}`. As cartas vêm primeiro, na ordem da mão |
| `rules.apply(variant, state, action)` | faz uma dessas jogadas. `true`, ou `nil` e o motivo, e então nada muda |
| `rules.view(variant, state, player)` | o que esse jogador vê, e nada mais |
| `rules.strengths(variant, vira)` | `{["4P"] = 14, ...}`: acima de `#variant.order`, é manilha |
| `rules.team(player)` | 1 para os jogadores 1 e 3, 2 para 2 e 4 |
| `machine.choose(view, variant, level, seed)` | a jogada, do formato de `actions`, e a semente seguinte. `level` é um nome de `machine.order`, `{"easy", "normal", "hard"}` |

`machine.lua` devolve uma função que recebe as regras: `incluir("regras/machine.lua")(rules)`.

**A partida**, `state`, tem os campos que a tela lê:

- `score = {0, 0}`, os tentos das duplas; `turn`, de 1 a 4, ou nada quando a mão acabou; `first`, quem abriu a mão;
- `stage`: `"play"`, jogar; `"reply"`, responder a um pedido; `"last"`, jogar ou correr da mão de onze; `"scored"`, a mão acabou; `"over"`, a partida acabou;
- `hands[jogador]`, a lista das cartas; `vira`, a virada, ou nada no mineiro; `blind`, mão de ferro;
- `tricks`, uma por vaza: `{leader, plays = {{player, card}, ...}, winner, best}`. `winner` é a dupla, ou 0 no empate, e só existe na vaza fechada; `best` é quem jogou a
  maior carta;
- `worth`, quanto a mão vale; `level`, o lugar disso em `variant.stakes`; `asked`, o lugar do que se pediu; `caller`, quem pediu;
- `result = {team, points, why}`, com `team` 0 se ninguém marcou, e `why` `"tricks"` ou `"run"`;
- `seed` e `machine_seed`.

**A visão** tem `me`, `score`, `dealer`, `first`, `turn`, `stage`, `vira`, `tricks`, `level`, `worth`, `asked`, `raiser`, `caller`, `resume`, `closed`, `blind` e `result`, iguais aos da
partida; `counts`, quantas cartas cada um tem; `hand`, as de quem olha, e nada na mão de ferro; `partner`, as do parceiro, só na mão de onze; e `actions`, vazia fora da vez.

Em teste longo, chame `coroutine.yield()` a cada passo da partida: cada pedaço entre dois deles tem o teto de um milhão de instruções. Rode `build/nucleo/testar demos/truco`.

## 2. O resto da pasta

```
python3 ferramentas/novo.py "Truco" --demo mesa --em demos
```

A pasta já existia, com as regras: entrou só o que faltava. `comum/` não se muda. Apague `arte/palito.png`.

## 3. O baralho e as letras

Em `arte/baralho.py`, que o pôquer também usa:

- **Carta:** 132 por 184 pontos. O valor ocupa um terço da altura, no canto; embaixo, o naipe, de 90 pontos. Valete, dama e rei levam chapéu, flor e coroa. Quatro
  cores: paus verde, ouros laranja, copas vermelho, espadas azul. A folha tem uma linha por naipe e uma coluna por valor; o verso, de ondas, fica na quinta linha.
- **Letras:** a cena não escreve. Cada letra é um esqueleto de traços e arcos, engrossado com `line`, do pincel. São duas folhas, de 18 e de 36 pontos, brancas, e
  `arte/letras.lua` diz onde está cada uma e quanto ocupa. Os quatro naipes também são letras.
- **Foco:** quatro cantos amarelos de contorno escuro, no lugar dos do molde.
- **Peças brancas:** botão, placa, balão e disco de vaza. O script lhes dá a cor com `imagem.cor`.

Em `arte/pintar.py`, o fundo de madeira, o pano verde de 716 pontos e o disco da vaza. Rode-o, e escreva as fichas.

## 4. As peças da mesa

Em `scripts/cartas.lua`, igual no pôquer. `onde` é `{x, y, giro = 0, escala = 1, face, ordem = 1}`; `face` é `"As"` ou `"10c"`, e sem ela a carta mostra o verso.

| Função | O que faz |
|---|---|
| `cartas.nova(onde)` | cria a peça e devolve a mesma tabela, com `peca` a mais |
| `cartas.poe(carta, onde, segundos, espera)` | leva até lá; só anima o que mudou: lugar, giro, tamanho e face. Com `espera`, fica parada antes: é como se dá uma por vez |
| `cartas.imagem(nome, arquivo, x, y, ordem, cor)` | uma imagem qualquer; devolve a peça |
| `cartas.escreve(nome, frase, {x, y, altura, cor, lado, largura, ordem})` | junta as letras. `frase` é um texto, ou `"@chave"`, ou `"@chave|um|@outra"`, com o que entra nas chaves; o que não cabe em `largura` encolhe |
| `cartas.apaga(nome)` | tira o texto |
| `cartas.fundo(nome, arquivo, x, y, ordem, cor)`, `cartas.tira(nome)` | uma imagem com nome, que se move em vez de se repetir; `tira` leva também o texto do mesmo nome |
| `cartas.botao(nome, frase, x, y, cor, arquivo, largura)` | desenha, com 176 de largura e 60 de altura, e devolve o lugar para `mesa.lugares`: assim o botão recebe o foco das setas, como as cartas |
| `cartas.sem_botoes()`, `cartas.cala()` | tiram todos os botões, e todos os balões |
| `cartas.placa(nome, frase, x, y, cor, tinta)` | o nome de um jogador |
| `cartas.fala(nome, frase, x, y, lado, altura)` | o balão, de 190 por 82; `lado` `"direita"` e `altura` `"cima"` viram o bico |
| `cartas.espera(segundos)` | segura a mesa; um toque a encurta, passado 0,15 segundo |
| `cartas.passo(segundos)` | no lugar de `mesa.passo`; também escreve tudo de novo quando `jogo.lingua` muda |

A espera é contada aqui, e não por um movimento: com os efeitos desligados, ele acabaria na hora, e a vaza sumiria sem ninguém a ver.

## 5. A tela do jogo

Em `scripts/jogo.lua`. Tudo cabe num quadrado de 720 pontos, com o zero no meio e `y` para baixo: deitada, a janela sobra dos lados; em pé, em cima e embaixo.

**O que se guarda:** `{jogo, acabou, escolhas = {variante, pessoas, nivel}, placar = {0, 0}}`. `jogo` é a partida das regras; `placar`, as partidas que cada dupla ganhou.
`escolhas.pessoas` é 1, uma pessoa no lugar 1; 2, em dupla, nos lugares 1 e 3; 3, uma contra a outra, nos lugares 1 e 2.

**Onde fica cada coisa**, para os quatro lados a partir de quem olha:

| | Mão: meio, passo e tamanho | Carta jogada | Placa | Balão |
|---|---|---|---|---|
| embaixo | (16, 262), 132 ao lado, 0,94 | (0, 28) | (-268, 316) | (-200, 84) |
| à direita | (318, -78), 52 abaixo, deitada, 0,47 | (112, -61) | (270, 25) | (236, -32) |
| em cima | (0, -308), 52 ao lado, 0,47 | (0, -150) | (0, -244) | (-20, -178), bico para cima |
| à esquerda | (-318, -78), 52 abaixo, deitada, 0,47 | (-112, -61) | (-270, 25) | (-236, -32) |

A carta jogada tem 0,66 do tamanho. O monte fica em (180, -296), a virada, em (262, -296), e os botões, na linha de 125. Na mão de onze, as do parceiro vêm para (0, -130), com 0,68.

**As camadas**, em `imagem.ordem`: o pano em 0, os discos das vazas em 3, o monte em 4, a virada em 5, as placas em 7 e 8, as mãos de 11 a 13, as jogadas de 21 a 24, a que ganhou em 30, as
estrelas em 40, o aviso do meio em 45, os textos em 50, os botões em 60 e 61, os balões em 80 e 81, e o foco, da mesa, por cima de tudo.

**O caminho de uma jogada:**

1. `comeco` recupera a partida ou cria uma, com duas sementes de `sortear(0, 1e15)`, uma de cada vez. A partida nova dá as cartas em 0,25 segundo cada, uma a cada 0,07. A guardada aparece
   parada; se a mão tinha acabado, volta o aviso e **Próxima mão**, e se havia um pedido à espera, o balão de quem pediu.
2. `arruma` pergunta a `rules.view` o que `olho` vê, e põe cada carta no lugar, aberta ou fechada.
3. `escolhas` transforma `rules.actions` em lugares: as cartas da mão e os botões. **Pedir** fica no meio; em resposta a um pedido, **Aceitar**, **Correr** e o aumento, a 190 um do outro.
4. `joga` aplica a regra, conta no placar se a partida acabou, **guarda**, e só então mostra a fala, por 1 segundo, ou anda com a carta, em 0,28.
5. Se a vaza fechou, `fecha_vaza` espera 1,1 segundo, com a carta de `trick.best` a 1,25 do tamanho e as estrelas acesas, e leva as quatro para quem a jogou, em 0,3.
6. `continua` decide: a mão acabou, é a vez da máquina, é a da pessoa, ou é a de outra pessoa.
7. `pensa` manda à máquina só `rules.view` do jogador dela, a variante, o nível e a semente dela, por `mesa.pensa`. A função global `maquina` roda ao lado do jogo.
8. `acaba_mao` recolhe tudo e escreve quem fez quantos tentos. No fim da partida, a tela `fim` abre 0,8 segundo depois.

**Passar o aparelho.** `passa_a_vez` muda `olho` para quem recebe e liga `coberta`: a mesa gira, e a mão dele aparece de costas. Apaga as estrelas, que diriam quem tem manilha, e abre a
tela `passar`. O botão **Ver minhas cartas** desliga `coberta` na hora, em `acionou`, e não num `passo`: com a tela aberta, o motor não dá passos. As cartas se viram em 0,25 segundo.

## 6. As telas e os textos

`telas/nova.tela.toml` tem três listas, `variante`, `pessoas` e `nivel`, e os nomes vão em `menu.escolhas`, em `cenas/menu.cena.toml`. `placar.tela.toml` tem os tentos e a
pausa. `passar.tela.toml` fica por cima enquanto o aparelho muda de mão, com as cartas
viradas atrás, e tem `volta = "pausar"`: **Esc** pausa, e não mostra a mão de ninguém; **Pausa** é também um botão dela. Em `cenas/menu.cena.toml` entram o pano e sete cartas, em volta do menu. As caixas de
`placar.tela.toml` têm 270 de largura: com mais, tapariam a beira da mesa em 640x360. As de `fim.tela.toml`, 320: o resultado em cima e os botões embaixo. O nome do texto é montado: `jogo.pede_6` é o aumento que vale seis.

## 7. O som

Os do molde, e mais `carta`, `embaralhar`, `aviso` e `erro`, copiados de `arte/sons`, com a ficha. Apague `peca.wav`.

## 8. O teste da tela

`testes/apoio/motor.lua`, igual no pôquer, faz de conta que é o motor: guarda as peças numa tabela, acaba todo movimento no passo seguinte e, como o de verdade, não dá passos com uma
tela que prende aberta. `motor.difere(outro, ate)` compara o que aparece em dois motores, peça por peça. `motor.fecha()` larga a memória: quem abre centenas deles num teste precisa.

Com ele, `testes/tela.lua`:

- joga `scripts/jogo.lua` até o fim, com escolhas sorteadas, e a cada passo confere cada carta aberta e o que a máquina recebeu;
- ao passar o aparelho, abre a mesma partida com **outras cartas em todas as mãos**, e as duas telas têm de ser iguais. Assim cai tudo o que fale da mão: face, estrela, foco, ordem e tamanho;
- fecha e abre o jogo em qualquer passo, sorteado, e a partida tem de chegar ao fim.

Chame `coroutine.yield()` a cada cinco passos, e antes de abrir outro motor. Quebre de propósito: tire `sem_estrelas()` de `passa_a_vez`, e troque `if not coberta` por `if true` em
`arruma`. Os dois têm de cair.

`testes/jogador/card_demos.py`, na raiz do projeto, compara os quatro arquivos que o pôquer também usa, e diz qual mudou.

## 9. O percurso

Em `testes/percurso.txt`, duas partidas de paulista, no nível fácil. A primeira, de uma pessoa, vai por dedo, mouse, teclado e controle, com pausa no pedido e no fim da mão, e sai duas
vezes. A segunda é de duas pessoas, uma contra a outra, e de um pedido ao outro chega a doze numa mão só. Entre as duas, cada botão da pausa, da tela de passar e da do fim é apertado uma
vez, e a foto seguinte mostra o que ele fez. Rode `python3 ferramentas/conferir.py demo demos/truco --fotos FOTOS`, olhe as fotos, e de novo com `--tela 480x800` e com `--tela 640x360`.
