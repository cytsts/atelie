# Peça direto na memória

A malha de uma peça pode chegar ao Ateliê num bloco de memória dividida, **sem passar por arquivo**: `read_block`, de `atelie/mesh_block.h`, confere o
bloco inteiro e entrega a malha, pronta para desenhar. Quem escreve o bloco, no [programa ao lado](programa-ao-lado.md), vem em seguida.

O formato do bloco é simples e está [todo aqui](#o-bloco), para que outro programa possa escrever um.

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

## Testar

```
ferramentas/pesado.py ferramentas/ctest.py build -R mesh_block
```

| Teste | O que confere | Precisa de |
|---|---|---|
| `mesh_block` | o formato, com blocos feitos no próprio teste: o certo, e mais de trinta estragados, um defeito por vez. Cada bloco é lido encostado numa página de memória proibida: um byte lido além dele derruba o teste | nada |

