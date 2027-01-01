# Barro e Brasa

O grande forno de uma olaria debaixo do morro se apagou. Moringa, uma moringa de barro com uma brasa dentro, acorda no nicho e vai acendê-lo de novo.
É o minimetroidvania das [onze demos](../../docs/demos.md): salas ligadas, três habilidades que abrem caminho, mapa, um chefe e pontos de salvar.

## O mapa das salas

Quinze salas, em três áreas. Cada quadro é uma tela de 20 por 11 azulejos:

```
          ┌───────────────────┬───────────────────┬─────────┬─────────┐
          │ b5 Mirante        │ c1 Boca da        │ c2      │ c3      │
          │                   ○    Cisterna     S ○ Poço    ○ Nicho   │
┌─────────┼─────────────○─────┼─────────┬─────────┤         │ do Peso │
│ b1      │ b2 Corredor       │ b3      │ b4      │         ├─────────┤
│ Nicho S ○    dos Cacos      ○ Sala  S ○ Oficina a         ○ c4    S │
│         │                   │ Morna   │ [duplo] │     (A) │ [garra] │
└─────────┼─────%─────────────┼─────────┼─────────┴─────────┼───────%─┤
          │ f1 Cinzeiro       │ f2      │ f3 Chaminés       │ c5      │
          │                   ○ Forja S ○        (B)        c Fundo(C)│
          └───────────────────┼────b────┼─────────┬─────────┴─────────┘
                              │ f4      │ f5      │
                              │ Véspera ○ Grande  │
                              │       S │ Forno   │
                              └─────────┴─────────┘
```

`○` passagem aberta, `%` chão rachado, `a` `b` `c` portas, `(A)` `(B)` `(C)` as alavancas delas, `S` forninho, que é onde se salva.

| Habilidade | Onde | Como se usa | O que abre |
|---|---|---|---|
| Salto de Vapor, `duplo` | b4 | pular de novo, no ar | o Mirante e, por ele, a Cisterna; os vãos largos; o cântaro de b1 |
| Garra de Ferro, `garra` | c4 | encostar na parede e pular | as chaminés: c3, a alavanca B, e a volta de tudo o que fica embaixo |
| Peso de Chumbo, `peso` | c3 | baixo, no ar | os chãos rachados: a Fornalha, por b2, e o Fundo do Poço, por c4 |

**A ordem possível** é uma só nas habilidades, `duplo`, `garra`, `peso`, e livre no resto:

1. b1, b2, b3, b4: pega o `duplo`.
2. Volta a b2, sobe a b5, atravessa c1 e desce o poço c2. A alavanca A abre o atalho para b4.
3. c4: pega a `garra`. Sobe a chaminé de c2 até c3: pega o `peso`.
4. Quebra o chão de b2 e cai na Fornalha. Ou, antes ou depois, o de c4, onde há um cântaro e a alavanca C, atalho entre a Cisterna e a Fornalha.
5. Em f3, no alto da chaminé, a alavanca B abre o alçapão de f2. Embaixo está f4, e ao lado, o chefe.

