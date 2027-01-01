# Como foi feito

Passo a passo para refazer este jogo do zero, com o Ateliê compilado.

## 1. Criar a pasta

```
python3 ferramentas/novo.py "NOME DO JOGO" --demo mesa
```

Ela já vem com este mesmo jogo. Para refazer, apague `regras/jogo.lua`, `testes/jogo.lua` e `scripts/jogo.lua`.

## 2. As regras

Em `regras/jogo.lua`, uma tabela de funções que recebem um estado e devolvem outro. O estado é
`{palitos = 13, vez = 1, jogadas = {}}`. `tirar` recusa menos de um, mais de três e mais do que há; `ganhou` diz quem tirou o último; `desfazer` põe de
volta a última jogada. A máquina deixa sempre um múltiplo de quatro, quando pode.

## 3. Os testes das regras

Em `testes/jogo.lua`: o fim, o desfazer, e a máquina difícil contra todas as respostas. Rode `build/nucleo/testar`.

## 4. A arte

Em `arte/pintar.py`, com o pincel de `comum/pincel.py`: o pano, o canto do foco e o palito. Rode-o e escreva a ficha de cada imagem em `fichas.toml`.

## 5. A tela do jogo

Em `scripts/jogo.lua`, nesta ordem:

1. `comeco` recupera a partida, cria os palitos e abre a tela `placar`.
2. `arruma` calcula onde cada palito está, a partir da lista de jogadas, e manda andar os que mudaram.
3. `lugares` diz à mesa quais se podem escolher.
4. `joga` aplica a regra, guarda, anima e, quando tudo parou, chama `continua`.
5. `continua` mostra de quem é a vez. Se acabou, abre o fim; se é a da máquina, pede a jogada a `mesa.pensa`.
6. `desfaz` volta uma jogada, ou duas contra a máquina.

## 6. Os textos

Todos em `idiomas/`, em português e em inglês. Na tela vai `@jogo.desfazer`, e não a palavra.

## 7. O percurso

Em `testes/percurso.txt`, as teclas de uma partida inteira, com uma saída no meio. `python3 ferramentas/conferir.py demo PASTA` a joga duas vezes.
