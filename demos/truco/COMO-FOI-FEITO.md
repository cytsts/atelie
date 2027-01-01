# Como foi feito o truco

Passo a passo para refazer do zero, com o Ateliê compilado. As regras vieram antes da tela, e foram provadas sem ela.

## 1. As regras, a máquina e os testes delas

Em `regras/`, como o [README](README.md#as-regras-em-lua) conta: `rules.lua` não conhece nenhuma variante pelo nome, e cada variante é uma tabela num arquivo. O que a
tela usa: `new_game`, `next_hand`, `actions`, `apply`, `view`, `strengths` e `team`; da máquina, `choose` e `order`. Rode `build/nucleo/testar demos/truco`.

## 2. O resto da pasta

```
python3 ferramentas/novo.py "Truco" --demo mesa --em demos
```

A pasta já existia, com as regras: entrou só o que faltava. `comum/` não se muda. Apague `arte/palito.png`.

## 3. O baralho e as letras

Em `arte/baralho.py`, que o pôquer também usa:

- **Carta:** 132 por 184 pontos. O valor ocupa um terço da altura, no canto; embaixo, o naipe, de 90 pontos. Valete, dama e rei levam chapéu, flor e coroa. Quatro
  cores: paus verde, ouros laranja, copas vermelho, espadas azul. A folha tem uma linha por naipe e uma coluna por valor; o verso, de ondas, fica na quinta linha.
- **Letras:** a cena não escreve. Cada letra é um esqueleto de traços e arcos, engrossado com `line`, do pincel. São duas folhas, de 18 e de 36 pontos, brancas, e
  `arte/letras.lua` diz onde está cada uma e quanto ocupa. Os quatro naipes também são letras.
- **Foco:** quatro cantos amarelos de contorno escuro, no lugar dos do molde.
- **Peças brancas:** botão, placa, balão e disco de vaza. O script lhes dá a cor com `imagem.cor`.

Em `arte/pintar.py`, o fundo de madeira, o pano verde de 716 pontos e o disco da vaza. Rode-o, e escreva as fichas.

## 4. As peças da mesa

Em `scripts/cartas.lua`:

1. `cartas.nova` e `cartas.poe`: a peça guarda onde está, e `poe` só anima o que mudou: lugar, giro, tamanho e face. Com uma espera, a carta fica parada antes:
   é como se dá uma por vez.
2. `cartas.escreve`: junta as letras de um texto de `idiomas/`, encolhe o que não cabe e escreve de novo quando o idioma muda.
3. `cartas.botao` desenha e devolve o lugar para `mesa.lugares`. Assim o botão recebe o foco das setas, como as cartas.
4. `cartas.fala` é o balão, e `cartas.espera` segura a mesa. A espera é contada aqui, e não por um movimento: com os efeitos desligados, ele acabaria na hora, e a
   vaza sumiria sem ninguém a ver.

## 5. A tela do jogo

Em `scripts/jogo.lua`. Tudo cabe num quadrado de 720 pontos: deitada, a janela sobra dos lados; em pé, em cima e embaixo.

1. `LADOS` diz, para os quatro lados a partir de quem olha, onde ficam a mão, a carta jogada, a placa e o balão.
2. `arruma` pergunta a `rules.view` o que `olho` vê, e põe cada carta no lugar, aberta ou fechada.
3. `escolhas` transforma `rules.actions` em lugares: as cartas da mão e os botões.
4. `joga` aplica a regra, **guarda**, mostra a fala ou anda com a carta, e chama `continua`. Se a vaza fechou, `fecha_vaza` mostra quem ganhou e recolhe.
5. `continua` decide: a mão acabou, é a vez da máquina, é a da pessoa, ou é a de outra pessoa. Nesse último caso `passa_a_vez` vira as cartas e abre a tela `passar`.
6. `pensa` manda à máquina só `rules.view` do jogador dela, o nível e a semente dela.
7. As duas sementes saem de `sortear`, uma de cada vez, ao começar a partida.

## 6. As telas e os textos

`telas/nova.tela.toml` tem três listas, `variante`, `pessoas` e `nivel`, e os nomes vão em `menu.escolhas`, em `cenas/menu.cena.toml`. `placar.tela.toml` tem os tentos e a
pausa. `passar.tela.toml` fica por cima enquanto o aparelho muda de mão, com as cartas
viradas atrás, e tem `volta = "pausar"`: **Esc** pausa, e não mostra a mão de ninguém. Em `cenas/menu.cena.toml` entram o pano e sete cartas, em volta do menu. Em `fim.tela.toml`, a caixa passa a 360 de
largura, para o título caber numa linha. O nome do texto é montado: `jogo.pede_6` é o aumento que vale seis.

## 7. O som

Os do molde, e mais `carta`, `embaralhar`, `aviso` e `erro`, copiados de `arte/sons`, com a ficha. Apague `peca.wav`.

## 8. O teste da tela

`testes/apoio/motor.lua` faz de conta que é o motor: guarda as peças numa tabela e acaba todo movimento no passo seguinte. Com ele, `testes/tela.lua` joga
`scripts/jogo.lua` até o fim e confere cada carta aberta. Quebre de propósito uma vez: troque `visao.partner` por `jogo.hands[parceiro]`, e veja-o cair.

## 9. O percurso

Em `testes/percurso.txt`: uma partida inteira de paulista, no nível fácil, por dedo, mouse, teclado e controle, com pausa no pedido e no fim da mão, saindo duas vezes. Rode
`python3 ferramentas/conferir.py demo demos/truco --fotos FOTOS`, olhe as fotos, e de novo com `--tela 480x800`.
