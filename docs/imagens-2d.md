# Imagens, camadas e câmera 2D

A base de um jogo 2D: imagens recortadas de uma folha, postas em camadas e vistas por uma câmera, desenhadas em poucos desenhos. Nada borra nem treme
quando a câmera anda. Por enquanto no Linux; a medida no celular é da tarefa 2.6.

![A cena do exemplo, em pixel art, com serras, pinheiros e vaga-lumes em camadas](imagens/imagens-2d.jpg)

```
build/imagens/imagens                                 # a cena da foto, na janela
build/imagens/imagens --sem-janela foto.png           # guarda a foto
build/imagens/imagens --sem-janela --dez-mil foto.png # com dez mil imagens em cinco camadas, e diz quanto custou
```

Na janela, **A** e **D** andam, **W** e **S** mudam o zoom, **Q** e **E** giram a câmera, **Z** liga e desliga o encaixe, para ver a diferença, e **T** solta
as dez mil imagens. Andando, o herói troca de quadro e levanta poeira a cada passo: é a [animação em quadros](animacao-em-quadros.md). Toda a arte é feita
por código; nada foi baixado.

## Usar no seu programa

```cpp
#include "atelie/sprite_renderer.h"

int sheet = on_gpu.add_file("arte/folha.png", Filter::Point);    // em open(); -1 se não abriu
int far = sprites.add_layer({.name = "serras", .order = -1, .parallax = {.3f, 0}});

sprites.list.clear();                                             // a cada quadro
sprites.list.push_back({.image = sheet, .region = cell(5, 8, 16, 16), .at = {120, 48}});
sprites.list.push_back({.image = sheet, .layer = far, .region = {0, 64, 256, 64}, .at = {0, 40}, .anchor = {0, 1}});
camera.at = {hero.x, 0}, camera.zoom = Camera2D::fit(height(), 180);

sprites.arrange(camera, on_gpu.sheets, width(), height());        // em draw(), com a tela já presa
on_gpu.draw(cmd, frame, sprites, width(), height());
```

As contas estão em [sprites.h](../motor/include/atelie/sprites.h), que não precisa de placa de vídeo, e o desenho em
[sprite_renderer.h](../motor/include/atelie/sprite_renderer.h). O exemplo inteiro é [exemplos/imagens](../exemplos/imagens/main.cpp).

## Medidas

Tudo é medido em **pontos da cena**, com y para baixo e giro positivo de x para y, como no [arquivo de cena](formato-da-cena.md). Um ponto da cena é um
ponto da imagem, quando ela não é esticada. `Camera2D::points_per_metre` guarda quantos pontos valem um metro: é o projeto que diz, e `points` e `metres`
convertem, para a física e para as peças 3D, que medem em metros. No exemplo, um azulejo de 16 pontos vale um metro.

## Imagem

| Campo de `Sprite` | O que é |
|---|---|
| `image` | a folha, pelo número que `add` ou `add_file` devolveu |
| `region` | o pedaço da folha, em pontos dela. Vazio: a folha inteira. `cell(número, colunas, largura, altura)` dá o pedaço de uma folha em grade |
| `at`, `anchor` | onde fica o ponto de apoio, e que parte da imagem ele é: `{0, 0}` é o canto de cima à esquerda, `{.5, 1}` o meio do pé |
| `size` | o tamanho na cena. Zero: o do pedaço |
| `turn` | graus em volta do ponto de apoio |
| `color` | multiplica a cor da imagem; o alfa a deixa transparente |
| `flip_x`, `flip_y` | espelha |
| `layer`, `order` | a camada, e a ordem dentro dela |

Cada folha diz como é lida: `Filter::Point` para pixel art, em que cada ponto da imagem aparece inteiro, e `Filter::Linear` para o resto, alisado. A
alisada guarda também versões menores de si, para não faiscar de longe.

## Camadas

Uma camada tem nome, ordem, quanto acompanha a câmera e um deslocamento próprio. Com `parallax` 1 ela é o mundo; com 0,5 anda a metade, como uma serra
ao longe; com 0 fica presa na tela, como o céu. `opacity` apaga a camada inteira aos poucos, e `visible` a esconde. A camada 0 já existe.

A ordem do desenho é: a camada, depois `order`, depois a folha. Na mesma camada e com o mesmo `order`, as imagens de uma folha vão juntas num desenho
só, na ordem em que estão na lista. Por isso uma cena inteira sai em poucos desenhos: a do exemplo tem sete camadas e sai em cinco. Quem precisa de
ordem entre folhas diferentes, como personagens ordenados pela altura dos pés, põe essa altura em `order`, e paga um desenho a cada troca de folha.

