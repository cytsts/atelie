# 2048

Deslize as peças de uma mesa de quatro por quatro, junte as iguais e chegue à de 2048. É uma das [onze demos](../../docs/demos.md), e prova
peça que desliza, gesto e sorteio que se repete.

![A mesa no meio de uma partida, com os pontos e o recorde](../../docs/imagens/2048.jpg)

## As regras

- A partida começa com duas peças. Peça sorteada é 2 em nove de cada dez vezes, e 4 na outra.
- A cada lance, todas as peças andam para o mesmo lado, até encostar na parede ou em outra peça.
- Duas iguais que se encontram viram uma, com o dobro do valor, e esse valor entra nos pontos. Cada peça junta uma vez só por lance.
- Com três iguais na fila, junta o par mais perto da parede para onde se desliza.
- Depois do lance nasce uma peça numa casa vazia. Lance em que nada anda não vale, e não sorteia peça.
- Quem faz a peça de 2048 ganhou, e pode seguir jogando.
- Acaba quando a mesa enche e não há duas iguais encostadas.

O que nós decidimos:

- Desfazer volta até 50 lances, e pode ser usado também depois do fim.
- Ele devolve a mesa, os pontos, o recorde e o sorteio. Refazer o mesmo lance traz a mesma peça, e ponto desfeito não conta para o recorde.

## Como jogar

```
build/jogador/jogador demos/2048
```

| Para | Toque ou mouse | Teclado | Controle |
|---|---|---|---|
| deslizar a mesa | arrastar para o lado, em qualquer lugar fora dos botões | setas, ou **W** **A** **S** **D** | direcional, ou a alavanca |
| desfazer | no botão | **Backspace** | **B** |
| pausar | no botão | **Esc** | **Start** |

Na tela do fim, tudo se faz pelos botões dela, também desfazer. Ali, **Esc**, **Start** e **B** levam ao menu.

Cada gesto vale um lance, e vale assim que o dedo anda um pouco: não é preciso soltar. Quem joga depressa não espera: o lance seguinte apressa as peças que
ainda andam.

A partida e o recorde são guardados a cada lance: saia quando quiser, e volte em **Continuar**. **Jogar**, no menu, começa outra mesa, e o recorde fica.

**O nome na tela** está só em [telas/menu.tela.toml](telas/menu.tela.toml), para trocar num lugar. O da janela e o da pasta das partidas é o de
[projeto.toml](projeto.toml).

## Como está feito

| Arquivo | O que oferece |
|---|---|
| [regras/rules.lua](regras/rules.lua) | as regras, sem tela |
| [scripts/jogo.lua](scripts/jogo.lua) | a tela: ouve o gesto e as teclas, faz as peças andarem, guarda e diz como acabou |
| [arte/pintar.py](arte/pintar.py) | a mesa, as dezessete peças e os algarismos, pintados por programa |
| `telas/`, `idiomas/` | os botões e os textos |
| `comum/` | o menu, a pausa, a mesa e o pincel, iguais em todas as demos |

```lua
local game = rules.new_game(seed, best)                      -- best é o recorde de antes; sem ele, zero
local after, motion = rules.slide(game, "left")              -- ou "right", "up", "down"; recusado, devolve nil e o motivo
local before = rules.undo(after)                             -- sem lance guardado, devolve nil e o motivo
rules.legal_moves(game)                                      -- as direções que valem, em ordem
rules.is_over(game)
```

Toda função devolve outra partida, e a que recebeu continua como era. A partida é só número, sim ou não e lista, e por isso se grava:

| Campo | O que é |
|---|---|
| `cells` | as 16 casas, da esquerda para a direita e de cima para baixo; 0 é vazia |
| `score`, `best` | os pontos e o recorde |
| `won` | se a peça de 2048 já apareceu |
| `seed` | a semente do próximo sorteio |
| `past` | os lances que se podem desfazer |

Para a tela animar, `motion` diz o que aconteceu no lance:

| Campo | O que é |
|---|---|
| `moves` | cada peça que estava na mesa, também a parada: `{from, to, value}` |
| `merges` | cada peça que nasceu de duas: `{at, value, from = {casa, casa}}` |
| `born` | a peça sorteada: `{at, value}` |
| `points`, `won` | os pontos do lance, e se foi nele que o 2048 apareceu |

Só a primeira semente vem de fora. `rules.draw(seed, n)` devolve um inteiro de 1 a `n` e a semente seguinte, só com conta de inteiros, e com a
mesma semente responde sempre igual. A semente tem 52 bits porque o motor grava número como `double`: uma maior perderia o fim ao gravar.

## Testar

```
build/nucleo/testar demos/2048                    # todos, em 15 segundos
build/nucleo/testar demos/2048 --longos           # mil partidas inteiras, em um minuto
python3 ferramentas/conferir.py demo demos/2048   # tudo: também o percurso do menu ao fim, nos dois idiomas, e o pacote exportado
```

Os dois primeiros rodam [no mesmo script do jogo](../../docs/testar-o-jogo.md), com os tetos dele, sem placa de vídeo nem janela. O `ctest` roda os
primeiros; os demorados são à mão, depois de mexer aqui.

Em mil partidas sorteadas, depois de cada lance, a soma das peças na mesa é a das que foram sorteadas, e os pontos são os que aquelas peças
valem. As duas contas são do teste, e não das regras.

[testes/tela.lua](testes/tela.lua) joga com a tela de verdade e um jogador de mentira: o gesto, o lance pedido com as peças ainda andando, o
desfazer, o recorde, ganhar e seguir, e acabar. É ali que se prova a peça de 2048, longe demais para o percurso, que joga uma partida curta até a mesa encher.

## O que a linguagem precisou

**Foi fácil**

- Devolver dois valores: a partida e o movimento, o sorteio e a semente seguinte, ou `nil` e o motivo.
- As quatro direções são a mesma função com a lista das casas em outra ordem.
- Receber o sorteio como função, e o teste pôr outra por cima para anotar o que saiu.
- Função guardada numa variável: o lance pedido cedo demais é uma função que espera a vez.
- Inteiro de 64 bits que dá a volta sem erro: o sorteio é igual em toda máquina.

**Faltou**

- Valor que não muda. As partidas guardadas para desfazer são divididas entre uma partida e a seguinte, e só um teste garante que ninguém mexe nelas.
- Copiar e comparar tabelas: escritos à mão.
- Enumeração: a direção é um texto, e um erro de letra só aparece rodando.
- Constante dividida com outra linguagem: a distância entre as casas está no script e em `arte/pintar.py`, e só um comentário liga os dois.
- Um sorteio da linguagem que se possa guardar e voltar. O `math.random` esconde a semente, e desfazer precisa dela.

**Ficou feio**

- Contar a partir de 1: a casa da linha `i` e coluna `j` é `(i - 1) * 4 + j`.
- `nil` dentro de lista abre um buraco. Por isso casa vazia é 0, e só o comentário diz isso.

## Créditos

O jogo 2048 é de Gabriele Cirulli, de 2014, publicado com licença MIT. Dele só vieram as regras: o código foi escrito do zero para o Ateliê, também
com licença MIT. As cores e o desenho das peças são nossos, e saem de [arte/pintar.py](arte/pintar.py); os sons são os do Ateliê. Arte e sons são CC0, e cada
arquivo tem a sua ficha em [fichas.toml](fichas.toml).
