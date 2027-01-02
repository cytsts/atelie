# Conferência de peça

Peça ruim não entra na cena. Depois que uma [ferramenta](contrato-de-ferramenta.md) faz a peça, o Ateliê confere a malha por programa: furo, face
virada, UV, normal, encaixe na grade e se duas rodadas iguais dão a mesma. A conta é nossa, em C++, sem placa de vídeo e sem Blender, e vale para a
peça de qualquer origem: o [Blender ao lado](programa-ao-lado.md), um arquivo glTF ou outro programa.

```
build/nucleo/peca parede.glb parede.ferramenta.toml             # confere a peça diante do que o contrato promete
build/nucleo/peca parede.glb                                    # sem contrato: aberta, sem grade e com UV livre
build/nucleo/peca --igual parede.glb outra.glb parede.ferramenta.toml   # duas rodadas com as mesmas medidas e a mesma seed
```

Lê `.glb` e `.gltf`. O contrato diz o que a peça promete, na tabela [`[peca]`](contrato-de-ferramenta.md#a-peça):

```toml
[ferramenta]
formato = 1
nome = "Módulo de parede"
faz = "Levanta um módulo de parede de 2 m, que encosta nos vizinhos sem fresta."
script = "modulo.py"

[peca]
fechada = true
grade = [0.5, 0.25, 0.5]
uv_de_0_a_1 = true
```

A peça boa:

```
parede.glb: certa, com 12 triângulos e 24 pontos; conferida como fechada, na grade de 0.5 x 0.25 x 0.5 m, com folga de 0.0001 m, UV de 0 a 1, duas rodadas iguais bit a bit
```

A mesma, sem um triângulo do lado de cima:

```
parede.glb: furo: 3 arestas de borda, com um triângulo só, numa peça que o contrato diz fechada; a primeira é do triângulo 0, entre os pontos 1 e 3, em (0, 0.25, 3) m
parede.glb: recusada, com 1 defeito, em 11 triângulos e 23 pontos
```

Cada defeito é uma linha: o nome da regra, **quantos** são e **onde** está o primeiro, com o índice do triângulo ou do ponto e o lugar em metros, com z
para cima. Os índices contam de zero, na ordem do arquivo. O programa sai com 0 quando aceita, 1 quando recusa e 2 quando foi chamado errado.

## As regras

Um ponto é uma posição com a normal e o UV dela. Na quina de uma caixa o mesmo lugar tem três pontos, um de cada lado. Para saber o que encosta
em quê, a conferência junta os pontos que estão no mesmo lugar, **bit a bit**: ponto a um fio de cabelo do outro é outro ponto, e ali há fresta.

| Regra | O que recusa |
|---|---|
| `tamanho` | peça sem triângulo ou acima do teto; índices que não fecham de três em três, ou que pedem ponto que não existe; normal ou UV em número diferente do de pontos |
| `ponto` | posição que não é número; ponto solto, que nenhum triângulo usa |
| `triângulo` | o que repete um ponto, e o de área zero, com os três pontos em linha ou no mesmo lugar |
| `furo` | aresta de borda, com um triângulo só, na peça que o contrato diz fechada; e aresta com mais de dois triângulos, em qualquer peça |
| `face virada` | dois triângulos vizinhos que giram ao contrário um do outro; e a peça fechada inteira do avesso, com volume negativo |
| `uv` | peça sem UV; UV que não é número; fora de 0 a 1, se o contrato promete; triângulo com área zero no UV |
| `normal` | peça sem normal; normal que não é número; de tamanho diferente de 1, além de 0,02; e a que aponta contra a face |
| `grade` | lado da caixa da peça, ou ponto de borda, fora dos múltiplos do passo que o contrato declara |
| mesma seed | duas rodadas com as mesmas medidas e a mesma seed que não dão a mesma malha |

- **Furo.** Na peça fechada, toda aresta tem dois triângulos. A peça aberta de propósito, como um piso de uma face só, diz `fechada = false` e pode
  ter borda. A aresta com três triângulos não passa em nenhuma: ali a peça não tem dentro e fora.
- **Face virada.** O triângulo se escreve no sentido contrário ao do relógio para quem olha de fora. Dois vizinhos passam pela aresta comum em
  sentidos opostos; se passam no mesmo, um deles está virado. A mensagem aponta a aresta e os dois triângulos, sem dizer qual: quem sabe é quem fez.
  O avesso inteiro só se vê na peça que fecha de fato, pelo sinal do volume. A peça aberta do avesso aparece pela normal.
- **UV.** `uv_de_0_a_1 = true` é para a peça com imagem própria. Sem ele, o UV pode passar de 1, como na parede em que o tijolo se repete.
- **Normal.** Vale a que aponta para o lado de fora da face, mesmo inclinada, como na quina arredondada. A folga de 0,02 no tamanho deixa passar a
  normal guardada em um byte por eixo.
- **Grade.** Para as peças que se juntam sem fresta, como parede e piso modulares. `grade` é o passo em metros: um número para os três eixos, ou
  `[x, y, z]`, com zero no eixo que fica livre. Os seis lados da caixa da peça caem num múltiplo do passo, dentro de `folga_da_grade`. Na peça
  aberta, também cada ponto de borda, que é por onde ela encosta na vizinha. Ponto solto não conta na caixa.
- **Triângulo sem área** fica fora das outras regras: conserte-o primeiro, e confira de novo.
- **Lista, índice ou posição que não serve** encerra a conferência ali: o resto não teria em que se apoiar.

## Mesma seed

Rodar a ferramenta duas vezes com as mesmas medidas e a mesma seed tem de dar a mesma malha, ou o que está na cena muda sem ninguém pedir. Do
nosso lado isso é comparar duas malhas e dizer a primeira diferença:

```
parede.glb: igual a outra.glb, bit a bit
```

```
parede.glb: mesma seed: não é igual a outra.glb: a posição do ponto 5 é (2, 0.5, 0) numa e (2, 0.500001013, 0) na outra, e não há folga: têm de ser iguais bit a bit
```

A comparação é **bit a bit**: mesmos pontos, na mesma ordem, com os mesmos números. A ferramenta que não consegue isso, por somar em ordem diferente
a cada rodada, declara `folga_entre_rodadas` no contrato, e aí as posições, as normais e os UV podem diferir até esse tanto. A ordem dos pontos e os
índices nunca têm folga.

O teste `workpiece_blender` roda a [pedra de exemplo](../pontes/blender/exemplos/pedra.py) no Blender sem janela: duas vezes com a mesma semente, que
dão a mesma pedra, e uma com outra, que dá outra. Também roda a mesma ferramenta sorteando sem olhar a semente, e a diferença é percebida. Onde não
há Blender, ele é pulado.

## No código

Está em `atelie/workpiece.h`, no núcleo, e não precisa de janela, de placa de vídeo nem de arquivo.

```cpp
#include "atelie/workpiece.h"
using namespace atelie;

Workpiece piece;                                  // posições, normais e UV, um por ponto, e três índices por triângulo
// ... quem trouxe a malha enche as quatro listas: em metros, com z para cima ...
for (const Defect& d : inspect(piece, tool->promise)) puts(d.what.c_str());   // vazio: pode entrar na cena
const std::string why = first_difference(piece, again, tool->promise.repeat_slack);   // vazio: as duas rodadas deram a mesma
```

No CMake: `target_link_libraries(programa PRIVATE atelie::core)`. Cada `Defect` traz a regra, a frase inteira, a conta, o índice do triângulo e do
ponto do primeiro, e o lugar dele. Para ler a peça de um `.glb`, `load_workpiece`, em `atelie/model.h`, com `atelie::summary`: ele entrega os números
como estão no arquivo, sem juntar pontos, sem arredondar e sem inventar a normal que falta.

## Teto e tempo

Uma peça tem até **2 milhões de triângulos**, com até três pontos cada. Acima disso é recusada pela regra `tamanho`, sem conferir.

A conferência ordena os pontos e as arestas e passa uma vez por cada lista: o tempo cresce quase junto com o tamanho. Medido em 01/01/2027, num
Ryzen 7 5700G, em uma thread, pelo teste `workpiece`, que escreve os números ao passar. A peça é uma caixa com os lados divididos:

| Triângulos | Pontos | Conferir | Comparar duas |
|---|---|---|---|
| 12 mil | 6,5 mil | 2,4 ms | 0,03 ms |
| 203 mil | 103 mil | 45 ms | 0,5 ms |
| 2 milhões, o teto | 1 milhão | 0,6 s | 5 ms |

A do teto foi medida à mão, uma vez, e ocupou 200 MB com as duas cópias da peça. O teste cobra as duas primeiras com folga grande, de 0,5 s e 5 s,
porque a validação roda com prioridade baixa: o que ele pega é uma conta que cresça com o quadrado do tamanho.

## O que não faz

- **Sobreposição no UV** não é conferida. Dizer se dois triângulos se cruzam na imagem pede uma grade só para isso, e sobrepor é muitas vezes de
  propósito: a peça espelhada e o tijolo que se repete. Fica para quando houver luz calculada, que precisa de um UV sem sobreposição.
- **Pontos quase no mesmo lugar** não são juntados: só os iguais bit a bit. A peça com fresta de um milésimo de milímetro é recusada como furo.
- **Não conserta** nada, e não diz qual dos dois triângulos está virado.
- **Não recebe ainda a malha que chega [pela memória](peca-na-memoria.md).** O programa ao lado entrega uma `Mesh`, pronta para desenhar, e `inspect`
  pede uma `Workpiece`: a conversão entre as duas fica para depois. Até lá se confere o `.glb`, e no teste a pedra do Blender vem impressa em texto.
- **Não barra a peça na cena** sozinha: quem a põe na cena chama `inspect` antes. Ligar isso à cena é das tarefas seguintes do marco.
- Do glTF, só o primeiro UV, e nada de material, imagem ou osso além da pose em que o arquivo foi salvo.