O que fica fora da tela não vai para a placa.

## Câmera

`at` é o ponto da cena no meio da tela, `zoom` é quantos pontos da tela vale um ponto da cena e `turn` gira. `Camera2D::fit(altura da tela, pontos)` dá
o maior zoom inteiro em que aquela altura de cena cabe. `to_scene` leva um ponto da tela, como o do mouse, para a cena de uma camada.

## Nada borra nem treme

- **Zoom inteiro, sem giro: tudo encaixa.** A camada anda de ponto em ponto da tela, e cada canto de imagem cai em ponto inteiro. Um ponto
  da imagem ocupa sempre os mesmos pontos da tela, duas imagens da mesma camada não mudam de distância uma da outra, e a alisada é lida no meio de
  cada ponto, sem mistura.
- **Quem a câmera segue fica parado.** A câmera, o lugar da imagem e os cantos dela viram ponto inteiro um de cada vez, pela mesma regra, e só
  depois se somam. Com `camera.at` igual ao lugar do personagem, ele não vai e volta um ponto enquanto anda, em tela de largura par ou ímpar e com
  imagem de qualquer tamanho. A imagem também não muda de tamanho ao andar.
- **Filtro por folha.** A de pixel art nunca é misturada com a vizinha. Ampliada, vira blocos inteiros.
- **Sem costura entre azulejos.** A leitura fica meio ponto para dentro do pedaço, e não alcança o vizinho dele na folha. O canto que dois azulejos
  dividem chega à placa igual nos dois, bit a bit: não abre fresta nem com zoom quebrado, nem com a câmera girada.

O que sai disso, e é escolha: com zoom quebrado ou câmera girada não há o que encaixar, e a pixel art fica com pontos de larguras diferentes. Imagem
com `turn` não é encaixada. Encaixados, azulejos vizinhos dividem o canto quando o tamanho deles vezes o zoom dá ponto inteiro, como na pixel art em
grade; com tamanho quebrado pode sobrar ou faltar um ponto entre dois. `camera.snap = false` desliga o encaixe, para quem prefere o deslizar suave
de uma arte alisada.

## Quanto custa

Medido em 31/12/2026, numa RTX 3070 com um Ryzen 7 5700G: a cena do exemplo com mais dez mil imagens, em cinco camadas e de duas folhas, todas à vista.

| Tela | No processador | Na placa de vídeo | Desenhos |
|---|---|---|---|
| 1920 × 1080 | 0,6 ms | 0,4 ms | 14 |
| 3840 × 2160 | 0,6 ms | 1,5 ms | 14 |

O processador monta a lista, põe em ordem e manda para a placa: é isso que a primeira coluna conta. Na memória da placa, cada imagem à vista ocupa 64 bytes por quadro.

**O teto: 4 ms por quadro**, somando processador e placa, para dez mil imagens em 1920 × 1080. É um quarto dos 16,7 ms de um quadro a 60 por segundo. O
teste `sprites_photos` mede e reprova acima disso.

## Para o mapa de azulejos e a animação

O [mapa de azulejos](mapa-de-azulejos.md) e a tarefa 3.7 usam o que está aqui:

- **Azulejo:** `cell` dá o pedaço pelo número, com beira e espaço entre vizinhos. Com `anchor = {0, 0}` e lugares inteiros, os vizinhos dividem o
  mesmo canto. Um mapa inteiro de uma folha é um desenho.
- **Quadro de animação:** é trocar `region` com o tempo. Quem faz isso é a [animação em quadros](animacao-em-quadros.md), como no personagem do
  exemplo. `flip_x` vira quem anda para o outro lado.
- Folha alisada que vai ser vista de longe pede azulejos de lado 2, 4, 8, 16, 32…, alinhados à grade: é o que mantém cada um separado nas versões menores.

Tom, chuva, poeira, tela escura e golpe por cima da cena entram nesta mesma lista: são os [movimentos e efeitos](movimentos-e-efeitos.md).

## O que ainda não faz

- **Cena de arquivo:** desenhar um `.cena.toml` 2D, com `imagem.arquivo`, fica para as tarefas que montam o projeto 2D. As medidas já são as mesmas.
- **Celular:** nada disto foi medido no Android. A medida das dez mil imagens nele é da tarefa 2.6.
- **Compressão:** as folhas sobem sem compressão, com quatro bytes por ponto. ASTC e BC7 são da tarefa 2.5, e pixel art não deve ser comprimida.
- **Luz:** as cores saem como estão no arquivo; não há luz, sombra nem mistura além da transparência comum.
- **Folha muito grande:** não há limite conferido; o tamanho máximo é o da placa.
