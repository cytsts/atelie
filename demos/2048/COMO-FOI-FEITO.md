# Como foi feito o 2048

Passo a passo para refazer do zero, com o Ateliê compilado. As regras vieram antes da tela, e foram provadas sem ela.

## 1. As regras

Em `regras/rules.lua`, funções que recebem uma partida e devolvem outra, sem mexer na que receberam.

- A partida: `cells`, as 16 casas, com 0 na vazia; `score`, `best`, `won`, `seed` e `past`, os lances que se podem desfazer.
- `new_game(seed, best)`, `slide(game, direction)`, `undo(game)`, `legal_moves(game)` e `is_over(game)`.
- `slide` devolve a partida depois e o movimento, que é tudo o que a tela precisa para animar; recusado, `nil` e o motivo. `undo` devolve a de antes, ou `nil` e o motivo.
- O sorteio é nosso, só com inteiros, e a semente fica na partida: desfazer a devolve junto.

As casas vão de 1 a 16, da esquerda para a direita e de cima para baixo. Os campos do movimento:

| Campo | O que é |
|---|---|
| `moves` | uma entrada por peça que estava na mesa, também a que ficou parada: `{from, to, value}`, com o valor de antes de juntar |
| `merges` | uma por peça que nasceu de duas: `{at, value, from}`. `value` é o dobro, e `from`, as duas casas de onde elas vieram: a que parou ali e a que chegou |
| `born` | a peça sorteada: `{at, value}` |
| `points`, `won` | os pontos do lance, e se foi ele que fez a peça de 2048 |

Os testes estão em `testes/regras.lua`, `testes/partidas.lua` e, os demorados, em `testes/longos/`. Rode `build/nucleo/testar demos/2048`.

## 2. O resto da pasta

```
python3 ferramentas/novo.py "2048" --demo mesa --em demos
```

A pasta já existia, com as regras: entrou só o que faltava. `comum/` não se muda. Não há o que escolher antes de jogar: apague `telas/nova.tela.toml` e a linha
`menu.escolhas` de `cenas/menu.cena.toml`, e **Jogar** começa na hora.

## 3. A arte

Em `arte/pintar.py`, troque o palito do molde por estas, e apague `palito.png`:

| Imagem | Tamanho | O que é |
|---|---|---|
| `mesa.png` | 628 por 628 | roxo escuro, com 16 casas de 142 e 12 de espaço |
| `peca-2.png` a `peca-131072.png` | 142 por 142 | uma por valor, 17 ao todo: 131072 é a maior que cabe na mesa |
| `fundo.png` | 256 por 256 | roxo, mais claro no meio; a cena o estica |

As cores vão do verde-mar claro ao azul, ao roxo e ao vermelho; a de 2048 é dourada, e dela em diante há quatro brilhos. O número é escuro na peça clara e branco na escura.
Cada algarismo são traços grossos de ponta redonda, numa caixa de 0,6 por 1: assim o jogo não precisa de um arquivo de letra. Rode `python3 arte/pintar.py`.

Em `cenas/menu.cena.toml`, atrás do menu, ponha a mesa com uma partida adiantada, e peças soltas em volta: as dos lados aparecem com a janela deitada, e as de cima e de baixo, em pé.

## 4. As telas e os textos

- `telas/menu.tela.toml`: o nome do jogo, escrito ali mesmo, e não por chave, para se trocar num lugar só. Apague `menu.nome` dos dois idiomas.
- `telas/placar.tela.toml`: os pontos em cima, à esquerda; o recorde, à direita; **Desfazer** e **Pausa** embaixo, um em cada canto. Assim cabe também em pé. Uma dica
  aparece só até o primeiro lance.
- `telas/fim.tela.toml`: a do molde, com **Desfazer** a mais, e em duas caixas: o aviso em cima e os botões embaixo, para a mesa aparecer inteira em pé.
- `telas/venceu.tela.toml`: nova, com **Seguir jogando** e **Pausa**.

