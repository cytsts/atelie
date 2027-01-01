# Como foi feito o xadrez

Passo a passo para refazer do zero, com o Ateliê compilado. As regras vieram antes da tela, e foram provadas sem ela. As [damas](../damas/COMO-FOI-FEITO.md) vieram antes, e o
tabuleiro é o delas.

## 1. As regras e a máquina

Em `regras/board.lua`, `regras/notation.lua` e `regras/machine.lua`. O [README](README.md) diz cada regra e como se chamam as funções. A casa é um número, com a1 em 22, e um
lance é um número só.

## 2. O resto da pasta

```
python3 ferramentas/novo.py "Xadrez" --demo mesa --em demos
```

A pasta já existia, com as regras: entrou só o que faltava, com menu, pausa, opções, telas, dois idiomas e sons. `comum/` não se muda.

Copie das damas, sem mudar, `scripts/tabuleiro.lua` e `arte/tabuleiro.py`.

## 3. A arte

Em `arte/pintar.py`. Cada peça é uma lista de formas: `both` faz as duas metades iguais, `smooth` passa uma curva pelos pontos, e `foot` é o pé, o mesmo em todas. `piece` pinta
primeiro o contorno de todas, depois a sombra e, por cima, a face um pouco mais estreita: é o que dá volume.

| Imagem | Na cena | O que é |
|---|---|---|
| `tabuleiro.png`, `tabuleiro-virado.png` | 688 por 688 | casas de 80, claras e azuis, com a1 escura, e a beira com letras e números |
| `peao`, `cavalo`, `bispo`, `torre`, `dama`, `rei`, com `-branco` e `-preto` | 80 por 80 | as peças; a dama tem cinco pontas com bolas, e o rei, dois lóbulos largos e a cruz |
| `pode.png`, `escolhida.png`, `tomada.png` | 80 por 80 | a beira da casa: verde, laranja e vermelha |
| `destino.png`, `ultimo.png`, `xeque.png` | 80 por 80 | a bolinha, a casa amarelada do último lance, e a avermelhada do rei |

Apague `palito.png`, rode `python3 arte/pintar.py` e escreva a ficha de cada uma em `fichas.toml`.

## 4. A tela do jogo

Em `scripts/jogo.lua`, com as funções do molde:

1. `comeco` recupera a partida com `Chess.load`, ou começa uma: as brancas são de quem se escolheu e, dali em diante, de um de cada vez.
2. `marca` pede os lances às regras: sem peça escolhida, marca as que podem jogar; com ela, para onde vai e o que toma; e sempre o rei em xeque.
3. `vai` joga o lance que para naquela casa. Se são vários, é promoção: guarda em `jogo.virando` qual peão espera, e `passo` abre a tela `promocao`.
   `vira_em` escolhe entre eles. Como está guardado, sair na pergunta e voltar mostra a mesma pergunta.
4. `joga` aplica a regra, escreve o lance, soma no placar se acabou, **guarda**, e anima: a peça, a tomada, a torre no roque e, na chegada, a peça nova.
5. `continua` confere as peças e as marcas. Se é a vez da máquina, `pede` chama `maquina` ao lado, com `mesa.pensa`: o quadro não trava, e os pontos do texto andam.
6. `desfaz` volta um lance, ou dois contra a máquina. Se ela ainda pensa, `para` joga fora a conta, e volta só o da pessoa.
7. `escritos` põe cada lance na língua da pessoa: `Nf3` vira `@lance.n`, que em português é `C`.

## 5. A partida em texto

Escrever ou ler um PGN comprido passa do teto de uma chamada. Por isso há um `trabalho`, e `passo` faz vinte lances dele por vez. `abre_texto` escreve o PGN e, quando acaba,
abre a tela `partida`; `guarda_texto` o grava no espaço 1; `abre_outra` lê um texto, PGN ou FEN, escreve de novo os lances e troca a partida da mesa.

Em `partidas/abrir.txt` vai uma partida pequena de exemplo, em que se pode tomar de passagem.

## 6. As telas e os textos

- `telas/placar.tela.toml`: à esquerda, a vez, as vitórias e o recado; à direita, os lances, com o último à vista; embaixo, desfazer e pausa.
- `telas/promocao.tela.toml`: uma fileira com quatro peças; o script troca a cor delas.
- `telas/partida.tela.toml`: a posição, todos os lances, e os botões de guardar e abrir.
- `telas/pausa.tela.toml` ganha `virar` e `texto`, e `telas/fim.tela.toml`, `motivo`, com os botões numa caixa própria, embaixo.
- Em `promocao` e `partida`, `volta = "pausar"` e um botão `pausar`: **Esc** e **Start** pausam ali também, e não decidem nada. Em `fim` vai só o botão.
- Em `cenas/menu.cena.toml`, o tabuleiro e as peças no lugar do começo, atrás do menu.

## 7. O som

Os do molde, e mais `captura.wav`, `poder.wav`, `erro.wav` e `aviso.wav`, para o xeque, copiados de `arte/sons`, com a ficha.

## 8. O percurso

Em `testes/percurso.txt`. A partida é `1. e4 a6 2. e5 d5 3. exd6 Bf5 4. dxe7 Nc6 5. exd8=Q+ Rxd8 6. Nf3 Bd6 7. Be2 Nf6 8. O-O Nb8 9. Qe1 Bf8 10. Bb5#`: o fim foi achado por um programa que
procurou o mate mais curto dali. Rode `python3 ferramentas/conferir.py demo demos/xadrez --fotos FOTOS`, olhe as fotos, e de novo com `--tela 480x800`.
