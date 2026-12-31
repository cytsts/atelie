# O motor

C++20 sobre a [nossa cópia do The Forge](forge/LEIA-ME.md). Hoje roda no Linux: o Android é do marco 0.2.

| Arquivo em `include/atelie/` | O que faz |
|---|---|
| `program.h` | abre placa e janela, chama o jogo a cada quadro, roda sem janela e tira fotos |
| `brush.h`, `brush_renderer.h` | o pincel das telas: retângulos, símbolos, figuras e textos, em unidades de 1920 × 1080 em qualquer janela |
| `keyboard.h`, `mouse.h`, `text_input.h` | teclas, mouse e texto digitado, com acento |
| `gpu.h` | atalhos da placa de vídeo: texturas, telas, leitura de imagem e relógio |
| `panel.h` | o painel de ajustes: uma tecla abre e fecha, e nele se mexe em números e se veem os tempos |
| `proof.h` | provas: a foto e o tempo de lugares e horas fixos, para comparar |
| `base.h`, `image.h`, `compress.h` | matemática, tarefas em paralelo, PNG e JPEG, compressão de textura |

As sombras ficam em `shaders/`, a letra em `fonts/` e a ferramenta que comprime imagens em `tools/`.

## O seu primeiro programa

Copie [exemplos/ola](../exemplos/ola/main.cpp) para outra pasta de `exemplos/`, troque o nome no `CMakeLists.txt` dela e acrescente a pasta no
`CMakeLists.txt` da raiz. O programa herda de `Program` e diz o que desenhar:

- `open` e `close`: o que existe do começo ao fim;
- `update`: uma vez por quadro, com teclado e mouse já lidos;
- `draw`: desenha e devolve a imagem pronta;
- `check`: o que fazer quando roda sem janela.

`atelie_program`, no CMake, compila as sombras e monta a pasta de onde o programa roda. Todo programa entende `--sem-janela` e
`--tela 1280x720`. O exemplo guarda uma foto assim: `build/ola/ola --sem-janela foto.png 18.5`. Para ver um programa maior, com 3D, sombra e reflexo, há as
[cenas de prova](../exemplos/cenas/LEIA-ME.md).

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
ctest --test-dir build --output-on-failure
```

| Teste | O que confere | Precisa de |
|---|---|---|
| `units` | imagem, acento, pincel e opções | nada |
| `images` | a ferramenta que comprime imagens, com listas certas e erradas | nada |
| `compare` | o comparador de fotos: a mesma dá zero, e um ponto trocado aparece no lugar certo | nada |
| `shaders` | as sombras compilam de novo | nada |
| `window` | a janela mostra o mesmo que a foto sem janela, ponto por ponto | placa de vídeo e `Xvfb` |
| `scenes` | as cenas de prova: malha sem ponto perdido, céu possível em toda hora, e quem anda não atravessa parede nem entra no lago | nada |
| `photos` | as cenas de prova saem iguais em duas voltas e diferentes uma da outra, e a sala na janela é a mesma da foto | placa de vídeo e `Xvfb` |
| `input` | teclas, acento de tecla morta e mouse preso | placa de vídeo, `Xvfb` e `setxkbmap` |
| `panel` | o painel de ajustes: abre, procura com acento, muda um valor e fecha; fechado, a foto não muda | placa de vídeo, `Xvfb` e `setxkbmap` |

`window`, `photos`, `input` e `panel` usam uma tela virtual: nada aparece nem mexe na sua. Sem `Xvfb`, são pulados.

O validador roda todos os que a máquina puder: veja [docs/validador.md](../docs/validador.md). Para saber se uma mudança mexeu na foto ou no
tempo dos exemplos, há o [comparador](../docs/comparar.md).
