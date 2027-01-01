# Como foi feito o jogo da velha

Passo a passo para refazer do zero, com o Ateliê compilado. As regras vieram antes da tela, e foram provadas sem ela.

## 1. As regras

Em `regras/rules.lua`, uma tabela de funções que recebem um estado e devolvem outro, sem mexer no que receberam.

- O estado: `{cells = {0, 0, 0, 0, 0, 0, 0, 0, 0}, turn = 1, moves = {}}`. As casas vão de 1 a 9; 1 é o xis, 2 é a bola, 0 é vazia.
- `new_game(first)`, `legal_moves(game)`, `play(game, cell)`, `undo(game)`.
- `result(game)`: nada, `{winner = 1, line = {1, 5, 9}}` ou `{winner = 0}`.
- `new_score()` dá o placar, `{wins = {0, 0}, draws = 0, first = 1}`: vitórias do xis e da bola, velhas, e quem começa a próxima.
- `add_result(score, game)` devolve o placar com a partida somada, e com `first` trocado: quem começa se alterna, ganhe quem ganhar.

Lance que não pode devolve `nil` e o motivo.

## 2. A máquina

Em `regras/machine.lua`, três coisas:

- `machine.levels = {easy = 9, medium = 81, hard = 6045}`: o limite de contas de cada nível. Uma conta é uma posição distinta: a que se alcança por dois caminhos conta uma vez.
- `machine.best_moves(game, limite)`: a lista dos melhores lances, todos de igual valor, e quantas contas fez.
- `machine.choose(game, limite, sorteio)`: um deles. `sorteio(n)` vem de fora e devolve um inteiro de 1 a `n`; com a partida acabada, a resposta é `nil`.

**A profundidade se escolhe antes da busca**, e não se corta a busca no meio: assim todos os lances são olhados até a mesma distância. É a função `depth_for`. Com `v` casas vazias,
as posições a `d` lances daqui são no máximo as do lance de antes vezes `v - d + 1`, divididas por `(d + 1) // 2`, porque a ordem das marcas de um mesmo lado não muda a posição. Da mesa
vazia: 9, 72, 252, e assim por diante. Somam-se as distâncias enquanto a soma cabe no limite. Por isso 9 é um lance à frente, 81 são dois, e 6.045 é a soma toda, a partida inteira.

A busca olha todos os lances, as respostas a cada um, e assim por diante até essa profundidade, e guarda o valor de cada posição já vista. Quem fecha a linha ganha 10, mais os
lances que ainda faltavam olhar: ganhar cedo vale mais que ganhar tarde. O valor para um lado é o do outro com o sinal trocado, e onde a busca para sem linha vale 0. Cada lado é um
número de nove bits, para não copiar a mesa a cada conta.

## 3. Os testes das regras

Em `testes/rules.lua` e `testes/machine.lua`. Os que mais valem: percorrer as 255.168 partidas possíveis e contar quem ganha, e pôr a difícil contra todos os
lances do outro lado, começando e jogando depois.

