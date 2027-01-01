# Como foi feito o Pong

Passo a passo para refazer do zero, com o Ateliê compilado. As regras vieram antes da tela, e foram provadas sem ela.

Leia antes, no [README](README.md), "As regras", "Como jogar", "Contra a máquina" e "Como está feito": dizem como se joga, os campos da partida e os avisos de cada passo. Aqui está o que falta para escrever.

## 1. As regras

Crie a pasta `demos/pong` e escreva `regras/` antes de rodar `novo.py`: havendo regras nela, as do molde, que são de outro jogo, não entram. Em `regras/rules.lua` tudo é inteiro, em milésimos de ponto, numa quadra de 320 por 180 pontos, com `y` para
baixo, e um passo vale 1/60 de segundo. Nenhuma função mexe na partida que recebe.

| Medida | Vale | O que é |
|---|---|---|
| `BALL` | 2500 | metade do lado da bola |
| `PADDLE`, `THICK`, `FACE` | 16000, 4000, 12000 | metade da altura da raquete, a grossura, e a distância da frente dela ao fundo |
| `PADDLE_SPEED` | 4000 | o que a raquete anda por passo, no máximo |
| `START`, `GAIN`, `TOP` | 2500, 100, 5000 | o avanço da bola no saque, o que ganha a cada raquete, e o teto |
| `FLATTEST`, `STEEPEST` | 50, 1000 | o menor e o maior desvio, para cada mil de avanço |
| `PAUSE` | 60 | passos até o saque |

- **A ordem** de um lado é um número só, para se gravar. 0 é ficar parado. De 1 a 201 é a tecla: 101 mais a força, de -100, para cima, a 100. De 300 a 2100 é o dedo: 300 mais a altura, em décimos de ponto. Com os dois, vale a tecla.
- **A batida:** a raquete pega até `PADDLE + BALL` do meio dela. O desvio é `distância × STEEPEST / (PADDLE + BALL)`; se for menor que `FLATTEST`, vira `FLATTEST`, para o lado em que a bola já ia.
- **O voo:** dentro do passo, a bola para em cada coisa que há no caminho, a tabela, a frente da raquete e o fundo. Por isso não pula a raquete. Quando o meio dela passa do fundo por `BALL`, é ponto.
- **O saque** sai do meio, com desvio sorteado de 100 a 600, e depois se sorteia se sobe ou desce. Quem recebe o primeiro também é sorteado.
- Toda divisão corta para o lado do zero, e não para baixo: assim cada canto da quadra é o espelho do outro. O sorteio é este:

```lua
function rules.draw(seed, n)                                  -- um inteiro de 1 a n, e a semente seguinte, sempre de 52 bits
  seed = seed + 0x9E3779B97F4A7C15 & (1 << 52) - 1
  local mixed = (seed ~ seed >> 30) * 0xBF58476D1CE4E5B9
  mixed = (mixed ~ mixed >> 27) * 0x94D049BB133111EB
  return ((mixed ~ mixed >> 31) >> 1) % n + 1, seed
end
```

## 2. A máquina e a gravação

Em `regras/machine.lua`. A cada `delay` passos ela **primeiro** decide pelo que viu no olhar anterior, e **depois** guarda a bola de agora. A visão vem sempre como se ela estivesse à esquerda. Quando a bola passa a vir, sorteia um erro de -1000 a 1000, que vale até ela
voltar: a mira erra `erro × spread / 1000`, e mais na mesma conta em que a bola acelerou. Com a bola indo embora, volta ao meio; o fácil fica onde está.

| Nível | `delay` | `spread` | Para onde vai |
|---|---|---|---|
| `easy` | 24 | 20000 | a altura em que viu a bola |
| `medium` | 16 | 33000 | onde ela chega em linha reta |
| `hard` | 10 | 15000 | onde ela chega, com a tabela |

Em `regras/recording.lua` ficam a semente, os pontos e as ordens dos dois lados. Cada troca são seis letras, de um alfabeto de 64: duas da ordem da esquerda, duas da direita e duas de quantos passos durou. Com cem mil trocas a fita enche: `add` devolve `nil` e o
motivo, e daí em diante recusa tudo. O jogo segue, e o placar avisa. `replay` e `advance` repetem.

## 3. Os testes das regras

Em `testes/`: a ordem, a batida do meio e da beira, a bola que não atravessa a raquete em velocidade nenhuma, os quatro cantos iguais, a partida guardada no meio, os três níveis, e a gravação repetida passo a passo. Em teste comprido,
`coroutine.yield()` a cada volta: o teto de instruções recomeça. Rode `build/nucleo/testar demos/pong`.

## 4. O resto da pasta

```
python3 ferramentas/novo.py "Pong" --demo acao --em demos
```

A pasta já existe, com as regras: entra só o que falta. Apague o que é do jogo do molde: `mapas/`, `scripts/heroi.lua`, `scripts/moeda.lua`, as imagens de `arte/`,
`arte/heroi.quadros.toml`, os sons `moeda.wav` e `pulo.wav`, as fichas de tudo isso em `fichas.toml`, e, nos dois idiomas, `jogo.placar` e `menu.nome`. `comum/` não se muda. O molde de ação não traz a tela `nova`, e você a escreve.

