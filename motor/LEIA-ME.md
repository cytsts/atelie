# O motor

C++20 sobre a [nossa cópia do The Forge](forge/LEIA-ME.md). Hoje roda no Linux: o Android é do marco 0.2.

| Arquivo em `include/atelie/` | O que faz |
|---|---|
| `program.h` | abre placa e janela, chama o jogo a cada quadro, roda sem janela e tira fotos |
| `brush.h`, `brush_renderer.h` | o pincel das telas: retângulos, símbolos, figuras e textos, em unidades de 1920 × 1080 em qualquer janela |
| `actions.h` | o que o jogador quer fazer, venha do dedo, do mouse, do teclado ou do controle; gestos, gravação e repetição |
| `keyboard.h`, `mouse.h`, `text_input.h` | teclas, mouse e texto digitado, com acento |
| `gpu.h` | atalhos da placa de vídeo: texturas, telas, leitura de imagem e relógio |
| `panel.h` | o painel de ajustes: uma tecla abre e fecha, e nele se mexe em números e se veem os tempos |
| `proof.h` | provas: a foto e o tempo de lugares e horas fixos, para comparar |
| `mesh.h`, `models.h` | [modelos](../docs/modelos.md): a malha, as versões de longe e o desenho de milhares de cópias |
| `view.h` | o céu e a passagem final, que leva a luz para a tela: o que o exemplo dos modelos e a foto da cena têm em comum |
| `hidden.h` | [o que está tapado](../docs/tapado.md): a caixa de cada peça, onde ela cai na tela e a pirâmide de fundos, só com números |
| `sprites.h`, `sprite_renderer.h` | [imagens 2D](../docs/imagens-2d.md): pedaços de uma folha, em camadas, vistos por uma câmera que não borra nem treme |
| `frames.h` | [animação em quadros](../docs/animacao-em-quadros.md): a folha de quadros vira animações com nome, tempo e aviso, tocadas pelo tempo e não pelo número de quadros desenhados |
| `quality.h` | [os três níveis](../docs/qualidade.md): que efeito cabe em cada um, o teto de quadros e o tamanho da cena |
| `base.h`, `image.h`, `compress.h` | matemática, tarefas em paralelo, PNG e JPEG, compressão de textura |
| `painting.h` | arquivos de pintura: `.kra`, `.ora`, `.psd` e `.png` viram pontos sem o programa que os gravou; do `.ora`, também as camadas |

