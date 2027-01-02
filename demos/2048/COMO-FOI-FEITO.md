# Como foi feito o 2048

Passo a passo para refazer do zero, com o Ateliê compilado. Leia antes o [README](README.md), que diz o que o jogo é, como se joga, em **Como jogar**, e como se confere, em **Testar**. As regras vieram antes da tela, e foram provadas
sem ela: escreva `regras/` e os testes delas primeiro, e só depois chame o `novo.py`.

## 1. As regras

O que elas dizem:

- A mesa tem 16 casas. A partida começa com duas peças sorteadas, e depois de cada lance nasce mais uma. A sorteada vale 2 em nove de cada dez vezes, e 4 na outra, numa casa vazia qualquer.
- No lance, todas as peças andam para o mesmo lado até encostar. Duas iguais que se encontram viram uma, com o dobro, e esse valor entra nos pontos.
- Cada peça junta uma vez só por lance, e a que acabou de nascer de duas não junta de novo. Com três iguais na fila, junta o par mais perto da parede para onde se desliza.
- Lance em que nada anda é recusado: não sorteia peça nem gasta desfazer.
- Ganha quem faz a primeira peça de 2048, uma vez só, e pode seguir. Acaba quando não há lance nenhum: mesa cheia, sem duas iguais encostadas.
- Desfaz-se até 50 lances; no seguinte, esquece-se o mais antigo. Desfazer devolve a mesa, os pontos, o recorde e a semente: o mesmo lance traz a mesma peça, e ponto desfeito não conta
  para o recorde.

Em `regras/rules.lua`, funções que recebem uma partida e devolvem outra, sem mexer na que receberam.

- A partida: `cells`, as 16 casas, com 0 na vazia; `score`, os pontos; `best`, o recorde, que sobe junto com eles; `won`, se a peça de 2048 já apareceu; `seed`, a semente do próximo sorteio;
  e `past`, os lances que se podem desfazer, cada um com esses cinco campos como eram antes dele.
- `new_game(seed, best)`, `slide(game, direction)`, `undo(game)`, `legal_moves(game)` e `is_over(game)`.
- `slide` devolve a partida depois e o movimento, que é tudo o que a tela precisa para animar; recusado, `nil` e o motivo. `undo` devolve a de antes, ou `nil` e o motivo.
- `new_game` recebe a primeira semente e o recorde de antes; sem ele, zero.
- O sorteio é nosso, e não o do Lua, que esconde a semente. `rules.draw(seed, n)` devolve um inteiro de 1 a `n` e a semente seguinte. Ela tem até 52 bits, porque o motor grava número como
  `double`, e uma maior perderia o fim. Faça a conta só com inteiros: some uma constante ímpar à semente, corte em 52 bits, e embaralhe uma cópia com multiplicações e deslocamentos para
  tirar dela o número. Para cada peça são dois sorteios: primeiro a casa, entre as vazias em ordem, e depois um de 1 a 10, em que só o 10 dá a de 4.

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

A pasta já existia, com as regras: entrou só o que faltava, e as regras do molde, que são de outro jogo, ficaram de fora. Na pasta vazia elas entrariam, e seria preciso apagar
`regras/jogo.lua` e `testes/jogo.lua`. O `scripts/jogo.lua`, o `testes/percurso.txt`, o `README.md` e este passo a passo vêm falando do jogo do molde: escreva os seus no lugar. `comum/`
não se muda. Não há o que escolher antes de jogar: apague `telas/nova.tela.toml` e a linha
`menu.escolhas` de `cenas/menu.cena.toml`, e **Jogar** começa na hora.

## 3. A arte

Em `arte/pintar.py`, troque o palito do molde por estas, e apague `arte/palito.png`, a ficha dele em `fichas.toml` e as peças `palito-1` a `palito-10` de `cenas/menu.cena.toml`. `foco.png` fica,
ainda que aqui não apareça: `comum/mesa.lua` a pede.

| Imagem | Tamanho | O que é |
|---|---|---|
| `mesa.png` | 628 por 628 | roxo escuro, com 16 casas de 142 e 12 de espaço |
| `peca-2.png` a `peca-131072.png` | 142 por 142 | uma por valor, 17 ao todo: 131072 é a maior que cabe na mesa |
| `fundo.png` | 256 por 256 | roxo, mais claro no meio; a cena o estica |

