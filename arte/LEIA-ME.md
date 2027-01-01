# Arte e som de começo

Para começar um jogo sem parar para desenhar. Tudo foi feito por código, aqui, sem baixar nada, e é de **domínio público (CC0 1.0)**: use, mude e
venda, sem pedir e sem precisar citar. Os programas que desenham são MIT, como o resto do projeto.

```
python3 arte/fazer.py escrever     # faz tudo de novo, em dez segundos; só precisa do Python
python3 arte/fazer.py conferir     # diz se o que está gravado é o que o gerador faz
```

O resultado é sempre igual, byte a byte, na mesma versão da zlib. Com outra, o PNG pode sair apertado de outro jeito, com os mesmos pontos: é
pelos pontos que se confere.

## O que há

As bordas são lisas: abra as imagens com `Filter::Linear`. Os números contam da esquerda para a direita e de cima para baixo, a partir do zero.

| Arquivo | Quadro | O que tem |
|---|---|---|
| `azulejos/terrenos.png` | 64 × 64, 16 por fileira, beira 2, espaço 4 | quatro terrenos, [abaixo](#azulejos) |
| `azulejos/empurra-caixas.png` | 64 × 64, 8 por fileira, beira 2, espaço 4 | chão, parede, alvo, caixa, caixa no alvo, buraco, gelo, porta |
| `personagens/heroi.png`, `heroina.png`, `anciao.png`, `guarda.png` | 64 × 80, 6 por fileira | vistos de cima: uma fileira por direção, com parado, piscando e quatro de andar |
| `personagens/heroi-de-lado.png` | 96 × 96, 8 por fileira | herói de plataforma, virado para a direita; `flip_x` o vira |
| `personagens/inimigos.png` | 64 × 64, 4 por fileira | geleia, morcego e besouro, uma fileira cada |
| `mesa/pecas.png` | 96 × 96, 8 por fileira | claras em cima e escuras embaixo: pedra e dama das damas; peão, torre, cavalo, bispo, dama e rei |
| `mesa/tabuleiro-madeira.png`, `tabuleiro-verde.png` | 832 × 832 | casas de 96, com moldura de 32; a1 é escura |
| `mesa/baralho.png` | 160 × 224, 13 por fileira | do ás ao rei: copas, ouros, paus, espadas. Depois: verso, coringa vermelho, coringa escuro e carta em branco |
| `mesa/domino.png` | 96 × 176, 7 por fileira | 0-0, 0-1 até 0-6, 1-1 até 6-6, e o verso no número 28 |
| `tela/botoes.png` | 96 × 64, 4 por fileira | verde, azul, vermelho e amarelo; em cada um: normal, escolhido, apertado, desligado |
| `tela/paineis.png` | 96 × 96, 3 por fileira | claro, escuro e de madeira |
| `tela/icones.png` | 64 × 64, 12 por fileira | 48 ícones, na ordem de `ICONS`, em [screen.py](gerador/screen.py) |
| `sons/*.wav` | | 28 sons curtos; para que serve cada um está em [fichas.toml](fichas.toml) |
| `musicas/passeio.wav`, `aventura.wav` | | 18 e 19 segundos, que repetem sem emenda |

Os personagens têm ao lado a [folha de quadros](../docs/animacao-em-quadros.md), pronta para `load_frames`: `anda-baixo`, `para-esquerda` e as outras; no
herói de lado, `para`, `anda`, `pula`, `cai`, `pousa`, `golpe` e `machuca`. O pé no chão avisa `passo`, e a espada, `golpe`.

Botão e painel se esticam pelo meio: os 24 pontos de cada lado ficam como estão.

## Azulejos

Cada terreno ocupa 64 números seguidos: os 47 da regra `"vizinhos"`, os 16 da regra `"lados"`, que fazem uma faixa estreita, e um cheio, enfeitado.
Ponha o enfeitado numa camada por cima: na mesma, ele não conta como terreno, e os vizinhos abririam borda em volta dele.

| Terreno | `"vizinhos"`, a partir de | `"lados"`, a partir de | Enfeitado |
|---|---|---|---|
| grama | 0 | 47, cerca viva | 63, flores |
| terra | 64 | 111, trilha | 127, pedras |
| pedra | 128 | 175, muro | 191, rachada |
| água | 192 | 239, canal | 255, flor na água |

[azulejos/ilha.mapa.toml](azulejos/ilha.mapa.toml) é um mapa pequeno com os oito já declarados: copie e pinte por cima. As regras estão em
[docs/mapa-de-azulejos.md](../docs/mapa-de-azulejos.md).

## Letras

A letra é a que o motor já usa, a [Noto Sans](../motor/fonts/NotoSans-Regular.ttf), com licença SIL Open Font 1.1: pode ir no jogo, com
[o texto da licença](../motor/fonts/NotoSans-OFL.txt) junto, e não pode ser vendida sozinha. O teste confere que ela tem todas as letras com
acento do português. As letras e os números das cartas e dos tabuleiros foram desenhados com ela; a licença dela não passa para a imagem.

## Ficha de cada arquivo

Toda imagem, som, letra ou modelo do repositório precisa de autor, origem e licença. Sem isso, `python3 ferramentas/conferir.py licencas` reprova, e o
validador também. A ficha fica num `fichas.toml`, na pasta do arquivo ou numa de cima:

```toml
[[arquivo]]
nome = "sons/vento.wav"                        # a partir da pasta da ficha
autor = "Quem fez"
origem = "https://exemplo.org/vento"           # a página, ou o programa deste repositório que o fez
licenca = "CC-BY-4.0"                          # arte e som: CC0-1.0, CC-BY-4.0 ou CC-BY-SA-4.0. Letra: OFL-1.1 ou CC0-1.0
para = "o vento da montanha"
```

Um jogo que copia um arquivo daqui leva a ficha junto, para a pasta dele. Só as fotos de `docs/` não precisam. O [fichas.toml](fichas.toml) desta pasta sai do
gerador: arte de outra pessoa vai em outra pasta, com a ficha dela.

O conferidor vê se a ficha está completa e se a licença pode entrar. Não sabe se ela é verdade: isso fica para quem revisa.

## Mudar

| Para | Abra |
|---|---|
| as cores de tudo | `PALETTE`, em [draw.py](gerador/draw.py) |
| azulejos e empurra-caixas | [tiles.py](gerador/tiles.py) |
| pessoas, herói e inimigos; uma pessoa nova é uma linha em `PEOPLE` | [people.py](gerador/people.py) |
| peças, baralho e dominó | [games.py](gerador/games.py) |
| botões, painéis e ícones | [screen.py](gerador/screen.py) |
| sons e músicas | [sounds.py](gerador/sounds.py) |

Depois rode `fazer.py escrever` e **olhe a imagem**: o teste confere que ela é a do gerador, não que está bonita.
