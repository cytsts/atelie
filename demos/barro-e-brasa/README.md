# Barro e Brasa

O grande forno de uma olaria debaixo do morro se apagou. Moringa, uma moringa de barro com uma brasa dentro, acorda no nicho e vai acendê-lo de novo.
É o minimetroidvania das [onze demos](../../docs/demos.md): salas ligadas, três habilidades que abrem caminho, mapa, um chefe e pontos de salvar.

## As regras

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

**Nunca se fica preso.** O teste [route.lua](testes/route.lua) percorre todos os estados possíveis, lugar e o que já se tem, e prova que de cada um se chega ao fim
e que nenhuma habilidade é precisa antes de se poder pegá-la. O caminho que ele percorre está em [regras/route.lua](regras/route.lua), e tem duas partes:

- **Portas e peso saem do desenho.** O teste inunda os azulejos de cada ligação com cada porta e cada chão rachado fechado e aberto, na ida e na volta, e
  compara com o que está escrito. Porta a mais, chão rachado que sumiu ou coisa atrás de uma porta: ele diz em que ligação.
- **Duplo e garra estão escritos à mão**, porque são pulo, e a conta não tem física. Quem prova que os pulos cabem é o [percurso gravado](#testar). Que não
  se passa sem a habilidade, ninguém mede: ao mexer numa beira, confira jogando.

## Como jogar

| Para | Teclado | Controle | Mouse ou dedo |
|---|---|---|---|
| andar | **A** e **D**, ou as setas | direcional ou alavanca | arrastar para o lado |
| pular; segure para ir mais alto | **Espaço** | **A** | tocar |
| golpear com a brasa | **E** ou **Enter** | **X** | tocar num bicho, num jarro ou numa alavanca, de perto |
| descer da tábua; com o Peso, no ar, cair com força | **S** | para baixo | arrastar para baixo |
| mapa e pausa | **Esc** | **Start** | o botão **Mapa** |

As teclas de andar, pular e golpear se trocam em **Opções**, e as dicas do jogo mostram as escolhidas. Nas telas, **B** volta, como **Esc** e **Start**: fecha o mapa, na do achado o abre, e na do fim vai para o menu.

A partida se guarda ao começar, nos forninhos, quando o Fole cai e no fim. Quem sai antes volta ao último guardado. Depois do fim, **Continuar** segue a mesma partida, para achar o que faltou.

Brasas são a vida. Jarro devolve uma; forninho devolve todas e guarda a partida. Cada cântaro, e há dois, aumenta uma para sempre. Espinho, água e brasa do
chão tiram uma e devolvem a Moringa ao último chão firme. Apagou, ela acorda no último forninho, e a partida volta à última guardada: a que
se guardou ali ou, depois que o Fole cai, a da vitória, com as brasas daquela hora.

| Bicho | O que faz |
|---|---|
| Caco, `k` | anda de um lado a outro, e vira na beira |
| Pingo, `p` | voa, persegue quem chega perto e volta para casa |
| Bolota, `g` | agacha, e salta para cima de quem viu |
| Fuligem, `f` | parada; incha, e cospe para onde a Moringa estava |
| O Fole, `X` | o chefe: sopro rente ao chão, salto que levanta poeira e chuva de fuligem. Três fases, e todo golpe avisa |

Na última fase o sopro vem em dobro: pule, pouse e pule de novo.

## Testar

Da raiz do repositório, depois de compilar:

```bash
build/jogador/jogador demos/barro-e-brasa                      # jogar
build/nucleo/testar demos/barro-e-brasa                        # as regras e o caminho
python3 ferramentas/conferir.py demo demos/barro-e-brasa       # tudo o que se cobra de uma demo: também o percurso do menu ao fim, nos dois idiomas, e o pacote exportado
python3 testes/jogador/barro.py build/testes/jogador/atelie_walk_test motor/fonts/NotoSans-Regular.ttf    # o que só esta tem: sem efeitos, só com o dedo, pausa em todo momento, entradas ao acaso
python3 ferramentas/exportar.py build/jogador/jogador demos/barro-e-brasa
```

[testes/percurso.txt](testes/percurso.txt) é uma partida inteira: as quinze salas, as três habilidades, as três portas, os dois cântaros, o chefe e o fim, com uma ida ao menu e uma saída no meio. Dura três minutos, porque
quem a joga sabe o caminho. Mudou o jogo de propósito? `--refazer` no fim do comando do `barro.py` joga de novo e grava outra. Se um pulo deixa de caber, ele diz em que sala parou.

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
- **Uma sala nova** e **um inimigo novo** têm [receita](#receita-uma-sala-nova).
- **Os números** dos bichos, do chefe e da Moringa estão em `fichas/`, com limite e explicação.
- **A arte** sai de `arte/pintar.py`, e **o som**, de `arte/toques.py`, em Python puro. Arquivo novo pede a ficha dele em `fichas.toml`.

### Receita: uma sala nova

O exemplo é `b6`, à esquerda do Mirante. As pastas são as desta demo.

1. **Escolha o lugar.** O mapa da pausa tem 7 telas de largura e 4 de altura, e cada casa é de uma sala só. Há as de 1 por 1, 2 por 1 e 1 por 2 telas; outro tamanho
   pede outro `mapas/limite-LARGURAxALTURA.mapa.toml`, que é o que para a câmera na beira. O jogo tem de 12 a 16 salas, e hoje são 15.
2. **`salas/mundo.txt`:** uma linha: nome, lugar, tamanho e área: `b6  0 0  1 1  barreiro`.
3. **`salas/b6.txt`:** 11 linhas de 20 letras por tela. Copie uma sala e mude. Ponha `#` em toda a beira, menos na passagem.
4. **A sala vizinha:** abra a mesma passagem na beira dela, nas mesmas fileiras. Em `b5.txt`, as fileiras 4 a 6, contando do zero, passam a começar com `.`.
5. **`regras/route.lua`:** em `route.places`, o lugar, com uma casa vazia dele: `b6 = {at = {10, 6}},`. Em `route.links`, a ligação, com o que pede para ir e
   para voltar: `{"b5", "b6", "", ""},`. Uma parte que só se alcança com habilidade é outro lugar, como `b1.alto`. Cântaro a mais também
   muda `most_jugs`, em `regras/state.lua`, e pede mais uma brasa em `telas/placar.tela.toml`, com a caixa `canto` mais larga: o `testar` diz quanto.
6. **Confira:** `build/nucleo/testar demos/barro-e-brasa`. Ele diz a sala, a linha e a coluna do que não casa. Depois o `barro.py`, dos comandos acima: a passagem nova
   pode ter mudado o percurso. E ande até lá, para saber se os pulos cabem.

### Receita: um inimigo novo

O exemplo é o `tatu`, que só anda.

1. **`regras/rooms.lua`:** uma letra livre, em dois lugares: `t = "foe"` em `rooms.legend` e `t = "tatu"` em `rooms.foes`.
2. **`regras/foes.lua`:** em `foes.size`, a meia largura e a altura, a partir do pé: `tatu = {8, 11}`. E a função do passo dele, junto das outras:

   ```lua
   function steps.tatu(foe, card, world, _, dt)
     local ahead = foe.x + foe.way * 9
     if world.solid(ahead, foe.y - 6) or not world.solid(ahead, foe.y + 4) then foe.way = -foe.way end
     foe.x = foe.x + foe.way * card.velocidade * dt
     foe.look = "tatu"                                      -- o nome dos quadros
   end
   ```

   Para atirar, ela devolve um tiro, como a da `fuligem`. Todo ataque avisa antes, pelo tempo `aviso` da ficha.
3. **`fichas/bicho.fichas.toml`:** os números dele. O que não se escreve fica com o padrão de `bicho.tipo.toml`.

   ```toml
   [tatu]
   vida = 4
   velocidade = 20
   ```
4. **`arte/pintar.py`:** uma função que desenha um quadro de 24 por 24, com o pé embaixo no meio, virado para a direita. Ela entra **no fim** de `FOES`, e os
   quadros dela, em `everything`, na lista de `bichos.quadros.toml`: `"tatu": (f(10), 1, True)`. O número é o lugar em `FOES`, do zero. Depois:
   `python3 demos/barro-e-brasa/arte/pintar.py`.
5. **Uma sala:** ponha a letra no desenho, com chão embaixo. Se ele voa, ponha a letra ao lado de `p` no teste "o que fica no chão", de `testes/rooms.lua`.
6. **Confira:** `build/nucleo/testar demos/barro-e-brasa`. Bicho sem ficha, sem tamanho ou sem quadros cai em `testes/foes.lua`. Depois o `barro.py`: numa sala do percurso, ele
   atrapalha quem joga, e o percurso pede `--refazer`.

| Pasta | O que tem |
|---|---|
| `regras/` | a conta: salas, estado, Moringa, bichos, chefe, câmera e mapa. Não conhece tela, som nem tecla |
| `scripts/` | `jogo.lua` liga tudo a cada passo; `view.lua` monta a sala; `hud.lua` escreve por cima; `controls.lua` lê o que a pessoa pediu; `menu.lua`, o que o menu desta tem a mais |
| `comum/` | menu, pausa e pincel, iguais em todas as demos |
| `testes/` | os das regras; `apoio/player.lua` é quem joga o percurso, e `apoio/watch.lua`, quem vigia as entradas ao acaso |

## O que a linguagem precisou

- **Foi fácil:** ler a sala em texto, com `ler_texto`; corrotina, que deixou o percurso escrito de cima para baixo; tabela com metatabela, que fez a
  ficha parecer um registro comum.
- **Faltou:** um tipo de registro com campos certos. Um nome errado, como `h.saf`, é `nil` e segue em silêncio. E conferir, antes de rodar, que todo texto
  citado existe no idioma.
- **Ficou feio:** lista de argumentos com um vazio no meio. `ipairs{...}` para no primeiro `nil`, e a tecla seguinte se perdia sem erro; custou uma luta contra
  o chefe em que nenhum golpe saía. É preciso `select("#", ...)`. E apagar de uma lista enquanto se anda por ela, que só dá certo de trás para a frente.
- **Número:** a mesma conta dá o mesmo resultado em toda rodada. O jogo não usa seno nem sorteio, para isso não depender da máquina.

## Créditos

Escrito do zero para o Ateliê, com licença MIT, como a arte, os sons e as músicas, que são feitos por código daqui. O gênero vem de *Metroid*, de 1986, e de
*Castlevania: Symphony of the Night*, de 1997; nada deles foi copiado.