Cada chamada de script tem um teto de um milhão de instruções, e esses dois passam dele: caem com "passou de 1000000 instruções". Chame `coroutine.yield()` de tempos em
tempos, no primeiro a cada 200 posições novas, no segundo a cada lance da máquina: ali o teto recomeça. É o [teste comprido](../../docs/testar-o-jogo.md#escrever-um-teste).

Rode `build/nucleo/testar demos/jogo-da-velha`.

## 4. O resto da pasta

```
python3 ferramentas/novo.py "Jogo da velha" --demo mesa --em demos
```

A pasta já existia, com as regras: entrou só o que faltava, com menu, pausa, opções, telas, dois idiomas e sons. `comum/` não se muda.
O menu já abre. A partida, só depois do passo 6: até lá o script é o do molde, e procura as regras dele, `regras/jogo.lua`.

## 5. A arte

Em `arte/pintar.py`, troque o palito do molde por cinco imagens:

| Imagem | Tamanho | O que é |
|---|---|---|
| `tabuleiro.png` | 620 por 620 | papel creme, de canto redondo, com nove casas de 180 e 14 de espaço entre elas |
| `xis.png` | 150 por 150 | dois traços grossos, vermelhos, com uma sombra da mesma cor embaixo |
| `bola.png` | 150 por 150 | um anel azul-petróleo, com a mesma sombra |
| `casa-da-linha.png` | 180 por 180 | a casa acesa, amarela |
| `fundo.png` | 256 por 256 | azul escuro, mais claro no meio; a cena o estica |

O palito do molde sai de três lugares de uma vez: o arquivo `arte/palito.png`, a ficha dele em `fichas.toml` e as dez peças que enfeitam o menu, de `[palito-1]` a
`[palito-10]`, em `cenas/menu.cena.toml`. Se elas ficam, o menu mostra quadrados cor-de-rosa, o jogo diz
"arte/palito.png: não consegui abrir a imagem", e a conferência o recusa.

Rode `python3 arte/pintar.py` na pasta da demo e escreva em `fichas.toml` a ficha das quatro que são novas; a de `fundo.png` já veio.

## 6. A tela do jogo

Em `scripts/jogo.lua`, com as funções do molde:

1. `comeco` recupera a partida. Se ainda não há placar, cria um, e começa quem se escolheu no menu. Põe o tabuleiro no meio e as marcas que já havia, cada casa a 194
   pontos da outra, e deixa o foco no meio. A ordem das camadas, de baixo para cima, vai em `imagem.ordem`: o tabuleiro em 0, a casa acesa em 1, as marcas em 2. O foco é da mesa, e fica
   por cima de tudo.
2. `lugares` diz à mesa as nove casas, cada uma de 180 por 180, ou nenhuma, se a partida acabou. Casa ocupada também é lugar: escolhê-la só toca o som de erro.
3. `joga` aplica a regra, soma no placar se acabou, **guarda**, com `salvar.guarda`, de `comum/partida.lua`, cria a marca fora da tela e a faz deslizar até a casa em 0,4 segundo: o xis vem de
   1.360 pontos à esquerda do meio, a bola, de 1.360 à direita, na altura do meio. Mais perto, ela apareceria já dentro de uma janela muito larga.
4. `continua`, quando ela chega: se acabou, `acaba`; se é a vez da máquina, `mesa.pensa` chama `maquina` ao lado do jogo; senão, espera a pessoa.
5. `acaba` acende as três casas, e as marcas delas crescem de 0,8 a 1 em meio segundo, com a curva `mola`; as outras ficam com 0,3 de opacidade, em 0,3 segundo. Quando isso acaba,
   abre a tela `fim`, que fica nos cantos e deixa ver a linha. A tela para o jogo: aberta antes, o
   movimento ficaria no meio. Ao acabar, toca `vitoria.wav`; `derrota.wav`, se quem ganhou foi a máquina; e `voltar.wav`, se deu velha. Na tela `fim`, `resultado` diz quem ganhou, `detalhe`, as
   vitórias de cada lado, com o texto de `pontos` do placar, e `velhas`, as velhas, ou, no lugar delas, `sem-guardar`, se a partida não pôde ser guardada.
6. `desfaz` leva a marca para fora, em 0,35 segundo, e a apaga; contra a máquina, as duas, e toca `voltar.wav`. Não se desfaz com a partida acabada, nem sem lance seu na mesa.

## 7. As telas e os textos

`telas/nova.tela.toml` é a do molde, sem mudança; `telas/placar.tela.toml` e `telas/fim.tela.toml` ganham uma linha de texto, `velhas`, na do fim com `lado = "centro"`. Em `idiomas/`, troque os textos de `nova.`, `jogo.` e `fim.`, em português e em inglês. O nome
do texto diz a quem ele serve: `maquina` é contra a máquina, `pessoa`, contra outra pessoa; 1 é o xis, 2 é a bola. Estes não vêm no molde:

| Nome | O que diz |
|---|---|
| `jogo.vez_maquina_1`, `jogo.vez_maquina_2`, `jogo.vez_pessoa_1`, `jogo.vez_pessoa_2` | de quem é a vez |
| `jogo.velhas` | `"Velhas: {1}"`, com a conta no lugar do `{1}` |
| `fim.maquina_1`, `fim.maquina_2`, `fim.pessoa_1`, `fim.pessoa_2` | quem ganhou: "Você ganhou!", "Você perdeu", "O xis ganhou!", "A bola ganhou!" |
| `fim.velha` | "Deu velha" |

Apague os do molde que ficaram sem uso: `jogo.vez_voce`, `jogo.vez_maquina`, `jogo.vez_um`, `jogo.vez_dois`, `fim.ganhou`, `fim.perdeu`, `fim.ganhou_um` e `fim.ganhou_dois`. Em inglês,
`menu.nome` vem com o nome em português: troque-o.

## 8. O som

Os do molde, e mais `erro.wav`, copiado de `arte/sons`, com a ficha.

## 9. O percurso

Em `testes/percurso.txt`: escolher o nível fácil, jogar com o dedo, desfazer, jogar com o mouse, pausar pelo controle, **sair**, continuar e ganhar. Os lugares são os de uma janela de 1280 por
720, com o meio da mesa em `640 360`: a casa 5 é `toca 640 360`, e a 1, 194 pontos acima e à esquerda, `446 166`. A tela `nova` abre com o foco em **Jogar**, abaixo das
listas: `aperta cima cima` sobe até a lista dos níveis, que vem no médio; `botao GPAD_UP GPAD_A` sobe uma linha e a marca; e `aperta baixo`, repetido, volta a **Jogar**.

Rode `python3 ferramentas/conferir.py demo demos/jogo-da-velha --fotos FOTOS`, olhe as fotos, e de novo com `--tela 480x800` e `--tela 640x360`.
