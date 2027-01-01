# Mapa de azulejos

Uma fase feita de azulejos: uma grade por camada, que cresce para qualquer lado, pintada por comandos que acertam a borda sozinhos. O mapa é um
arquivo de texto, feito para o git: mudar um azulejo muda uma linha. Para pintar com o mouse, na janela do editor, veja [montar-2d.md](montar-2d.md); aqui estão o dado, as operações, o arquivo e
o desenho. Por enquanto no Linux.

![A ilha do exemplo, com grama, caminho, lago e uma casa de muro de pedra; e um mapa de mil por mil, visto de longe](imagens/mapa-de-azulejos.jpg)

```
build/azulejos/azulejos                              # a ilha da foto, na janela
build/azulejos/azulejos --sem-janela foto.png        # guarda a foto
build/azulejos/azulejos --sem-janela --mil foto.png  # um mapa de 1000 × 1000, e diz quanto custou
build/nucleo/mapa fase.mapa.toml                     # confere um mapa e diz cada defeito com a linha
build/nucleo/mapa --comandos                         # a lista dos comandos
```

Na janela, **W A S D** andam e **Q** e **E** mudam o zoom. A moldura clara marca o lugar do meio da tela: **1** pinta grama nele, **2** caminho,
**3** muro, **X** apaga, **B** é o balde, **Z** desfaz e **Y** refaz. **T** troca para o mapa de mil por mil. As teclas chamam os mesmos comandos
que a ferramenta. Toda a arte é feita por código; nada foi baixado.

## Como é

- **Lugar:** uma casa da grade, `[x, y]`, com números inteiros e y para baixo. Vai de -1 000 000 a 999 999 nos dois sentidos, e não há tamanho de
  mapa a dizer: o que não foi pintado não existe nem ocupa memória.
- **Azulejo:** um número, a partir de zero, que diz qual pedaço da folha vai no lugar. -1 é o lugar vazio.
- **Folha:** a imagem com os azulejos em grade. O mapa diz o arquivo, o tamanho de um azulejo, quantos há por fileira, a beira da folha e o espaço
  entre dois vizinhos. O número do azulejo conta da esquerda para a direita e de cima para baixo. Um mapa usa uma folha.
- **Camada:** uma grade, com número fixo, nome, ordem e se aparece. A de ordem maior fica na frente.
- **Terreno:** um grupo de azulejos seguidos na folha que é a mesma coisa com bordas diferentes, como grama ou muro. Quem pinta escolhe o terreno, e
  o Ateliê escolhe o azulejo olhando os vizinhos. O terreno também diz se é **sólido**.

O que machuca, o lado que não se atravessa, as regiões, o fundo, a volta e as passagens para outro mapa estão em
[mapa-para-o-jogo.md](mapa-para-o-jogo.md), com os comandos e os campos deles.

