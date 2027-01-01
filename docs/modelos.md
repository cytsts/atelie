# Modelos e versões de longe

O motor lê um modelo, faz versões cada vez mais leves dele e desenha milhares de cópias, cada uma com a versão que a distância pede.

![As colunas; e as mesmas, com cada versão de uma cor](imagens/colunas.jpg)

```
build/modelos/modelos                              # as colunas da foto, na janela
build/modelos/modelos casa.glb                     # um modelo seu
build/modelos/modelos fase.cena.toml               # uma cena 3D, com o material que cada peça escolheu
build/modelos/modelos --sem-janela foto.png        # guarda a foto e diz quanto custou, com e sem as versões de longe
build/modelos/modelos --animar heroi.glb           # um modelo com ossos, tocando o movimento que veio com ele
build/modelos/modelos --boneco                     # um boneco feito por código, andando numa rampa
build/modelos/modelos --ao-lado pontes/blender/espera.py pontes/blender/exemplos/caixa.ferramenta.toml   # a peça que o Blender faz, sem arquivo
```

Na janela, **W A S D** andam, **Q** e **E** descem e sobem, **Shift** corre e o botão esquerdo prende o mouse para olhar em volta. **V** pinta cada versão
de uma cor, **L** desliga as versões de longe e **T** desenha também as cópias tapadas, para comparar. Toda a arte das colunas é feita por código; nada foi baixado.

## O que ele lê

`.glb` e `.gltf`, com materiais, imagens PNG e JPEG, folha recortada, peça espelhada e a pose em que os ossos foram salvos. Os ossos e os movimentos
se leem com `load_figure`: veja [animacao.md](animacao.md). Malha comprimida com meshopt
também abre. Draco, imagem KTX2 e WebP, não: o programa diz qual falta, e basta exportar sem ela. Imagem de fora da pasta do modelo não é lida.
Para pôr no projeto um modelo de fora, conferido, e trocar o material dele por um do projeto, veja [materiais.md](materiais.md). A imagem que fica ao lado do modelo atualiza ao ser salva: [textura-viva.md](textura-viva.md).

As imagens de um material assentam todas do mesmo jeito: se cada uma tiver escala ou giro próprio (`KHR_texture_transform`), vale o da cor.

## Como a versão é escolhida

Cada versão guarda quanto a forma dela se afasta da original, em metros. A cada quadro, o motor calcula quantos pontos da tela esse afastamento ocupa na
distância da cópia, e fica com a mais leve que não passa de um ponto. Uma lente mais fechada ou uma tela maior pedem versões melhores sozinhas.

São até oito, cada uma com perto da metade dos triângulos da anterior. Onde dois materiais se encontram, nada se move: não abre fresta. Cópia fora da
tela, ou menor que um ponto, não é desenhada. A que está tapada por outra, também não: veja [tapado.md](tapado.md).

## Quanto custa

Medido em 31/12/2026, numa RTX 3070 com um Ryzen 7 5700G: 2.084 cópias de sete modelos, 1.808 delas à vista, com quatro amostras por ponto. As
tapadas também foram desenhadas, com `--tapadas`: o que muda sem elas está em [tapado.md](tapado.md#quanto-custa).

| Tela | Versões | Placa de vídeo | Triângulos | Desenhos |
|---|---|---|---|---|
| 1600 × 900 | sem | 17,1 ms | 133,7 milhões | 7 |
| 1600 × 900 | com | 0,44 ms | 2,7 milhões | 35 |
| 3840 × 2160 | sem | 17,9 ms | 133,7 milhões | 7 |
| 3840 × 2160 | com | 1,6 ms | 5,5 milhões | 33 |

Escolher a versão de todas leva 0,05 ms no processador. Na memória da placa: 5,2 MB de pontos, 4,4 de faces, 20 de imagens e 0,3 de cópias. A foto com as
versões de longe muda 1,1 de 255 em média; o teste `models` não deixa passar de 1,6.

## Usar no seu programa

```cpp
#include "atelie/model.h"
#include "atelie/models.h"

std::string why;
auto mesh = load_mesh("coluna.glb", why);     // vazio se não deu, e o motivo em why
add_levels(*mesh);                            // as versões de longe
int column = models.add(*mesh);               // sobe para a placa
copies.push_back({column, {.at = {3, 0, 0}}}); // uma cópia a três metros

models.draw(cmd, frame, camera, day, copies, width, height);   // ou com as telas, para a placa deixar de fora o que está tapado
```

Malha feita por código segue o mesmo caminho: preencha `Mesh`, chame `finish` e depois `add_levels`. A que o Blender ao lado entrega
[pela memória](peca-na-memoria.md) já chega pronta para `models.add`. O exemplo inteiro é
[exemplos/modelos](../exemplos/modelos/main.cpp), e as colunas estão em [ruins.cpp](../exemplos/modelos/ruins.cpp).

## O que ainda não faz

- **Sombra:** o sol ilumina, mas uma coluna não faz sombra na outra. É a tarefa 3.10.
- **Abrir rápido:** as versões e a compressão das imagens são refeitas toda vez. Um modelo com 180 MB de imagens leva alguns segundos.
- **Vidro:** transparência é tratada como recorte: o ponto aparece ou não.
- **Movimento:** `load_mesh` deixa a malha com ossos parada. Quem a mexe é `load_figure`, com a [animação](animacao.md).
- **Celular:** nada disto foi medido no Android, e as imagens usam uma compressão que ele não tem.
