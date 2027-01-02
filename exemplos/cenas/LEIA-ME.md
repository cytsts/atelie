# Cenas de prova

Duas cenas pequenas em 3D para testar o motor: um vale com uma casa à beira do lago, e a sala dessa casa. Saem iguais em toda volta, e por
isso servem para comparar fotos e tempos.

![O vale de manhã e à noite; a sala à tarde e à noite](../../docs/imagens/cenas.jpg)

```
build/cenas/cenas                                  # abre a janela no vale
build/cenas/cenas dentro 19                        # abre na sala, às 19 horas
build/cenas/cenas --sem-janela foto.png fora 6.7   # guarda a foto e diz quanto cada etapa custou à placa de vídeo
```

Para saber se uma mudança mexeu nelas, use o [comparador](../../docs/comparar.md).

| Tecla | O que faz |
|---|---|
| **1** e **2** | vale e sala |
| **W A S D** ou setas; **Shift** | andar; correr |
| botão esquerdo e mouse | olhar em volta; **Esc** solta o mouse |
| **Q** e **E**; **T** | mudar a hora; deixar o tempo passar |
| **F1** | painel de ajustes: [nível de qualidade](../../docs/qualidade.md), hora, luz, névoa, nuvens e vento, com o tempo de cada etapa |
| **H**, **F11**, **Esc** | esconder os textos, tela cheia, sair |

![O painel de ajustes aberto sobre o vale](../../docs/imagens/painel.jpg)

O painel volta cada ajuste ao valor de partida e copia o que mudou, para levar ao código. `--sem-janela --painel foto.png` guarda a foto com ele aberto.

## De onde vem a arte

Nada foi baixado. Casa, móveis, árvores, capim, montanhas e texturas são calculados por este código, que tem a licença do projeto (MIT). A letra
dos textos é a Noto Sans, a mesma do motor, já em [CREDITOS.md](../../CREDITOS.md). As contas do céu, do brilho e dos cantos escuros seguem artigos
públicos, citados onde aparecem.

## Onde está cada coisa

| Arquivo | O que tem |
|---|---|
| `shapes` | as formas simples: caixa, viga, pedra, tubo, bola e folha, e o sorteio que sempre dá o mesmo resultado |
| `house`, `room`, `trees`, `lake` | a casa, a sala, as árvores e o vale montado com eles; `lake` também diz onde se pisa e o que barra o passo |
| `sky` | a cor do céu, do sol e da lua em cada hora, feita no processador |
| `stage` | o desenho na placa de vídeo: sombra do sol, reflexo, cantos, cena e tela |
| `shaders/` | as sombras dessas etapas |
| `main.cpp` | teclas, janela e foto |

## O que ainda não faz

- Só rodou no Linux desktop. O nível `celular` tem menos efeitos, mas ainda não foi medido em um.
- A parede para quem anda, mas móvel, cerca e árvore não: a colisão de verdade é outra tarefa.
- Dentro da sala, a luz que entra pelas janelas é uma aproximação: não rebate de parede em parede.