Um azulejo ocupa na cena o tamanho que tem na folha, em pontos. Quantos pontos valem um metro é o projeto que diz, como nas
[imagens 2D](imagens-2d.md#medidas); no exemplo, um azulejo de 16 pontos vale um metro.

## A borda que se acerta sozinha

Pintar, apagar ou preencher reacerta o lugar e os vizinhos dele que são de terreno, na mesma operação. Vizinho é quem está na mesma camada e tem um
azulejo do mesmo terreno. Azulejo posto pelo número, fora de todo terreno, fica como a pessoa deixou. Há três regras:

| Regra | Azulejos na folha | O que olha |
|---|---|---|
| `"um"` | 1 | nada: o terreno é um azulejo só, e serve para marcar o que é sólido |
| `"lados"` | 16 | os quatro lados. Serve para muro, cerca, caminho e cano |
| `"vizinhos"` | 47 | os quatro lados e os quatro cantos. Serve para chão com beira, como grama sobre água |

Na regra dos **lados**, a posição do azulejo dentro do grupo é a soma de: 1 se há vizinho em cima, 2 à direita, 4 embaixo, 8 à esquerda. O azulejo
0 é o sozinho e o 15 é o cercado.

Na regra dos **vizinhos**, cada um dos oito vale um número, a partir de cima e no sentido do relógio: em cima 1, em cima à direita 2, à direita 4,
embaixo à direita 8, embaixo 16, embaixo à esquerda 32, à esquerda 64, em cima à esquerda 128. Um canto só conta quando os dois lados dele também são
do terreno. Das 256 somas sobram 47, e o azulejo de cada uma fica na folha em ordem crescente da soma:

```
 0  1  4  5  7 16 17 20 21 23 28 29 31 64 65 68 69 71 80 81 84 85 87 92 93 95 112 113 116 117 119 124 125 127
 193 197 199 209 213 215 221 223 241 245 247 253 255
```

O primeiro é o sozinho e o último, o cercado por todos os lados. Quem desenha a folha por código usa `around_mask(posição)`, que devolve a soma, como
faz [o exemplo](../exemplos/azulejos/art.cpp). Os grupos de dois terrenos não podem se cruzar na folha.

## Comandos

Escrevem-se como os [da cena](comandos.md): o nome e `campo=valor`. Cada um confere os limites antes de mexer, e se não dá certo nada muda.

| Comando | O que faz |
|---|---|
| `pintar camada= em= [ate=] azulejo=` ou `terreno=` | põe um azulejo, ou um terreno, num lugar ou no retângulo de `em` a `ate` |
| `apagar camada= em= [ate=]` | esvazia um lugar ou um retângulo |
| `preencher camada= em= azulejo=` ou `terreno=` | o balde: troca o lugar e todos os que encostam nele pelos lados e são iguais a ele |
| `camada numero= [nome=] [ordem=] [visivel=]` | cria uma camada, ou muda uma |
| `terreno numero= [regra=] [primeiro=] [nome=] [solido=]` | cria um tipo de terreno, ou muda um. O novo pede `regra` e `primeiro` |
| `folha [arquivo=] [azulejo=] [colunas=] [beira=] [espaco=]` | diz qual é a folha e como ela é cortada |
| `nomear nome=` e `anotar nota=` | o nome do mapa e um recado nele |

```
build/nucleo/mapa --novo fase.mapa.toml 'folha arquivo="arte/chao.png" colunas=16' 'terreno numero="grama" regra="vizinhos" primeiro=1' \
    'camada numero="chao"' 'pintar camada="chao" em=[0, 0] ate=[19, 11] terreno="grama"'
build/nucleo/mapa --fazer fase.mapa.toml 'apagar camada="chao" em=[4, 4] ate=[6, 5]'
```

Os comandos de uma chamada valem todos ou nenhum. A resposta diz quantos lugares mudaram.

O **balde** anda pelos lados, e não pelos cantos: não vaza de uma área fechada por uma diagonal. Ele não sai do retângulo que guarda o que já foi
pintado, em todas as camadas: numa área aberta, enche até essa beira e para. Num terreno, troca a área inteira do terreno, sem ligar para a borda
de cada lugar. Uma operação alcança até quatro milhões de lugares.

No programa, o `MapEditor` roda as mesmas linhas e guarda o desfazer:

```cpp
#include "atelie/tilemap_commands.h"

MapEditor editor;                                                 // ou MapEditor(*TileMap::load("fase.mapa.toml", flaws))
editor.run("camada numero=\"chao\"");
Answer a = editor.run("pintar camada=\"chao\" em=[3, 4] terreno=\"grama\"");  // a.ok, e em a.said quantos lugares mudaram
editor.undo(), editor.redo();
editor.run({"apagar camada=\"chao\" em=[3, 4]", "pintar camada=\"cima\" em=[3, 4] azulejo=80"});  // todos ou nenhum, e um desfazer tira os dois
```

Cada passo guarda só os lugares que mudaram, com o azulejo de antes e o de depois. `teach` ensina um comando do jogo, como na cena. Quem não quer
desfazer chama as operações direto no `TileMap`: `paint`, `paint_terrain`, `erase`, `fill` e `fill_terrain`, em
[tilemap.h](../nucleo/include/atelie/tilemap.h).

## O arquivo

Texto, no jeito do [arquivo de cena](formato-da-cena.md), com o nome terminado em `.mapa.toml`. Qualquer leitor de TOML o abre.

```toml
# SPDX-License-Identifier: MIT

[mapa]
formato = 1
nome = "Ilha"
folha.arquivo = "arte/ilha.png"
folha.azulejo = [16, 16]
folha.colunas = 16
folha.beira = 0
folha.espaco = 0

[terreno.grama]
nome = "Grama"
regra = "vizinhos"
primeiro = 1

[terreno.muro]
regra = "lados"
primeiro = 48
solido = true

[camada.chao]
nome = "Chão"
ordem = 0
y0.x0 = [11, 32, 32, 32, 32, 27]
y1.x0 = [13, 47, 47, 47, 47, 43]
y1.x16 = [47, 43]
```

Cada linha de azulejos é uma fileira de um pedaço de 16 lugares: `y1.x16` é a fileira 1, a partir do lugar 16. O vazio do fim da linha não se
escreve, e fileira vazia não tem linha. É isso que serve ao git:

- **Mudar um azulejo muda uma linha**, a da fileira dele. Se a borda de um vizinho mudar junto, muda a linha desse vizinho, e mais nenhuma.
- **Há um jeito só de escrever cada mapa.** A ordem é fixa: o mapa, os terrenos e as camadas pelo número fixo, as fileiras de cima para baixo e da
  esquerda para a direita. Ler e gravar devolve o mesmo arquivo, byte a byte, e duas pessoas que chegam ao mesmo mapa gravam o mesmo arquivo.
- **Crescer para o lado não mexe no que havia.** Pintar à esquerda do lugar zero cria linhas `x-16`; as outras ficam como estavam.

Comentário só no topo, como o da licença; o resto se perderia ao gravar, e por isso é recusado: o recado vai no campo `nota`.

Arquivo estragado dá erro com a linha, e o arquivo de antes fica:

```
fase.mapa.toml: linha 25, camada.chao, y1.x7: a fileira se escreve y0.x16 = [1, 2, 3]: a fileira, e o lugar em que o pedaço começa, que é múltiplo de 16
fase.mapa.toml: linha 14, terreno.areia, primeiro: os azulejos de 1 a 47 já são do terreno grama
```

São recusados também: campo repetido ou desconhecido, número com vírgula onde vai inteiro, texto que não é UTF-8, a marca invisível do começo (BOM),
sobra de briga do git e formato mais novo do que o programa conhece. `mapa --arrumar` regrava no jeito certo um arquivo escrito à mão.

## Sólido

`TileMap::solid(x, y)` diz se o lugar está fechado dos quatro lados, como o de um azulejo de terreno com `solido = true`, em alguma camada. Para andar
de um lugar a outro, pergunte `can_go`: veja [as regras](mapa-para-o-jogo.md#as-regras). Azulejo solto que barra a passagem entra num terreno de regra `"um"`.
`TileMap::solid_blocks()` devolve todos eles juntados em retângulos, e `add_solids` os
põe na [física em 2D](fisica-2d.md#o-mapa-vira-chão): poucas caixas grandes em vez de uma por azulejo, com o chão e o teto sem emenda. Num projeto isso é
sozinho, e a peça do mapa ainda diz que terrenos são [rampa ou plataforma de um lado só](fisica-na-cena.md#o-mapa).

## Desenhar

```cpp
#include "atelie/sprite_renderer.h"
#include "atelie/tilemap.h"

int sheet = on_gpu.add_file(map.tiles.file, Filter::Point);       // em open()

sprites.list.clear();                                             // a cada quadro
show(map, sprites, camera, scene_width(), scene_height(), sheet);  // só o que a câmera vê
sprites.list.push_back({.image = hero, .at = where});             // e o resto da cena
sprites.arrange(camera, on_gpu.sheets, scene_width(), scene_height());
on_gpu.draw(cmd, frame, sprites, scene_width(), scene_height());
```

`show` põe na lista das [imagens 2D](imagens-2d.md) os azulejos que estão na tela, e só eles: o custo é o da tela, e não o do mapa. Vale com zoom, giro e
paralaxe. Cada camada do mapa vai para a camada de `Sprites` que tem o mesmo número fixo no nome; se não há, é criada, e segue a ordem e a paralaxe do
mapa. Quem quer outras cria antes a camada de `Sprites` com esse nome.

Não há costura: cada azulejo fica em lugar inteiro, apoiado no canto, e dois vizinhos dividem o mesmo canto. O último argumento de `show` é onde
fica o canto do lugar `[0, 0]`, em pontos da cena, para quem precisa do mapa em outro ponto.

## Quanto custa

Medido em 31/12/2026, numa RTX 3070 com um Ryzen 7 5700G, com outros programas usando a máquina. O mapa tem 1000 × 1000 lugares e quatro camadas, com
água, grama, caminhos e muros: 1,7 milhão de azulejos.

| O que se vê, em 1920 × 1080 | Azulejos na tela | Escolher | No processador, ao todo | Na placa de vídeo | Desenhos |
|---|---|---|---|---|---|
| de perto, com zoom 4 | 1 000 | 0,01 ms | 0,04 ms | 0,04 ms | 1 |
| de longe, com zoom 1 | 14 264 | 0,19 ms | 0,60 ms | 0,05 ms | 1 |

Escolher é o que `show` gasta; o resto do processador é pôr em ordem e mandar para a placa. Andar pelo mapa não muda a conta.

**O teto: 4 ms por quadro**, somando processador e placa, para uma tela de 1920 × 1080 do mapa grande com zoom 1. É o mesmo das imagens 2D, e o teste
`tilemap_photos` mede e reprova acima disso. O teste `tilemap`, sem placa, reprova se escolher uma tela de uma camada de 1000 × 1000 passar de 1 ms;
mede 0,09 ms.

As operações, numa camada de 1000 × 1000, de uma vez: pintar um terreno no mapa inteiro, 18 ms; o balde no mapa inteiro, 30 ms; gravar, 20 ms, num
arquivo de 4,9 MB com 64 mil linhas; ler, 53 ms. Com a máquina ocupada, até o triplo. Pintar um lugar custa o lugar e os oito em volta. Na memória,
cada pedaço de 16 × 16 com algum azulejo ocupa 1 kB.

**O teto de um quadro** são 2 097 152 azulejos (`MostTiles`), somando as camadas e os mapas: uma tela 4K com azulejo de dois pontos. Cheio, as
listas pedem 476 MB, medidos; os vértices na placa, que são calculados, 402 MB. Sem o teto, três camadas vistas de muito longe pediam 2,9 GB só nas listas.
Se passaria disso, todas as camadas mostram só o mesmo meio da tela, `Sprites::only_middle` fica verdadeiro, e a janela do editor avisa.

## Para as próximas tarefas

- **No jogo:** a cena aponta para o mapa com `mapa.arquivo`, e o [jogador](projeto.md) o desenha e responde `solido(x, y)` ao script.
- **Colisão por azulejo:** já existe, na [física em 2D](fisica-2d.md). Ligar o mapa ao achar caminho fica para quem fizer o jogo andar nele.

## O que ainda não faz

- **Uma folha por mapa.** Quem precisa de duas usa dois mapas, um por cima do outro.
- **Tirar camada ou terreno por comando.** Hoje se tira no arquivo.
- **Virar e girar azulejo,** e azulejo animado.
- **Grade que não é quadrada:** isométrica e de hexágonos.
- **Dois terrenos que se misturam.** A borda é entre o terreno e o que não é ele; a transição entre grama e areia pede azulejos próprios, em outra
  camada.
- **Balde sem fim.** Ele para no retângulo do que já foi pintado.
- **Celular:** nada disto foi medido no Android.
