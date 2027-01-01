# Peça direto na memória

A malha que um script faz no [programa ao lado](programa-ao-lado.md), hoje o Blender sem janela, chega ao Ateliê **sem passar por arquivo**: o script
a entrega, ela vai num bloco de memória dividida, e o Ateliê confere o bloco inteiro antes de entregar a malha, pronta para desenhar.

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

Isto é a conferência do **formato**. Furo, face virada, UV esticado e normal torta são outra, a da peça: é a tarefa 6.5. Uma normal zero e um triângulo
sem área passam aqui.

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

## Testar

```
ferramentas/pesado.py ferramentas/ctest.py build -R "mesh_block|sidecar"
```

| Teste | O que confere | Precisa de |
|---|---|---|
| `mesh_block` | o formato, com blocos feitos no próprio teste: o certo, e mais de trinta estragados, um defeito por vez. Cada bloco é lido encostado numa página de memória proibida: um byte lido além dele derruba o teste | nada |
| `sidecar` | um programa de mentira entrega blocos pelo canal: uma, três e 64 peças, peça estragada, descritor a mais e a menos, e cem pedidos sem sobrar descritor | nada |
| `sidecar_blender` | o Blender de verdade: lugar, escala, peça espelhada, modificador e UV; peça vazia, acima do teto e com um ponto que não é número; cem pedidos sem sobrar descritor nem memória; e o tempo até a malha conferida | Blender |

Onde não há Blender, o último é pulado.

## O que ainda não faz

- **Material, cor e ossos:** a peça chega com um material liso. Mais de um UV, cor por ponto e ossos, também não.
- **Conferir a peça:** só o formato. A qualidade é a tarefa 6.5.
- **Versões de longe:** não vêm prontas.
- **Outros sistemas:** só Linux, como o programa ao lado.
