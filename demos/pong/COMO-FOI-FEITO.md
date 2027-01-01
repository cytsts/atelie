# Como foi feito o Pong

Passo a passo para refazer do zero, com o Ateliê compilado. As regras vieram antes da tela, e foram provadas sem ela.

## 1. As regras

Em `regras/rules.lua`. Tudo é inteiro, em milésimos de ponto, numa quadra de 320 por 180 pontos, e um passo vale 1/60 de segundo.

- `new_game(semente, pontos)` dá a partida; `step(partida, esquerda, direita)` devolve a partida depois e a lista do que houve: `serve`, `wall`, `paddle`, `point`, `over`.
- `order(dedo, tecla)` faz de um lugar, ou de uma força de -1 a 1, a ordem de um lado: um número só, para se gravar.
- `view(partida, lado)` é o que a máquina vê, e `restore` confere a partida guardada.

As medidas estão no começo do arquivo. A bola não pula a raquete: dentro do passo, ela para em cada coisa que há no caminho.

## 2. A máquina e a gravação

`regras/machine.lua` olha a bola de tempos em tempos e age sobre o que viu antes, com um erro sorteado. `regras/recording.lua` guarda a semente e as ordens dos dois lados,
seis letras a cada troca, e as repete.

## 3. Os testes das regras

Em `testes/`. Rode `build/nucleo/testar demos/pong`.

## 4. O resto da pasta

```
python3 ferramentas/novo.py "Pong" --demo acao --em demos
```

A pasta já existia, com as regras: entrou só o que faltava. Apague o que é do jogo do molde: `mapas/`, `scripts/heroi.lua`, `scripts/moeda.lua`, as imagens de `arte/`,
`arte/heroi.quadros.toml`, e os sons `moeda.wav` e `pulo.wav`. `comum/` não se muda.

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

Guarda-se `{jogo = {partida, maquina, fita, maior}, acabou, escolhas, fim}`: `maior` é a troca mais longa, e `fim`, o placar, para o teste. Guarda-se ao abrir, em cada ponto, também no último, antes da tela do fim, e em
cada pausa.

## 9. A tela do jogo

Em `scripts/jogo.lua`, com uma função para cada coisa:

1. `comeco` recupera a partida, a memória da máquina e a gravação, ou começa com `escolhas`. Lê os quatro sons do disco, tocando-os sem volume.
2. `le_dedos` dá a cada dedo um lado, do toque até soltar. O mouse apertado também chega como dedo, no lugar do cursor, e em dois é sempre da direita. Há mouse se `cursor` já respondeu sem dedo nenhum. Por seis
   passos depois de soltar, `cima` e `baixo` não contam: são o fim do arrasto.
3. `ordem(lado)` junta tecla, dedo e mouse e chama `rules.order`. Contra a máquina, as teclas dos dois lados servem a você.
4. `passo`, sessenta vezes por segundo: as duas ordens, `rules.step`, `recording.add`, e uma função de `acontece` para cada aviso. Depois `mostra` põe tudo no lugar.
5. `acontece.paddle` toca o som, empurra **a imagem** da raquete de 6 a 14 pontos em 0,03 segundo, que volta em 0,16, abre um anel por 0,34 e levanta poeira. A imagem é filha da peça que as regras movem.
   `acontece.point` acende o número, treme a tela e guarda.
6. O rastro são nove bolas mais claras, nos nove lugares de antes. Ele e o anel somem com a opção da poeira ou com o movimento reduzido.
7. `pausa` guarda também, e pede sessenta passos parados para a volta, com a seta acesa. O mesmo ao reabrir.
8. Cinquenta passos depois do último ponto, `acaba` abre a tela `fim`.

## 10. As telas e os textos

`telas/nova.tela.toml` tem três listas: `adversario`, `nivel` e `pontos`. O nome delas vai também em `menu.escolhas`, na cena do menu. `telas/placar.tela.toml` é uma linha em cima: o nome de um lado, até
quantos pontos, o do outro e a pausa. `telas/fim.tela.toml` tem o resultado em cima e os botões embaixo, para a quadra ficar à vista em pé. Os textos estão em `idiomas/`, em português e em inglês.

## 11. O som

De `arte/sons`: `pancada` na raquete, `peca` na tabela, `acerto` e `erro` no ponto, e os do molde. A ficha de cada um vai em `fichas.toml`.

## 12. O teste da tela

`testes/apoio/motor.lua` é um motor de mentira, igual ao do dominó. Com ele, `testes/tela.lua` confere quem manda em cada raquete e joga dez partidas ao acaso, pausando, saindo e reabrindo; no fim de cada uma, a gravação
repetida tem de dar a mesma partida. Ao acaso quase não há troca: por isso mais uma partida, com os jogadores de `testes/apoio/common.lua` no lugar dos dedos, conta os passos da tela e os da gravação. Num laço comprido, `coroutine.yield()` a cada volta: o teto de instruções recomeça.

## 13. O percurso

Em `testes/percurso.txt`. Com a semente da conferência a partida é sempre a mesma: joga-se olhando as fotos, e acerta-se quantos passos cada tecla fica apertada. Rode
`python3 ferramentas/conferir.py demo demos/pong --fotos FOTOS`, e de novo com `--tela 480x800` e `--tela 640x360`, e olhe todas.

A partida que ele guarda, `automatico.partida.toml`, vai para `testes/partidas/percurso.partida.toml`. `testes/recording.lua` repete a gravação que há nela e confere o placar.