Já aqui o menu abre; a partida, só depois do passo 9.

## 5. O nome e as ações, em `projeto.toml`

O nome da tela fica só em `nome`, que é `"Raquetes"`. Em `telas/menu.tela.toml` o título fica vazio, e `scripts/titulo.lua`, numa peça da cena do menu, lê o arquivo e o escreve ali.

`pontos_por_metro` é 100. Cada lado tem duas ações suas: `acoes.sobe_esquerda = ["K_W"]`, `desce_esquerda`, com **S**, e `sobe_direita` e `desce_direita`, com as setas, o
direcional e a alavanca, que se escreve `"GPAD_LY+"` e `"GPAD_LY-"`.

## 6. A arte

Em `arte/pintar.py`. Quatro pontos da cena valem um das regras: a quadra tem 1280 por 720.

| Imagem | Tamanho | O que é |
|---|---|---|
| `quadra.png` | 1324 por 764 | oito faixas de azul-petróleo, linha do meio tracejada, círculo, e uma tabela de madeira em cima e outra embaixo |
| `raquete-1.png`, `raquete-2.png` | 28 por 140 | coral e amarela, de canto redondo, com a sombra |
| `bola.png` | 32 por 32 | creme, com um brilho |
| `anel.png` | 128 por 128 | um anel branco, que a cena colore na batida |
| `plateia.png` | 1330 por 500 | fileiras de cabeças que somem no escuro; aparece só na janela em pé |
| `seta.png` | 60 por 44 | para onde a bola vai sair |
| `luz.png` | 240 por 12 | a tabela acesa onde a bola bate |
| `numeros.png` | 1000 por 140 | dez casas de 100, com os algarismos em traço redondo |
| `fundo.png` | 160 por 96 | quase preto, mais claro no meio; a cena o estica |

Rode `python3 arte/pintar.py`.

## 7. As cenas

Em `menu` e em `jogo`, a câmera tem `altura = 890`, `largura = 1330`, `livre = true`, e fica em `[0, -50]`: cabe a quadra inteira, com uma faixa em cima para os nomes. Há o fundo e a
quadra, no zero, e a plateia em `y = -760` e, girada, em `660`. As outras peças o script cria.

## 8. O que a tela lê e chama

| Função | |
|---|---|
| `rules.new_game(semente, pontos)`, `rules.restore(tabela)` | a partida nova, e a guardada; a que não serve volta `nil` |
| `rules.order(dedo, tecla)` | `dedo` em pontos das regras, de 0 a 180, ou `nil`; `tecla` de -1, para cima, a 1 |
| `rules.step(partida, esquerda, direita)` | a partida depois, e os avisos: `{kind, side, x, y}`, com `kind` `serve`, `wall`, `paddle`, `point` ou `over` |
| `rules.view(partida, 2)`, `machine.new(nivel, semente)`, `machine.play(memoria, visao)` | a máquina: `play` devolve a memória seguinte e a ordem dela |
| `machine.order`, `machine.restore(tabela)`, `rules.pace(batidas)` | os nomes dos três níveis, do fácil ao difícil; a memória guardada; e quanto a bola anda por passo depois de tantas batidas |
| `recording.new(semente, pontos)`, `add(fita, esquerda, direita)`, `save`, `open` | a gravação, com as duas ordens de cada passo |

Da partida, a tela lê `ball`, com `x` e `y`, `paddles`, `score`, `wait`, `receiver`, `hits` e `winner`. Lugar das regras em milésimos de ponto: na cena é `x / 250 - 640` e `y / 250 - 360`.

A semente não se escolhe na tela: `sortear(0, 1000000000000000)`, uma vez para a partida e a gravação, que usam a mesma, e outra para a máquina.

Guarda-se `{jogo = {partida, maquina, fita, maior}, acabou, escolhas, fim}`: `maior` é a troca mais longa, e `fim`, o placar, para o teste. Guarda-se ao abrir, em cada ponto, também no último, antes da tela do fim, e em
cada pausa.

## 9. A tela do jogo

Em `scripts/jogo.lua`, com uma função para cada coisa:

1. `comeco` recupera a partida, a memória da máquina e a gravação, ou começa com `escolhas`. Lê os quatro sons do disco, tocando-os sem volume.
2. `le_dedos` dá a cada dedo um lado, do toque até soltar. O mouse apertado também chega como dedo, no lugar do cursor, e em dois é sempre da direita. Há mouse se `cursor` já respondeu sem dedo nenhum. Por seis
   passos depois de soltar, `cima` e `baixo` não contam: são o fim do arrasto.
3. `ordem(lado)` junta tecla, dedo e mouse e chama `rules.order`. Contra a máquina, as teclas dos dois lados servem a você. Tecla segurada anda enquanto está apertada, e nada entra em fila: cada passo lê o que há agora.
4. `passo`, sessenta vezes por segundo: as duas ordens, `rules.step`, `recording.add`, e uma função de `acontece` para cada aviso. Depois `mostra` põe tudo no lugar.
5. `acontece.paddle` toca o som, empurra **a imagem** da raquete de 6 a 14 pontos em 0,03 segundo, que volta em 0,16, abre um anel por 0,34 e levanta poeira. A imagem é filha da peça que as regras movem.
   `acontece.point` acende o número, treme a tela e guarda.