Em `venceu`, `volta = "pausar"`: **Esc** e **Start** pausam ali também, e nunca decidem nada. Em `fim`, como no molde, eles e o **B** vão para o menu.

Em `idiomas/`, ficam os textos de `menu.`, `jogo.`, `pausa.`, `venceu.` e `fim.`, em português e em inglês.

As caixas dos lados têm 320 de largura: com a mesa de 628, nada se cobre, nem numa janela de 640 por 360.

## 5. A tela do jogo

Em `scripts/jogo.lua`. De `comum/mesa.lua` só se usa o que anda (`mesa.anda`) e o que espera (`mesa.depois`): não há lugar para escolher.

1. `comeco` recupera a partida, ou começa uma com o recorde guardado em `sempre`. Põe a mesa e uma peça por casa, a 154 pontos uma da outra.
2. `pelo_gesto` guarda onde o dedo encostou. Quando ele anda 40 pontos, o lance vale, para o lado em que andou mais; o resto daquele gesto não conta. Solto antes,
   valem 16 pontos. O mouse apertado também é um dedo.
3. `pelas_teclas` lê as quatro setas. O jogador manda o arrasto também como seta, até o passo em que o dedo solta: ali elas não contam, e no passo seguinte já contam.
4. `pede` põe o lance numa fila de três. Enquanto há algum, `apressar_movimento` leva ao fim o que anda, e eles vêm em ordem. `larga`
   esvazia a fila, na pausa e quando uma tela se abre: nada do que se pediu antes acontece depois dela.
5. `desliza` aplica a regra, **guarda** e manda cada peça para onde o movimento diz. Quando todas chegam, `chegaram` apaga a segunda de cada par, troca a imagem da
   primeira, que cresce um instante, e faz nascer a peça sorteada.
6. Com tudo parado e a fila vazia, e só então, `passo` abre a tela `venceu` ou a `fim`: tela que prende para o jogo, e uma peça ficaria no meio do caminho.
   Quem ganhou e fechou o jogo ali, sem seguir, encontra a mesma tela ao voltar: é o campo `venceu` da partida guardada.
7. `desfaz` volta a partida e refaz a mesa do estado. Vale também na tela do fim, no botão dela, que antes fecha a tela: com ela aberta não há passo.

| O que anda | Segundos | Escala, de onde até 1 |
|---|---|---|
| a peça que desliza | 0,11 | |
| a que nasceu de duas | 0,08 | 1,18 |
| a sorteada | 0,08 | 0,3 |
| a que mudou ao desfazer | 0,08 | 0,7 |

Em `imagem.ordem`, a mesa fica na camada 0 e as peças na 2.

O que se guarda, a cada lance, é `{jogo, acabou, venceu, sempre = {recorde}}`: a partida das regras, inteira, com os lances que se podem desfazer; se ela acabou, e então o menu não oferece
**Continuar**; se a tela de quem ganhou está à espera; e o recorde. `comum/menu.lua` mantém `sempre` quando se começa outra partida.

## 6. O som

Os do molde, menos `escolher.wav`, e mais `acerto.wav`, copiado de `arte/sons`, para quando duas peças se juntam. Uma ficha por imagem e por som em `fichas.toml`.

## 7. As provas

`testes/tela.lua` roda o script da tela com um jogador de mentira, que não dá passo com uma tela que prende aberta. O último teste dele sorteia teclas, gestos e botões em qualquer passo, e
confere que cada botão fez só o que pede, e que o que se vê é o que se guardou. `testes/percurso.txt` joga uma partida curta até a mesa encher: com o dedo, o mouse, o teclado e o controle,
desfazendo, pausando, **saindo** e voltando. Os lances do fim dele são os que enchem a mesa mais cedo com a semente 7, achados por programa; mudou a ordem dos sorteios ou o
começo do percurso? Procure outros. Rode `python3 ferramentas/conferir.py demo demos/2048 --fotos FOTOS`, olhe as fotos, e de novo com `--tela 480x800`.