As cores vão do verde-mar claro ao azul, ao roxo e ao vermelho; a de 2048 é dourada, e dela em diante há quatro brilhos, um em cada canto: estrelas de quatro pontas, de 22 de ponta a ponta, na cor do número. O número é escuro na peça clara e branco na escura.
Cada algarismo são traços grossos de ponta redonda, numa caixa de 0,6 por 1: assim o jogo não precisa de um arquivo de letra. Rode `python3 arte/pintar.py`.

Em `cenas/menu.cena.toml`, atrás do menu, ponha `mesa.png` no meio, doze peças nas casas da beira, e doze soltas e um pouco giradas em volta: três de cada lado, a uns 500 pontos do
meio, que aparecem com a janela deitada, e três em cima e três embaixo, a uns 470, que aparecem em pé. As quatro casas do meio ficam vazias, porque o menu as cobre.

## 4. As telas e os textos

- `telas/menu.tela.toml`: o nome do jogo, escrito ali mesmo, e não por chave, para se trocar num lugar só. Apague `menu.nome` dos dois idiomas.
- `telas/placar.tela.toml`: os pontos em cima, à esquerda; o recorde, à direita; **Desfazer** e **Pausa** embaixo, um em cada canto. Assim cabe também em pé. A dica, **Arraste
  a mesa, ou use as setas.**, fica debaixo dos pontos, na mesma caixa. Ela começa escondida; o script a mostra ao abrir uma partida sem lance, e a esconde no primeiro.
- Nas telas `placar` e `fim` fica o texto `sem-guardar`, do molde: no `placar`, debaixo do recorde.
- `telas/fim.tela.toml`: a do molde, com **Desfazer** a mais, e em duas caixas: o aviso em cima, à esquerda, e os botões embaixo, à direita,
  para a mesa aparecer inteira em pé. Mostra **Acabou**, **A mesa encheu**, os pontos e o recorde. O script fecha o placar antes de abri-la.
- `telas/venceu.tela.toml`: nova, embaixo, à direita, com **Ganhou!**, **Seguir jogando**, que é o botão `continuar`, e **Pausa**. O placar continua aberto atrás dela.

Em `venceu`, `volta = "pausar"`: **Esc** e **Start** pausam ali também, e nunca decidem nada. Em `fim`, como no molde, eles e o **B** vão para o menu.

Em `idiomas/`, ficam os textos de `menu.`, `jogo.`, `pausa.`, `venceu.` e `fim.`, em português e em inglês. Os do molde que sobram se apagam dos dois: todos os de `nova.`,
os de `jogo.vez_` e `jogo.pontos_`, `fim.ganhou`, `fim.perdeu`, `fim.ganhou_um` e `fim.ganhou_dois`.

As caixas dos lados têm 320 de largura: com a mesa de 628, nada se cobre, nem numa janela de 640 por 360.

## 5. A tela do jogo

Em `scripts/jogo.lua`. De `comum/mesa.lua` só se usa o que anda (`mesa.anda`) e o que espera (`mesa.depois`): não há lugar para escolher.
`passo` chama `mesa.passo(segundos)` sempre, em todo passo, antes de olhar a fila: é lá que se vê que tudo chegou, e sem isso o que se deu a `mesa.depois` nunca acontece.

1. `comeco` recupera a partida, ou começa uma com o recorde guardado em `sempre`. Põe a mesa e uma peça por casa, a 154 pontos uma da outra.
2. `pelo_gesto` guarda onde o dedo encostou. Quando ele anda 40 pontos, o lance vale, para o lado em que andou mais; o resto daquele gesto não conta. Solto antes,
   valem 16 pontos. O mouse apertado também é um dedo.
3. `pelas_teclas` lê as quatro setas. O jogador manda o arrasto também como seta, até o passo em que o dedo solta: ali elas não contam, e no passo seguinte já contam.
   Cada batida vale um lance. Segurar não repete: lê-se `apertou`, e não `acao`.
4. `pede` põe o pedido numa fila de três; com três à espera, o quarto se perde. Desfazer, pela tecla ou pelo botão do placar, entra na mesma fila. Enquanto há algum, `apressar_movimento` leva ao fim o que anda, e eles vêm em ordem. `larga`
   esvazia a fila na pausa, e nada do que se pediu antes acontece depois dela. A pausa chega de dois jeitos, e o script atende os dois: a função `pausa()`, que o jogador chama com **Esc** e
   **Start**, e `acionou("pausar")`, do botão. Quem abre a tela é `comum/pausa.lua`, que ouve os mesmos avisos.
5. `desliza` aplica a regra, **guarda** e manda cada peça para onde o movimento diz. Quando todas chegam, `chegaram` apaga a segunda de cada par, troca a imagem da
   primeira, que cresce um instante, e faz nascer a peça sorteada.
