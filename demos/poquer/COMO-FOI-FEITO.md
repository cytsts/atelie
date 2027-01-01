# Como foi feito o pôquer

Passo a passo para refazer do zero, com o Ateliê compilado. As regras vieram antes da tela, e foram provadas sem ela. O baralho e as peças da mesa vieram do truco.

## 1. As regras, a máquina e os testes delas

Em `regras/`, como o [README](README.md#as-regras-para-quem-programa) conta. O que a tela usa: `new`, `start`, `moves`, `act`, `view`, `pots` e `winner`, de `table.lua`;
`score`, `category`, `best` e `text`, de `hands.lua`; `decide`, de `machine.lua`. Rode `build/nucleo/testar demos/poquer`.

## 2. O resto da pasta

```
python3 ferramentas/novo.py "Pôquer" --demo mesa --em demos
```

Entra só o que faltava. `comum/` não se muda. Apague `arte/palito.png`.

## 3. O que vem do truco

Copie, sem mudar, `arte/baralho.py`, `scripts/cartas.lua`, `telas/passar.tela.toml` e `testes/apoio/motor.lua`. O [passo a passo do truco](../truco/COMO-FOI-FEITO.md) conta como cada
um foi feito. Mudou num, copie para o outro.

## 4. A arte daqui

Em `arte/pintar.py`: o fundo azul, o pano verde com beira roxa, a ficha de aposta, sem número, o disco do **D**, a placa de dois andares de cada lugar, e mais dois botões, um de 80
e um de 344 pontos. Rode-o, e escreva as fichas.

## 5. A tela do jogo

Em `scripts/jogo.lua`. Tudo cabe num quadrado de 720 pontos:

1. `LUGARES` diz, para cada tamanho de mesa, onde fica cada um, a partir de quem olha e no sentido do relógio: as cartas, a placa e a aposta.
2. `arruma` pergunta a `game.view` o que `olho` vê, e põe as cartas das mãos no lugar, abertas ou fechadas.
3. `escolhas` lê `game.moves` e mostra os botões: **Sair** e **Pagar**, ou **Passar**, e **Aumentar**. Com `aumento` na mão, mostra as duas linhas do valor.
4. `escolhe_valor` faz a conta de cada atalho e a prende entre o menor e o maior aumento que a regra deixa. O valor é guardado: quem fecha ali volta a ele. Meio pote é metade do que haveria depois de pagar.
5. `joga` aplica a regra, **guarda**, mostra a fala e a aposta nova, e chama `segue`. A regra já passou à rodada seguinte; por isso `visto` guarda as fichas que a tela ainda
   mostra.
6. `segue` leva as apostas ao pote, abre as mãos se é o fim, e põe as cartas que faltam na mesa, uma por vez.
7. `continua` decide: a mão acabou, é a vez da máquina, é a da pessoa, ou é a de outra pessoa. Nesse último caso `passa_a_vez` vira as cartas e abre a tela `passar`.
8. `conta_o_fim` escreve uma linha por vencedor, com a mão em palavras; `destaca` apaga um pouco as cartas que não entraram nela.

## 6. As telas e os textos

`telas/nova.tela.toml` tem quatro listas em duas colunas, `jogadores`, `pessoas`, `nivel` e `fichas`, e a frase que diz que as fichas não valem nada. Em `fim.tela.toml`, a caixa
passa a 360 de largura. Os nomes das listas vão em
`menu.escolhas`, em `cenas/menu.cena.toml`. Em
`cenas/menu.cena.toml` entram também o pano, as cartas e as fichas em volta do menu. Os nomes das mãos são `mao.n_1` a `mao.n_10`, na ordem de `category`.

## 7. O som

`acerto`, `carta`, `clique`, `derrota`, `embaralhar`, `erro`, `escolher`, `moeda`, `peca`, `vitoria` e `voltar`, copiados de `arte/sons`, com a ficha.

## 8. O teste da tela

`testes/tela.lua` joga `scripts/jogo.lua` no motor de mentira e confere cada carta aberta. Quebre de propósito uma vez: em `arruma`, troque `visao()` por `t`, e veja-o cair.

## 9. O percurso

Em `testes/percurso.txt`: três à mesa, partida curta, nível fácil, do menu até alguém ficar com tudo, saindo no meio. Rode
`python3 ferramentas/conferir.py demo demos/poquer --fotos FOTOS`, olhe as fotos, e de novo com `--tela 480x800`.