**Nunca se fica preso.** O teste [route.lua](testes/route.lua) percorre todos os estados possíveis, lugar e o que já se tem, e prova que de cada um se chega ao fim,
que nenhuma habilidade é precisa antes de se poder pegá-la, e que as salas desenhadas têm as mesmas passagens, portas e coisas do que ele percorre. É
conta, sem física: que cada pulo cabe, quem prova é o [percurso gravado](#o-percurso).

## Como jogar

| Para | Teclado | Controle | Mouse ou dedo |
|---|---|---|---|
| andar | **A** e **D**, ou as setas | direcional ou alavanca | arrastar para o lado |
| pular; segure para ir mais alto | **Espaço** | **A** | tocar |
| golpear com a brasa | **E** ou **Enter** | **X** | tocar num bicho, num jarro ou numa alavanca, de perto |
| descer da tábua; com o Peso, no ar, cair com força | **S** | para baixo | arrastar para baixo |
| mapa e pausa | **Backspace** | **B** | o botão **Mapa** |

As teclas se trocam em **Opções**, e as dicas do jogo mostram as escolhidas. **Esc**, e o **Start** do controle, fecham o jogo: é do motor, vale em todo jogo
dele, e o que fica é o que o último forninho guardou.

Brasas são a vida. Jarro devolve uma; forninho devolve todas e guarda a partida. Cada cântaro, e há dois, aumenta uma para sempre. Espinho, água e brasa do
chão tiram uma e devolvem a Moringa ao último chão firme. Apagou, ela acorda no último forninho com o que tinha lá.

| Bicho | O que faz |
|---|---|
| Caco, `k` | anda de um lado a outro, e vira na beira |
| Pingo, `p` | voa, persegue quem chega perto e volta para casa |
| Bolota, `g` | agacha, e salta para cima de quem viu |
| Fuligem, `f` | parada; incha, e cospe para onde a Moringa estava |
| O Fole, `X` | o chefe: sopro rente ao chão, salto que levanta poeira e chuva de fuligem. Três fases, e todo golpe avisa |

Na última fase o sopro vem em dobro: pule, pouse e pule de novo.

## Rodar, testar e exportar

Da raiz do repositório, depois de compilar:

```bash
build/jogador/jogador demos/barro-e-brasa
build/nucleo/testar demos/barro-e-brasa
python3 testes/jogador/barro.py build/testes/jogador/atelie_walk_test motor/fonts/NotoSans-Regular.ttf
python3 ferramentas/exportar.py build/jogador/jogador demos/barro-e-brasa
python3 demos/barro-e-brasa/arte/fazer.py conferir
```

## Mexer no jogo

- **Uma sala** é um texto de 20 por 11 letras por tela, em `salas/`; `mundo.txt` diz onde ela fica. As letras estão na tabela acima e nesta:

  | Letra | O que é | Letra | O que é |
  |---|---|---|---|
  | `#` | parede | `.` | vazio |
  | `=` | tábua: sobe-se por baixo | `%` | chão rachado |
  | `^` | espinho | `~` | água ou brasa |
  | `a` `b` `c` | porta | `A` `B` `C` | a alavanca dela |
  | `S` | forninho | `@` | onde o jogo começa |
  | `j` | jarro | `V` | cântaro |
  | `1` `2` `3` | duplo, garra, peso | `M` | tábua que vai e vem por cima do perigo |
  | `x` | a grade do chefe | | |

  Passagem que não casa com a da sala ao lado, letra desconhecida e bicho boiando: o `testar` diz a sala, a coluna e a fileira.
- **Os números** dos bichos, do chefe e da Moringa estão em `fichas/`, com limite e explicação.
- **A arte e o som** saem de `arte/fazer.py escrever`, em Python puro. Imagem trocada à mão passa a pedir a própria ficha em `fichas.toml`.

| Pasta | O que tem |
|---|---|
| `regras/` | a conta: salas, estado, Moringa, bichos, chefe, câmera e mapa. Não conhece tela, som nem tecla |
| `scripts/` | `game.lua` liga tudo a cada passo; `view.lua` monta a sala; `hud.lua` escreve por cima; `controls.lua` lê o que a pessoa pediu; `menu.lua` |
| `testes/` | os das regras; `apoio/player.lua` é quem joga o percurso |

## O percurso

`percurso.txt` é uma partida inteira, tecla por tecla: o menu, as quinze salas, as três habilidades, as três portas, um cântaro, sair para o menu e continuar
da partida guardada, a pausa com as Opções, o chefe, o fim e sair. Dura três minutos, porque quem a joga sabe o caminho.

`testes/jogador/barro.py` a repete duas vezes e compara tudo: o que o jogo disse, a última cena e cada arquivo guardado. Depois repete com todos os efeitos e
sons desligados, e a partida guardada tem de ser a mesma.

Mudou o jogo de propósito? `--refazer` no fim do comando joga de novo e grava outro. Quem joga é `testes/apoio/player.lua`: ele entra numa cópia do jogo, no
lugar de `controls.lua`, vê onde estão as peças e aperta teclas. O percurso guarda só as teclas, e roda no jogo de verdade;
`percurso.fotos.txt` diz em que quadro se tira cada foto. Se um pulo deixa de caber, ele diz
em que sala parou.

## Créditos

Escrito do zero para o Ateliê, com licença MIT, como a arte, os sons e as músicas, que são feitos por código daqui. O gênero vem de *Metroid*, de 1986, e de
*Castlevania: Symphony of the Night*, de 1997; nada deles foi copiado.

## O que a linguagem precisou

- **Foi fácil:** ler a sala em texto, com `ler_texto`; corrotina, que deixou o percurso escrito de cima para baixo; tabela com metatabela, que fez a
  ficha parecer um registro comum.
- **Faltou:** um tipo de registro com campos certos. Um nome errado, como `h.saf`, é `nil` e segue em silêncio. E conferir, antes de rodar, que todo texto
  citado existe no idioma.
- **Ficou feio:** lista de argumentos com um vazio no meio. `ipairs{...}` para no primeiro `nil`, e a tecla seguinte se perdia sem erro; custou uma luta contra
  o chefe em que nenhum golpe saía. É preciso `select("#", ...)`. E apagar de uma lista enquanto se anda por ela, que só dá certo de trás para a frente.
- **Número:** a mesma conta dá o mesmo resultado em toda rodada. O jogo não usa seno nem sorteio, para isso não depender da máquina.