6. Com tudo parado e a fila vazia, e só então, `passo` abre a tela `venceu` ou a `fim`: tela que prende para o jogo, e uma peça ficaria no meio do caminho.
   Quem ganhou e fechou o jogo ali, sem seguir, encontra a mesma tela ao voltar: é o campo `venceu` da partida guardada.
   O mesmo lance pode ganhar e encher a mesa. Vem primeiro `venceu`, e, depois de **Seguir jogando**, `fim`. Quem sai antes disso não acha **Continuar** no menu, nem volta a
   `venceu`: a partida já está guardada como acabada. Entre o lance que ganha e a tela, outro lance não vale, e desfazer vale.
7. `desfaz` volta a partida e refaz a mesa do estado. Vale também na tela do fim, no botão dela, que antes fecha a tela: com ela aberta não há passo.

| O que anda | Segundos | Escala, de onde até 1 |
|---|---|---|
| a peça que desliza | 0,11 | |
| a que nasceu de duas | 0,08 | 1,18 |
| a sorteada | 0,08 | 0,3 |
| a que mudou ao desfazer | 0,08 | 0,7 |

Em `imagem.ordem`, a mesa fica na camada 0 e as peças na 2.

O que se guarda, a cada lance, com `salvar.guarda`, de `comum/partida.lua`, é `{jogo, acabou, venceu, sempre = {recorde}}`: a partida das regras, inteira, com os lances que se podem desfazer; se ela acabou, e então o menu não oferece
**Continuar**; se a tela de quem ganhou está à espera; e o recorde. `comum/menu.lua` mantém `sempre` quando se começa outra partida.

## 6. O som

Os do molde, menos `escolher.wav`, que se apaga com a ficha dele, e mais `acerto.wav`, copiado de `arte/sons`, com a ficha que ele tem em `arte/fichas.toml`.

| Som | Quando | Volume |
|---|---|---|
| `peca` | o lance valeu, e as peças começam a andar | 0,6 |
| `acerto` | elas chegaram, e alguma se juntou: um só, por mais pares que haja | 0,5 |
| `voltar` | desfez | 1 |
| `vitoria`, `derrota` | abre a tela `venceu`, ou a `fim` | 1 |
| `clique` | **Seguir jogando**; nos outros botões, quem toca é `comum/`. **Desfazer** não clica: só toca `voltar` | 1 |

Lance recusado não faz som. Em `fichas.toml` há uma ficha por imagem e por som.

## 7. As provas

`testes/tela.lua` roda o script da tela com um jogador de mentira. O último teste dele sorteia teclas, gestos e botões em qualquer passo, e confere que cada botão fez só o que pede, e que o
que se vê é o que se guardou.

O jogador de mentira se faz como ensina [Testar a tela sem janela](../../docs/demos.md#testar-a-tela-sem-janela). Aqui ele precisa também de `crescer`, que
avisa como `deslizar`, e de `comum/pausa.lua`, para os botões da pausa e do fim. Faça o que anda demorar alguns passos, e não um só: é assim que se prova a fila.

`testes/percurso.txt` joga uma partida curta até a mesa encher: com o dedo, o mouse, o teclado e o controle, desfazendo, pausando, **saindo** e voltando. As ordens estão no começo de
`ferramentas/demo.py`. A conferência abre o jogo com `--semente 7`, e por isso o `sortear` de `comeco`, e com ele a partida inteira, sai sempre igual.

Os últimos lances foram achados por programa, e dependem do seu sorteio. Escreva só o começo do percurso, já com o `reabrir`, e rode
`python3 ferramentas/conferir.py demo demos/2048 --tela 1280x720`: ele recusa, porque a partida não acabou, e mostra a mesa, em `cells`, e a semente, em `seed`; os de
dentro de `past` são dos lances de antes. Dali, um teste em Lua joga com as regras umas centenas de partidas, preferindo o lance que junta menos peças, e mostra a que encheu a mesa mais cedo. Mudou a ordem
dos sorteios ou o começo do percurso? Procure outros.

Rode `python3 ferramentas/conferir.py demo demos/2048 --fotos FOTOS`, olhe as fotos, e de novo com `--tela 480x800` e
`--tela 640x360`.

## 8. Os textos da pasta

Escreva o `README.md`, com as partes **As regras**, **Como jogar**, **Testar**, **O que a linguagem precisou** e **Créditos**, e o `COMO-FOI-FEITO.md`, que é este. A conferência recusa a demo sem
eles, sem uma dessas partes, ou com o texto do molde.