6. O rastro são nove bolas mais claras, nos nove lugares de antes. Ele e o anel somem com a opção da poeira ou com o movimento reduzido.
7. `guarda` chama `salvar.guarda`, de `comum/partida.lua`, a cada ponto e na pausa. `pausa()` guarda também e, com a bola no ar, pede sessenta passos parados para a volta, com a seta acesa. O mesmo ao reabrir. Com a partida ganha, não faz nada. **Esc** e **Start** chamam essa função; o botão não, e por isso
   `acionou("pausar")` a chama. Abrir a tela é com `comum/pausa.lua`, que também atende os outros botões: [docs/demos.md](../../docs/demos.md), em "Nomes de botão que o molde atende".
8. Cinquenta passos depois do último ponto, `acaba` abre a tela `fim`.

## 10. As telas e os textos

| Tela | O que tem |
|---|---|
| `nova` | três listas: `adversario`, `nivel`, que começa no fácil, e `pontos`, com 3, 7 e 11, que começa no 7. O nome delas vai também em `menu.escolhas`, na cena do menu |
| `placar`, que não prende | uma caixa em linha, em cima, de 1660 e sem moldura: o nome de um lado, até quantos pontos, o do outro, em letra menor, e a pausa. Se a partida não pôde ser guardada, o texto `sem-guardar` toma o lugar do do meio. Os números do placar são arte, na quadra |
| `fim` | em cima, numa caixa de 600, quem ganhou, no tamanho de título, o placar e a troca mais longa. Embaixo, numa de 400, `de-novo` e `menu`. Assim a quadra fica à vista em pé |

Contra a máquina o fim diz "Você ganhou!" ou "A máquina ganhou"; em dois, que lado ganhou. O nome de cada lado, em dois, são as teclas dele. Os textos estão em `idiomas/`, em português e em inglês. Nos dois, `efeitos.poeira` e `efeitos.crescer` trocam o nome dessas
opções pelo que elas desligam aqui.

## 11. O som

De `arte/sons`, com a ficha de cada um em `fichas.toml`:

| Som | Quando |
|---|---|
| `pancada` | a raquete bate; o volume vai de 0,76, na primeira batida, a 1, na bola mais rápida |
| `peca` | a bola bate na tabela, com volume 0,55 |
| `acerto` | ponto, menos o último |
| `erro` | ponto da máquina, menos o último |
| `vitoria`, `derrota` | abre a tela do fim; `derrota` só contra a máquina |
| `escolher`, `clique` | nos menus, e é `comum/` que os toca |

## 12. O teste da tela

Como se faz o motor de mentira está em [docs/demos.md](../../docs/demos.md), em "Testar a tela sem janela". O daqui é `testes/apoio/motor.lua`, o mesmo arquivo do dominó, com vários dedos e o mouse. Com ele, `testes/tela.lua` confere quem manda em cada raquete e joga dez partidas ao acaso, pausando, saindo e reabrindo; no fim de cada uma, a gravação
repetida tem de dar a mesma partida. Ao acaso quase não há troca: por isso mais uma partida, com os jogadores de `testes/apoio/common.lua` no lugar dos dedos, conta os passos da tela e os da gravação. Num laço comprido, `coroutine.yield()` a cada volta: o teto de instruções recomeça.

`testes/textos.lua` põe em cada tela o texto mais comprido que ela pode mostrar, nos dois idiomas, e mede com `testes/apoio/letra.lua`, que tem a largura de cada letra da fonte do Ateliê, em milésimos da altura: a letra comum tem 30, o título, 54, e a menor, 23. Cai se uma palavra não cabe na
linha, se até quatro letras sobram na última, se o texto de um botão não cabe, se o que está em cima da quadra passa da altura do botão, ou se uma chave não apareceu em tela nenhuma.

## 13. O percurso

Em `testes/percurso.txt`. A semente é de `ferramentas/demo.py`, que abre o jogo com `--semente 7`: dela sai o que `sortear` responde, e a partida é sempre a mesma: joga-se olhando as fotos, e acerta-se quantos passos cada tecla fica apertada. Rode
`python3 ferramentas/conferir.py demo demos/pong --fotos FOTOS`, e de novo com `--tela 480x800` e `--tela 640x360`, e olhe todas. Nesses outros tamanhos o dedo só vale na quadra: veja "O percurso noutro tamanho de tela", em [docs/demos.md](../../docs/demos.md).

A partida que ele guarda, `automatico.partida.toml`, vai para `testes/partidas/percurso.partida.toml`. `testes/recording.lua` repete a gravação que há nela e confere o placar.

## 14. Os dois documentos

Escreva o `README.md`, que diz como se joga, as regras e o que a linguagem precisou, e este `COMO-FOI-FEITO.md`: os do molde falam de outro jogo, e a conferência os recusa.
