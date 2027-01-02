# Não desenhar o que está tapado

Numa cena grande, a maior parte das peças está atrás de outra: a parede tapa a sala, o morro tapa a vila. O motor não desenha essas. Quem faz a
conta é a placa de vídeo, a cada quadro, e nada pisca quando a câmera vira: a peça que aparece na quina é desenhada no mesmo quadro.

Vale para tudo o que o [`Models`](modelos.md) desenha, menos a [malha com ossos](#o-que-ainda-não-faz). Ligado, a foto é a mesma de quando tudo é
desenhado, ponto por ponto.

```
build/modelos/modelos                            # as colunas; [T] liga e desliga, e a linha de cima conta as cópias à vista
build/modelos/modelos --sem-janela foto.png      # a foto e o custo, sem as cópias tapadas
build/modelos/modelos --sem-janela --tapadas foto.png   # o mesmo com elas: a foto tem de sair igual
```

## Como funciona

Cada modelo tem uma caixa que guarda todos os pontos dele. A cada quadro, a placa:

1. desenha as cópias que apareciam no quadro anterior e ainda estão na tela;
2. com o fundo desse desenho, monta uma pirâmide: cada ponto dela guarda o fundo mais distante de um pedaço da tela, e cada nível tem a metade do
   de baixo;
3. leva a caixa de cada cópia para a tela e olha, na pirâmide, os quatro pontos que guardam o retângulo dela: se o ponto mais perto da caixa está
   atrás do fundo mais distante dali, a cópia está tapada;
4. desenha, no mesmo quadro, as que não estão tapadas e ainda não foram desenhadas.

O passo 4 é o que não deixa piscar: quem estava escondido e apareceu entra no quadro em que apareceu. O que deixou de aparecer sai no quadro
seguinte. A conta sempre erra para o lado de desenhar: a caixa é maior que a peça, o retângulo leva uma folga, e a caixa que encosta em quem olha
não é julgada.

A placa também escolhe a versão de longe e deixa de fora o que está fora da tela, com a mesma conta que o processador fazia. O processador só
entrega a lista das cópias.

## Usar no seu programa

```cpp
models.draw(cmd, frame, camera, day, copies, color, depth);   // as telas chegam soltas, prontas para o desenho, e saem presas
```

É o mesmo `draw` de [modelos.md](modelos.md), com as telas no lugar da largura e da altura: a placa precisa do fundo entre uma passada e a outra.
Por padrão as telas são limpas antes; com `LOAD_ACTION_LOAD` no fim, o que já estiver nelas fica, e também tapa.

| Em `Models` | O que é |
|---|---|
| `hide_covered` | `false` desliga: o processador escolhe, como antes, e o que está tapado é desenhado |
| `cannot_hide` | vazio se a placa pode escolher; senão, o que falta a ela. O desenho cai sozinho no de antes |
| `count` | cópias, triângulos e desenhos. Com a placa escolhendo, chega dois quadros depois; `late` são as do passo 4 |
| `recount()` | espera a placa e traz a conta do quadro que acabou de ser desenhado: para teste e medida, não para o jogo |

A conta só com números, sem placa, está em [hidden.h](../motor/include/atelie/hidden.h): a caixa, o retângulo dela na tela, a pirâmide e o nível
em que se olha. As sombras de conta, em `motor/shaders/Hidden*.fsl`, fazem o mesmo.

## Quanto custa

Medido em 31/12/2026, numa RTX 3070 com um Ryzen 7 5700G, em 1600 × 900.

Cem mil caixas e pilares atrás de uma parede de 16 m, com `build/hidden/atelie_hidden --sem-janela --medir 100000`:

| De onde se olha | Quem escolhe | Placa de vídeo | Cópias desenhadas | Triângulos |
|---|---|---|---|---|
| de cara para a parede | processador | 1,09 ms | 43.829 | 1,71 milhão |
| de cara para a parede | placa | 0,39 ms | 2.322 | 0,10 milhão |
| pela ponta da parede | processador | 1,20 ms | 67.135 | 2,63 milhões |
| pela ponta da parede | placa | 0,48 ms | 4.215 | 0,17 milhão |
| de cima | processador | 1,11 ms | 87.078 | 3,42 milhões |
| de cima | placa | 0,66 ms | 14.265 | 0,56 milhão |

No processador, o quadro leva de 0,65 a 0,95 ms quando ele escolhe, e 0,63 ms quando só entrega a lista.

As colunas de [modelos.md](modelos.md), 2.084 cópias com quatro amostras por ponto:

| Versões de longe | Tapadas | Placa de vídeo | Cópias desenhadas | Triângulos |
|---|---|---|---|---|
| sem | desenhadas | 17,3 ms | 1.808 | 133,7 milhões |
| sem | de fora | 6,6 ms | 718 | 53,5 milhões |
| com | desenhadas | 0,46 ms | 1.808 | 2,6 milhões |
| com | de fora | 0,49 ms | 725 | 1,6 milhão |

**Nem sempre compensa.** Montar a pirâmide custa perto de 0,1 ms nessa tela, e mais numa maior ou com várias amostras: em 3840 × 2160, as colunas
com versões de longe passam de 1,6 para 1,8 ms. Quando o desenho já é leve, ou quase nada está tapado, desligue com `hide_covered`. Com vinte mil
caixas vistas de cima, por exemplo, foram 0,25 ms sem e 0,29 ms com.

## O que a placa precisa

Sombra de conta e desenho indireto que começa em qualquer cópia (`drawIndirectFirstInstance`, no Vulkan). A RTX 3070 e a placa imitada pelo
processador, o lavapipe, têm os dois, e passam pelo mesmo caminho nos testes. Onde faltar, `cannot_hide` diz o quê, e o processador escolhe como
antes: a imagem é a mesma, só com mais desenho. O teste `hidden-fallback` força esse caminho.

## O que ainda não faz

- **Malha com ossos não é julgada.** O que a pele dobrada ocupa não cabe na caixa da malha parada. As cópias dela, com pose ou sem, continuam
  escolhidas pelo processador, pela bola que guarda a [pose](animacao.md#na-placa), e vão junto com o passo 1: tapam as outras, e nenhuma é dada como tapada.
- **A lista inteira sobe todo quadro.** Cem mil cópias são 0,6 ms de processador. Guardar na placa o que não mudou fica para quando pesar.
- **Cada versão de cada modelo é um desenho,** mesmo vazio. Com centenas de modelos diferentes, são muitos desenhos de nada.
- **O primeiro quadro desenha tudo:** ainda não há quadro anterior. O mesmo vale, uma vez, quando a lista de cópias passa do lugar guardado na placa, que
  tem folga de metade. Depois de um modelo novo, ou de ligar de novo, a placa parte da lista antiga do que se via: a imagem continua certa.
- **A cópia é conhecida pelo lugar na lista.** Se a ordem muda de um quadro para o outro, a imagem continua certa, mas mais cópias caem no passo 4.
- **Uma vista por quadro:** cada `Models` guarda um só quadro anterior. Sombra e reflexo, quando usarem isto, pedem um para cada vista.
- **Celular:** nada disto foi medido no Android.
