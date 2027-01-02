# Peça direto na memória

A malha que um script faz no [programa ao lado](programa-ao-lado.md), hoje o Blender sem janela, chega ao Ateliê **sem passar por arquivo**: o script
a entrega, ela vai num bloco de memória dividida, o Ateliê confere o bloco inteiro e a peça aparece na cena. Uma peça de 12 mil triângulos leva
13 ms do pedido à placa de vídeo: [quanto custa](#quanto-custa).

O formato do bloco é simples e está [todo aqui](#o-bloco), para que outro programa possa escrever um.

## Entregar, no script

O script ganha `entregar`, ao lado de [`medidas`](programa-ao-lado.md#o-script):

```python
import bmesh
import bpy

mesh = bpy.data.meshes.new("caixa")
box = bmesh.new()
bmesh.ops.create_cube(box, size=1)
box.to_mesh(mesh)
box.free()
piece = bpy.data.objects.new("caixa", mesh)
bpy.context.scene.collection.objects.link(piece)   # o objeto precisa estar na cena
entregar(piece)                                    # a malha vai para o Ateliê, junto com a resposta
```

O que vai é o objeto **como aparece na cena do Blender**:

| O quê | Como vai |
|---|---|
| modificadores | já aplicados: é a malha avaliada |
| lugar, giro e escala do objeto | já aplicados, também na peça espelhada, que chega com as faces para fora |
| faces | em triângulos |
| pontos | um por canto de face, com o lugar, a normal e o UV; o Ateliê junta os iguais |
| medidas | metros, com z para cima, como no Blender e no resto do Ateliê |
| UV | o da camada ativa, com a origem em cima, como no glTF; sem camada, zero |
| material | nenhum ainda: a peça chega com um só, liso |

Um pedido entrega até 64 peças, e elas chegam na ordem em que foram entregues. Entregar o mesmo objeto duas vezes são duas peças.

`entregar` é erro do script, com a linha, quando recebe o que não é objeto, um objeto que não está na cena, um sem malha, como um vazio,
uma malha sem nenhum triângulo, ou uma que passa do [teto](#o-teto). Se o script der erro depois de entregar, nenhuma peça vai.

Quem escreve o bloco é [pontes/blender/bloco.py](../pontes/blender/bloco.py), GPL 3.0 ou mais nova, com `foreach_get` e numpy: nenhum laço por ponto.

## Receber, no Ateliê

Quem chama continua sem falar em Blender: pede a um `Sidecar` e recebe, além do texto, as peças.

```cpp
#include "atelie/sidecar.h"
using namespace atelie;

const SidecarReply reply = beside.run_file("pontes/blender/exemplos/caixa.py", *values);
if (!reply.ok()) puts(reply.say().c_str());            // caixa.py: a peça 1 chegou estragada: ...
for (const Mesh& piece : reply.pieces) {               // já conferidas; sem Vulkan, sem janela
    const int model = models.add(piece);               // sobe para a placa: veja modelos.md
    copies.push_back({model, {}});
}
```

Cada peça é uma [`Mesh`](modelos.md#usar-no-seu-programa), a mesma que sai de um `.glb`: pontos, faces num trecho só e um material, já com o meio e o raio
medidos. Não traz as versões de longe: quem as quer chama `add_levels`, que demora mais que o resto todo.

Se um bloco tem defeito, a resposta é `Failed`, com o motivo e o número da peça, e **nenhuma** peça do pedido vem. O programa ao lado segue de pé.

## Ver

```
build/modelos/modelos --ao-lado pontes/blender/espera.py pontes/blender/exemplos/caixa.ferramenta.toml
build/modelos/modelos --ao-lado pontes/blender/espera.py pontes/blender/testes/grade.py --sem-janela foto.png
```

O primeiro abre a janela com a caixa do exemplo, feita com as medidas padrão do [contrato](contrato-de-ferramenta.md). O segundo roda um script que não
pede medidas, guarda a foto e diz os tempos. Precisa do Blender: [como o Ateliê o acha](programa-ao-lado.md#achar-o-blender).

## O bloco

Um cabeçalho de 32 bytes e quatro listas, uma depois da outra, sem espaço entre elas. Todo número tem o **byte menor primeiro** (little-endian); os
de vírgula são IEEE 754 de 32 bits.

| Começa em | Bytes | Tipo | Campo |
|---|---|---|---|
| 0 | 8 | letras | a marca: `ATELPECA` |
| 8 | 4 | inteiro sem sinal | a versão do formato: `1` |
| 12 | 4 | inteiro sem sinal | `P`, quantos pontos |
| 16 | 4 | inteiro sem sinal | `I`, quantos índices: três por triângulo |
| 20 | 4 | inteiro sem sinal | reservado: zero |
| 24 | 8 | inteiro sem sinal | o tamanho do bloco inteiro, em bytes: `32 + 32 × P + 4 × I` |

| Começa em | Bytes | O que tem |
|---|---|---|
| 32 | 12 × P | os lugares: `x`, `y` e `z` de cada ponto, em metros, com z para cima |
| 32 + 12 × P | 12 × P | as normais: `x`, `y` e `z` de cada ponto. Podem ter qualquer tamanho: o Ateliê as deixa com um |
| 32 + 24 × P | 8 × P | os UV: `u` e `v` de cada ponto, com a origem no canto de cima, à esquerda |
| 32 + 32 × P | 4 × I | os índices, inteiros sem sinal de 32 bits: cada três são um triângulo, contra o relógio para quem o vê de frente |

O menor bloco é um triângulo, em 140 bytes. Este está no chão, com um metro de cada lado reto:

```
0000  41 54 45 4c 50 45 43 41 01 00 00 00 03 00 00 00
0010  03 00 00 00 00 00 00 00 8c 00 00 00 00 00 00 00
0020  00 00 00 00 00 00 00 00 00 00 00 00 00 00 80 3f
0030  00 00 00 00 00 00 00 00 00 00 00 00 00 00 80 3f
0040  00 00 00 00 00 00 00 00 00 00 00 00 00 00 80 3f
0050  00 00 00 00 00 00 00 00 00 00 80 3f 00 00 00 00
0060  00 00 00 00 00 00 80 3f 00 00 00 00 00 00 80 3f
0070  00 00 80 3f 00 00 80 3f 00 00 00 00 00 00 00 00
0080  00 00 00 00 01 00 00 00 02 00 00 00
```

### O teto

Uma peça tem até 8.388.608 pontos e 8.388.608 triângulos, e o bloco, até 352 MiB.

### O que o Ateliê confere

Tudo, antes de usar, e nesta ordem. O primeiro defeito recusa o bloco, com o motivo:

1. o bloco tem ao menos os 32 bytes do cabeçalho;
2. a marca e a versão são as de cima, e o campo reservado é zero;
3. os pontos e os índices não passam do teto;
4. há ao menos um triângulo, e os índices são múltiplos de três;
5. o tamanho que o cabeçalho diz é o que as contagens pedem, **e é o tamanho que o bloco tem de verdade**: nem um byte a menos, nem a mais;
6. todo lugar, normal e UV é número: nem infinito, nem NaN;
7. todo índice aponta para um ponto que existe.

Depois do passo 5 as quatro listas cabem no bloco, e só então são lidas: um cabeçalho que mente nunca faz ler fora da memória. O Ateliê também
**copia** o bloco antes de conferir. Quem o escreveu pode mudá-lo ou encolhê-lo depois, e o que foi conferido é o que vira peça.

Isto é a conferência do **formato**. Furo, face virada, UV esticado e normal torta são outra, a [da peça](conferencia-de-peca.md). Uma normal zero e um
triângulo sem área passam aqui.

### Como o bloco viaja

O bloco é memória dividida **sem nome**: no Linux, a de `memfd_create`. Não há arquivo em lugar nenhum, e o sistema solta a memória quando o último
descritor fecha, também se um dos dois programas cair no meio.

O descritor vai pelo [canal](programa-ao-lado.md#o-canal) que o programa ao lado já tem, como dado auxiliar (`SCM_RIGHTS`) da mesma remessa (`sendmsg`)
que leva a resposta. A resposta diz quantos são: `certo 2` vem com dois descritores, na ordem das peças. Depois de mandar, quem escreveu fecha os
dele; o Ateliê lê os que recebeu e os fecha também.

Outro programa que queira entregar peças faz o mesmo: escreve o bloco numa memória dessas, do tamanho exato, e manda o descritor junto com `certo 1`.
Serve também a de `shm_open`, desde que o nome seja apagado em seguida, com `shm_unlink`, para nada sobrar.

O que foge disso é conversa fora do formato, e o programa é derrubado: descritor a mais ou a menos do que a resposta diz, junto com um `erro`, ou antes
de qualquer pedido. O que chega e não é um bloco de memória, como um cano ou um aparelho, é recusado como peça estragada.

## Quanto custa

O relógio começa quando o pedido é **enviado** ao programa ao lado e para quando a peça está **na placa de vídeo, pronta para desenhar**: quando
`models.add` volta. Fica de fora:

- **subir o Blender**, que leva 0,4 s e acontece uma vez só: ele fica de pé entre um pedido e outro;
- **desenhar o quadro**: a peça entra no quadro seguinte, e um quadro com ela custa 0,1 ms de placa;
- **as versões de longe**, que a peça não traz.

Medido em 01/01/2027, com o Blender 5.3.1, numa RTX 3070 com um Ryzen 7 5700G, pelo teste `models_beside`, que escreve os números ao passar. A peça
é um chão ondulado de 10 × 6 m, com 12 mil triângulos e 24 mil pontos, feito por [grade.py](../pontes/blender/testes/grade.py). São dez entregas
seguidas, sem pausa: a primeira, com o Blender recém-aberto, e mais nove. O teste roda como tudo o que o validador roda, com um quarto das threads e
prioridade baixa.

| Trecho | Quem mede | Na entrega do meio |
|---|---|---|
| no programa ao lado: ida do pedido, script e volta da resposta | o Ateliê | 10,7 ms |
| — do qual, fazer a malha | o script | 3,1 ms |
| — do qual, `entregar`: avaliar a malha, tirar as listas e escrever o bloco | o script | 4,4 ms |
| ler e conferir o bloco, e juntar os pontos iguais | o Ateliê | 2,1 ms |
| subir para a placa | o Ateliê | 0,5 ms |
| **do pedido enviado à peça pronta para desenhar** | | **13,3 ms** |

A primeira entrega levou 16,4 ms, e a mais lenta das nove, 13,9 ms. O teto da tarefa é de 50 ms: o teste reprova se a do meio ou a primeira passar
dele, na melhor de três medidas.

Os 3 ms que o programa ao lado gasta fora do script são a viagem pelo canal e a espera pela limpeza do pedido anterior, que o Blender faz
[depois de responder](programa-ao-lado.md#quanto-custa): numa entrega atrás da outra, a seguinte chega antes de ela acabar.

O teste `sidecar_blender` mede o mesmo caminho até a malha conferida, sem placa de vídeo: 14,0 ms na volta do meio de onze.

## Testar

```
ferramentas/pesado.py ferramentas/ctest.py build -R "mesh_block|sidecar|models_beside"
```

| Teste | O que confere | Precisa de |
|---|---|---|
| `mesh_block` | o formato, com blocos feitos no próprio teste: o certo, e mais de trinta estragados, um defeito por vez. Cada bloco é lido encostado numa página de memória proibida: um byte lido além dele derruba o teste | nada |
| `sidecar` | um programa de mentira entrega blocos pelo canal: uma, três e 64 peças, peça estragada, descritor a mais e a menos, e cem pedidos sem sobrar descritor | nada |
| `sidecar_blender` | o Blender de verdade: lugar, escala, peça espelhada, modificador e UV; peça vazia, acima do teto e com um ponto que não é número; cem pedidos sem sobrar descritor nem memória; e o tempo até a malha conferida | Blender |
| `models_beside` | a caixa que veio pela memória sai na foto igual à mesma caixa lida de um `.gltf`; e o teto de 50 ms, até a placa | Blender e placa de vídeo |

Onde não há Blender, os dois últimos são pulados.

## O que ainda não faz

- **Material, cor e ossos:** a peça chega com um material liso. Mais de um UV, cor por ponto e ossos, também não.
- **Trocar a peça que já está na placa:** cada entrega sobe um modelo novo, que fica até o programa fechar. Os controles são a tarefa 6.4.
- **Conferir a peça:** só o formato. A [conferência de peça](conferencia-de-peca.md) já existe, mas recebe outro tipo de malha, `Workpiece`, e a conversão
  da `Mesh` que chega por aqui fica para depois. O teto dela também é menor: dois milhões de triângulos.
- **Versões de longe:** não vêm prontas, e fazê-las não cabe nos 50 ms.
- **Outros sistemas:** só Linux, como o programa ao lado.