As sombras ficam em `shaders/`, a letra em `fonts/` e, em `tools/`, as ferramentas que comprimem imagens, comparam fotos, abrem arquivos de pintura e tiram a foto de uma cena para o [servidor MCP](../docs/mcp.md#a-foto).

## O seu primeiro programa

Copie [exemplos/ola](../exemplos/ola/main.cpp) para outra pasta de `exemplos/`, troque o nome no `CMakeLists.txt` dela e acrescente a pasta no
`CMakeLists.txt` da raiz. O programa herda de `Program` e diz o que desenhar:

- `open` e `close`: o que existe do começo ao fim;
- `update`: uma vez por quadro, com as ações, o teclado e o mouse já lidos;
- `draw`: desenha e devolve a imagem pronta;
- `draw_on_top`: botões e textos, por cima e na resolução da tela, mesmo quando a cena é desenhada menor;
- `check`: o que fazer quando roda sem janela.

`atelie_program`, no CMake, compila as sombras e monta a pasta de onde o programa roda. Todo programa entende `--sem-janela`,
`--tela 1280x720` e `--nivel celular`, `medio` ou `alto`: [os níveis de qualidade](../docs/qualidade.md). Com `--recorte 0,60,0,30` a tela perde
pontos de cada lado, como num celular com recorte de câmera: é o que `safe_area()` devolve. O exemplo guarda uma foto assim:
`build/ola/ola --sem-janela foto.png 18.5`. Para ver um programa maior, com 3D, sombra e reflexo, há as [cenas de prova](../exemplos/cenas/LEIA-ME.md).

## Arquivos de pintura

`load_painting`, de `painting.h`, abre `.kra`, `.ora`, `.psd` e `.png` sem Krita, GIMP nem Photoshop instalados, e devolve os pontos em RGBA de 8 bits:

```cpp
std::string why;
const Pixels p = load_painting("textura.kra", why);      // vazio se não deu, com o motivo em why
```

```
build/motor/atelie_painting textura.kra                # diz o tamanho, ou por que não abre
build/motor/atelie_painting textura.kra textura.png    # e grava a imagem em PNG
```

- Vem a **imagem juntada**, a que se vê com todas as camadas.
- **As camadas**, só do `.ora`: `load_layers` devolve cada uma com o nome, junto com o dos grupos, como `cabelo/curto/baixo/1`, o lugar, a
  opacidade, se aparece, a mistura e os pontos, da de baixo para a de cima. `atelie_painting --camadas arquivo.ora` mostra uma por linha. É delas
  que sai o [personagem por partes](../docs/personagem-por-partes.md).
- O formato sai do conteúdo, e não do nome. O `.kra` e o `.ora` são zip, e deles só se abre o `mergedimage.png` da raiz; nada é gravado em disco.
- Do `.psd`, o de RGB com 8 bits por canal, com a imagem juntada crua ou comprimida em linhas. Quem grava o arquivo precisa deixar essa imagem: no
  Photoshop, é a opção de compatibilidade.
- Arquivo estragado ou feito para atacar é recusado com o motivo. Os tetos estão em `painting.h`: 16384 pontos de lado, 8192 × 8192 no total,
  256 MB de PNG e 1 GB de arquivo; nas camadas, 4096 delas, 4 MB de lista e os mesmos 8192 × 8192 pontos e 256 MB de PNG, somadas.

**Falta:** as camadas do `.kra` e do `.psd`; PSD em tons de cinza, CMYK, 16 bits e PSB; e zip de mais de 4 GB.

`load_picture` abre os mesmos e também o JPEG, com os mesmos tetos. Reler sozinho o arquivo que muda é em [textura-viva.md](../docs/textura-viva.md).

## Ações: teclado, mouse, controle e dedo

O jogo não pergunta pela tecla, e sim pelo que o jogador quer fazer. Diga uma vez de onde vem cada ação e use só ela:

```cpp
enum { Jump, Left, Right };
actions.bind(Jump, {K_SPACE, GPAD_A, Source::tap()});                                        // em open()
actions.bind(Left, {K_A, GPAD_LEFT, Source::stick(GPAD_LX, -1), Source::pull(Way::Left)});

if (actions.pressed(Jump)) jump();                                                           // em update()
x += (actions.value(Right) - actions.value(Left)) * speed * seconds;
```

| Origem | O que é |
|---|---|
| `K_SPACE`, `MOUSE_2`, `GPAD_A` | tecla, botão do mouse ou do controle |
| `Source::stick(GPAD_LX, -1)` | a alavanca para um lado, de 0 a 1 |
| `Source::tap()` | encostar e soltar logo |
| `Source::swipe(Way::Left)` | arrastar depressa e soltar |
| `Source::pull(Way::Left)` | arrastar e segurar, como uma alavanca |
| `Source::touch(area)` | botão desenhado na tela, enquanto o dedo não sai |

- `tap`, `swipe` e `pull` aceitam dois dedos: `Source::tap(2)`. `actions.place(Jump)` diz onde o dedo está.
- `actions.drag` traz o arrasto inteiro, para mapa e câmera, e quanto dois dedos se afastaram.
- Um gesto vale pelo maior número de dedos que teve: quem levanta um de dois ainda está no gesto de dois. Assim a câmera não vira passo no fim.
- O mouse com o botão da esquerda vale como um dedo. Assim o jogo de celular se joga no computador.
- As distâncias são em milímetros, para o dedo valer igual em toda tela.
- Dois dedos que se encontram na tela são um gesto só. Para bater depressa com os dois polegares, use botões: cada um responde ao seu dedo.

### Gravar e repetir

`--gravar toques.txt`, em qualquer programa, grava tudo o que chega, quadro a quadro. No `check`, `replay("toques.txt")` chama o mesmo `update` com a
gravação, sem janela nem aparelho: serve de teste, e de prova de um defeito. O jogo dá o mesmo resultado se não depender de outra hora nem de outro
sorteio além dos que recebe. É texto, um quadro por linha, e pode ser escrito à mão:

```
atelie-momentos 1
0.016 tela 1080 2400 16 dedo 0 500 900
0.016 dedo 0 420 900 dedo 1 700 900
0.016 tecla K_SPACE eixo GPAD_LX -0.5
```

Um quadro que travou chega ao jogo como 1/20 de segundo, ao vivo e na repetição; só os gestos contam o tempo de verdade.

A gravação só se repete na tela do mesmo tamanho. Onde o mouse está sem botão apertado e o que se digita num campo de texto não ficam nela.

**Falta:** no Linux, a tela de toque vale só pelo primeiro dedo, que o sistema entrega como mouse. Os dedos do celular chegam na tarefa 2.1.

## Painel de ajustes

Para mexer num número sem recompilar, tenha um `Panel` no programa, chame `show` no começo de `update` e `draw` por cima da imagem pronta:

```cpp
panel.show(*this, seconds, [&] {
    panel.times(clock);                       // quanto a placa leva em cada etapa
    panel.setting("névoa", fog, 0, 12);       // nome, valor, de, até
});
```

**F1** abre e fecha; **Esc** também fecha. Fechado, ele não faz conta nem desenha. O campo de cima procura um ajuste pelo nome, com acento. Para o
jogo não reagir ao que é do painel, confira `uses_keyboard` e `uses_mouse` antes de ler tecla e clique, como em
[exemplos/cenas](../exemplos/cenas/main.cpp). Aberto, o painel entra no tempo da etapa em que é desenhado.

## Testes

```
ferramentas/pesado.py ferramentas/ctest.py build
```

| Teste | O que confere | Precisa de |
|---|---|---|
| `units` | imagem, acento, pincel, opções, gestos de um e dois dedos e a gravação deles, a conta do que está tapado, e os níveis e o teto de quadros | nada |
| `images` | a ferramenta que comprime imagens, com listas certas e erradas | nada |
| `compare` | o comparador de fotos: a mesma dá zero, e um ponto trocado aparece no lugar certo | nada |
| `paintings` | `.kra`, `.ora`, `.psd` e `.png` abrem com os pontos certos; o cortado, o que mente o tamanho, a bomba e o caminho malicioso são recusados; as camadas do `.ora`, com nome, lugar e opacidade, e a lista de camadas estragada, recusada | nada |
| `shaders` | as sombras compilam de novo | nada |
| `no-driver` | sem driver de Vulkan, o programa diz o que falta em vez de quebrar | nada |
| `window` | a janela mostra o mesmo que a foto sem janela, ponto por ponto | placa de vídeo e `Xvfb` |
| `scenes` | as cenas de prova: malha sem ponto perdido, céu possível em toda hora, e quem anda não atravessa parede nem entra no lago | nada |
| `photos` | as cenas de prova saem iguais em duas voltas e diferentes uma da outra, e a sala na janela é a mesma da foto | placa de vídeo e `Xvfb` |
| `models` | duas mil cópias: a foto quase não muda com as versões de longe, é a mesma sem as cópias tapadas, e nenhuma cópia visível é pulada; modelo sem imagem, espelhado e cena de arquivo | placa de vídeo e `Xvfb` |
| `hidden` | a câmera vira em dezoito passos diante de uma parede: com a placa escolhendo as cópias, a foto é a mesma, ponto por ponto, e atrás da parede quase nada é desenhado; cópia com ossos atrás da parede aparece na pose. `hidden-fallback`: sem o recurso, o desenho é o de antes | placa de vídeo |
| `sprites` | as contas das imagens 2D: pedaço da folha, câmera, encaixe em ponto inteiro, ordem das camadas, lotes e o canto que dois azulejos dividem | nada |
| `frames` | a animação em quadros, só com números: dura o mesmo e avisa igual a 30, 60 e 144 quadros por segundo; e o arquivo em texto, que volta igual e recusa o estragado com a linha | nada |
| `characters`, `character_files` | o [personagem por partes](../docs/personagem-por-partes.md), só com números: a mistura e a troca de cor contra a conta feita à mão, a folha igual bit a bit em duas voltas, nenhuma parte solta em nenhuma combinação, e cada estrago recusado com o motivo | nada |
| `characters_photos` | dois personagens do mesmo arquivo de pintura, andando: cada ponto na foto é o do quadro da folha que o tempo pede | placa de vídeo e `Xvfb` |
| `sprites_drawn` | as imagens 2D na foto, ponto por ponto: recorte, giro, cor, camadas, paralaxe; nada treme nem borra, e não há costura entre azulejos | placa de vídeo |
| `sprites_photos` | o exemplo de imagens 2D sai igual em duas voltas e na janela, e dez mil imagens em camadas cabem no teto de tempo | placa de vídeo e `Xvfb` |
| `tilemap_drawn` | o [mapa de azulejos](../docs/mapa-de-azulejos.md) na foto, ponto por ponto: o azulejo que a borda pede em cada lugar, camadas, pintar e desfazer, e nenhuma costura | placa de vídeo |
| `tilemap_photos` | o exemplo do mapa sai igual em duas voltas e na janela, e uma tela de um mapa de mil por mil cabe no teto de tempo | placa de vídeo e `Xvfb` |
| `effects`, `effects_drawn`, `effects_photos` | os [movimentos e efeitos em 2D](../docs/movimentos-e-efeitos.md#testes): as contas, a foto ponto por ponto, e o exemplo com o teto de tempo | nada; placa de vídeo; e `Xvfb` |
| `input` | teclas, acento de tecla morta, mouse preso, a mesma ação por tecla e por mouse, e a gravação disso repetida sem tela | placa de vídeo, `Xvfb` e `setxkbmap` |
| `quality` | os níveis de qualidade: a troca pela tecla e pelo painel, o teto de quadros, a cena menor, e os botões iguais ponto por ponto | placa de vídeo e `Xvfb` |
| `panel` | o painel de ajustes: abre, procura com acento, muda um valor e fecha; fechado, a foto não muda | placa de vídeo, `Xvfb` e `setxkbmap` |

`window`, `photos`, `models`, `sprites_photos`, `characters_photos`, `tilemap_photos`, `effects_photos`, `input`, `panel` e `quality` usam uma tela virtual: nada aparece nem mexe na sua. Sem `Xvfb`, são pulados.

Sem placa de vídeo, `window`, `input`, `panel`, `quality`, `hidden`, `sprites_drawn`, `tilemap_drawn` e `effects_drawn` rodam numa imitada pelo processador, o lavapipe do Mesa, com `-no-card` no nome. Ela desenha quase
igual, e devagar: 0,4 segundo para o exemplo, meio minuto para uma foto do vale. Por isso `photos` fica de fora. Para usá-la à mão:

```
VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json build/ola/ola --sem-janela foto.png
```

O validador roda todos os que a máquina puder: veja [docs/validador.md](../docs/validador.md). Para saber se uma mudança mexeu na foto ou no
tempo dos exemplos, há o [comparador](../docs/comparar.md).
