# Como foi feito o jogo da velha

Passo a passo para refazer do zero, com o Ateliê compilado. As regras vieram antes da tela, e foram provadas sem ela.

## 1. As regras

Em `regras/rules.lua`, uma tabela de funções que recebem um estado e devolvem outro, sem mexer no que receberam.

- O estado: `{cells = {0, 0, 0, 0, 0, 0, 0, 0, 0}, turn = 1, moves = {}}`. As casas vão de 1 a 9; 1 é o xis, 2 é a bola, 0 é vazia.
- `new_game(first)`, `legal_moves(game)`, `play(game, cell)`, `undo(game)`.
- `result(game)`: nada, `{winner = 1, line = {1, 5, 9}}` ou `{winner = 0}`.
- `new_score()` e `add_result(score, game)`: vitórias de cada um, velhas, e quem começa a próxima.

Lance que não pode devolve `nil` e o motivo.

## 2. A máquina

Em `regras/machine.lua`. Ela olha todos os lances, as respostas a cada um, e assim por diante, até um limite de contas: 9 no fácil, 81 no médio e 6.045 no difícil, em que
cabe a partida inteira. Ganhar cedo vale mais que ganhar tarde. Entre lances iguais, sorteia. Cada lado é um número de nove bits, para não copiar a mesa a cada
conta.

## 3. Os testes das regras

Em `testes/rules.lua` e `testes/machine.lua`. Os que mais valem: percorrer as 255.168 partidas possíveis e contar quem ganha, e pôr a difícil contra todos os
lances do outro lado. Rode `build/nucleo/testar demos/jogo-da-velha`.

## 4. O resto da pasta

```
python3 ferramentas/novo.py "Jogo da velha" --demo mesa --em demos
```

A pasta já existia, com as regras: entrou só o que faltava, com menu, pausa, opções, telas, dois idiomas e sons. `comum/` não se muda.

## 5. A arte

Em `arte/pintar.py`, troque o palito do molde por cinco imagens:

| Imagem | Tamanho | O que é |
|---|---|---|
| `tabuleiro.png` | 620 por 620 | papel creme, de canto redondo, com nove casas de 180 e 14 de espaço entre elas |
| `xis.png` | 150 por 150 | dois traços grossos, vermelhos, com uma sombra da mesma cor embaixo |
| `bola.png` | 150 por 150 | um anel azul-petróleo, com a mesma sombra |
| `casa-da-linha.png` | 180 por 180 | a casa acesa, amarela |
| `fundo.png` | 256 por 256 | azul escuro, mais claro no meio; a cena o estica |

Apague `palito.png`, rode `python3 arte/pintar.py` e escreva a ficha de cada uma em `fichas.toml`.

## 6. A tela do jogo

Em `scripts/jogo.lua`, com as funções do molde:

1. `comeco` recupera a partida. Se ainda não há placar, cria um, e começa quem se escolheu no menu. Põe o tabuleiro no meio e as marcas que já havia, cada casa a 194
   pontos da outra, e deixa o foco no meio.
2. `lugares` diz à mesa as nove casas, ou nenhuma, se a partida acabou. Casa ocupada também é lugar: escolhê-la só toca o som de erro.
3. `joga` aplica a regra, soma no placar se acabou, **guarda**, cria a marca fora da tela e a faz deslizar até a casa: o xis entra pela esquerda, a bola, pela direita.
4. `continua`, quando ela chega: se acabou, `acaba`; se é a vez da máquina, `mesa.pensa` chama `maquina` ao lado do jogo; senão, espera a pessoa.
5. `acaba` acende as três casas, apaga um pouco as outras marcas e, quando isso acaba, abre a tela `fim`, no canto, para se ver a linha. A tela para o jogo: aberta antes, o
   movimento ficaria no meio.
6. `desfaz` leva a marca para fora e a apaga; contra a máquina, as duas.

## 7. As telas e os textos

`telas/nova.tela.toml` é a do molde, sem mudança; `telas/placar.tela.toml` ganha uma linha de texto, `velhas`. Em `idiomas/`, troque os textos de `nova.`, `jogo.` e `fim.`, em português e em inglês. O nome
do texto diz a quem ele serve: `fim.maquina_1` é "Você ganhou!", `fim.pessoa_1`, "O xis ganhou!".

## 8. O som

Os do molde, e mais `erro.wav`, copiado de `arte/sons`, com a ficha.

## 9. O percurso

Em `testes/percurso.txt`: escolher o nível fácil, jogar com o dedo, desfazer, jogar com o mouse, pausar pelo controle, **sair**, continuar e ganhar. Rode
`python3 ferramentas/conferir.py demo demos/jogo-da-velha --fotos FOTOS`, olhe as fotos, e de novo com `--tela 480x800` e `--tela 640x360`.
