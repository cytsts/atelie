# Programa ao lado

O Ateliê roda scripts num programa que fica **ao lado**, em outro processo: hoje, o Blender sem janela. Assim tudo o que o Blender sabe fazer fica ao
alcance de uma [ferramenta](contrato-de-ferramenta.md), a GPL dele não passa para o Ateliê, e um erro nele não derruba a cena. O porquê está na
[arquitetura](arquitetura.md#blender).

Quem chama não fala em Blender: pede "rode este script com estas medidas" a um `Sidecar` e recebe o que o script imprimiu e as
[peças que ele entregou](peca-na-memoria.md), ou o erro com a linha.

```cpp
#include "atelie/sidecar.h"
using namespace atelie;

std::string why;
const auto setup = blender_setup("pontes/blender/espera.py", why);   // nada, e o motivo em `why`, se não acha o Blender
Sidecar beside(*setup);                                               // ainda não sobe nada

Flaws flaws;
const auto tool = Tool::load("pontes/blender/exemplos/caixa.ferramenta.toml", flaws);
const auto values = tool->fill({{"largura", 2}}, flaws);              // as medidas, já conferidas pelo contrato
const SidecarReply reply = beside.run_file("pontes/blender/exemplos/" + tool->script, *values);
if (reply.ok()) puts(reply.output.c_str());                           // caixa de 2 x 1 x 0.5 m, com 8 vértices e 6 faces
else puts(reply.say().c_str());                                       // caixa.py, linha 12: NameError: ...
for (const Mesh& piece : reply.pieces) models.add(piece);             // a caixa, que veio pela memória, sem arquivo
```

No CMake: `target_link_libraries(programa PRIVATE atelie::sidecar)`. Não precisa de janela nem de placa de vídeo. Só Linux, por enquanto.

O Blender sobe no primeiro pedido, ou em `start()`, e fica esperando os seguintes. Sobe sempre com `--background`, sem janela, e com
`--factory-startup`: as preferências e os complementos de quem usa a máquina não entram, e o resultado é igual em qualquer uma.

## O script

É Python, e roda dentro do Blender: usa `bpy`, `bmesh`, Geometry Nodes, o que houver. Por usar `bpy`, é GPL 3.0 ou mais nova; os nossos moram em
`pontes/blender/`. O [exemplo](../pontes/blender/exemplos/caixa.py) faz uma caixa com as medidas do [contrato dele](../pontes/blender/exemplos/caixa.ferramenta.toml).

| O script tem | O que é |
|---|---|
| `medidas` | um dicionário com o valor de cada medida, pelo nome do contrato: `medidas["largura"]` |
| `entregar` | `entregar(objeto)` manda a malha do objeto ao Ateliê pela memória: [como vai](peca-na-memoria.md#entregar-no-script) |
| `__file__` | o nome com que o script foi pedido; com `run_file`, o caminho dele |
| o Blender vazio | sem cubo, luz nem câmera de partida, e sem o que o script anterior criou |
| variáveis só dele | o que um script define não aparece no seguinte |

O que ele imprime com `print` volta como texto. A malha volta com `entregar`, num bloco de memória dividida, sem gravar arquivo.

Não é desfeito entre um pedido e outro: módulo que o script importou, classe ou operador que registrou no Blender, preferência que mudou e arquivo
que gravou. O que a biblioteca do Blender escreve por conta própria, fora do `print`, vai para a saída de erro do Ateliê, e não para a resposta.
Passou de 1 MiB, o que o script imprimiu é cortado.

## As três respostas

| `reply.what` | Quando | O que vem |
|---|---|---|
| `Done` | o script rodou até o fim, ou saiu com `sys.exit()` | `output`, e em `pieces` as peças que ele entregou, já conferidas |
| `Failed` | exceção, erro de sintaxe, `sys.exit(3)`, script que não se pôde ler ou que passa do teto de uma mensagem, ou peça que chegou estragada | `why`, `line` e `output` até o erro; `say()` junta: `b.py, linha 3: ValueError: medida ruim` |
| `Down` | o programa não respondeu: não subiu, caiu ou passou do tempo | `why` |

A linha é a do script. Se o erro foi dentro de uma biblioteca, é a linha do script que a chamou. Depois de `Failed`, o mesmo Blender atende o pedido
seguinte.

## Queda e volta

- **Cada pedido tem limite de tempo**: 30 segundos, ou o que `run` receber. Passou, o Blender é derrubado e o pedido volta como `Down`.
- **Caiu no meio do pedido**, por culpa do script ou não: `Down`, com o código ou o sinal com que ele acabou.
- **O pedido seguinte sobe outro.** Se o Blender morreu enquanto esperava, o pedido seguinte já o encontra caído, sobe outro e é atendido. Só
  o pedido que chega no mesmo instante da queda volta como `Down`.
- **O pedido que derrubou não é repetido**: o script que trava uma vez trava de novo.
- **Teto de tentativas**: três subidas seguidas sem nenhum pedido respondido, e ele não sobe mais sozinho. Os pedidos voltam como `Down`, na hora,
  dizendo isso. `reset()` zera a conta, para quem consertou o que o derrubava. Um pedido respondido, mesmo com erro de script, também zera.
- **Subir tem limite**: 60 segundos para dizer que está pronto.

Os limites estão em `SidecarSetup`: `start_seconds`, `stop_seconds` e `attempts`.

## Fechar junto

- **Do jeito normal**, em `close()` ou quando o `Sidecar` sai de cena: o Blender recebe `sair` e tem 5 segundos para sair. Depois disso é derrubado.
- **Se o Ateliê morre de repente**, o Blender morre junto por dois caminhos. O Linux o derruba quando quem o abriu acaba (`PR_SET_PDEATHSIG`), mesmo
  que ele esteja travado. E o script de espera sai sozinho quando o canal fecha.
- Ele é derrubado com tudo o que tiver aberto: roda num grupo de processos só dele.

O aviso do Linux vale para a thread que subiu o programa. Se ela acabar antes, o Blender cai e sobe de novo no pedido seguinte: quem usa um `Sidecar`
de várias threads o sobe de uma que dure. E um pedido por vez: o `Sidecar` não organiza a vez de ninguém.

## Achar o Blender

1. `ATELIE_BLENDER`, com o caminho do programa, ou o nome de um que esteja no `PATH`.
2. Sem ela, o `blender` do `PATH`.

A versão é conferida quando ele sobe. Precisa do **4.2 ou mais novo**, o primeiro de suporte longo que traz o Python 3.11, de onde vem o leitor de
TOML. Um mais velho é recusado com `Blender 3.6.2 é velho demais: precisa do 4.2 ou mais novo`, e não sobe de novo. Testado só com o 5.3.1.

## O canal

Serve a qualquer programa, e não só ao Blender: quem fala assim pode ficar ao lado.

O Ateliê abre um par de soquetes locais, sem nome, e o programa herda uma ponta já aberta. O número dela vem na variável `ATELIE_CANAL`. Não há
arquivo na pasta temporária, nem porta: nenhum outro programa consegue entrar na conversa, e o canal fecha sozinho quando um dos dois acaba.

Uma mensagem é o tamanho do corpo em bytes, escrito com até oito algarismos, uma quebra de linha e o corpo, em UTF-8. O teto é de 16 MiB.

```
5
sair?
```

Isso é `5\nsair?`. As mensagens, com `\n` no lugar da quebra de linha:

| Quem manda | Corpo | Quando |
|---|---|---|
| programa | `pronto 2 5.3.1` | uma vez, ao subir: a versão do canal, que é `2`, e a do programa |
| Ateliê | `rodar T NOME\n` + medidas + script | um pedido. `T` é o tamanho das medidas em bytes, e `NOME`, o nome do script, até o fim da linha |
| programa | `certo P\n` + o que o script imprimiu | deu certo. `P` é quantas peças vêm junto, de `0` a `64`: um descritor de [bloco de memória](peca-na-memoria.md#como-o-bloco-viaja) para cada uma |
| programa | `erro L T\n` + mensagem + o que o script imprimiu | deu erro. `L` é a linha, ou `0`; `T`, o tamanho da mensagem em bytes |
| Ateliê | `sair` | para o programa sair; não há resposta |

As medidas são [TOML](https://toml.io/pt/), uma por linha, como no contrato: `largura = 5.5`, `porta = true`, `material = "taipa"`. Um pedido inteiro:

```
rodar 14 caixa.py
largura = 2.5
print(medidas["largura"] * 2)
```

O programa responde a cada pedido com uma mensagem, na ordem, e não fala sem ser perguntado. Se o canal fechar, ele sai. O que chega fora do formato
encerra a conversa: o Ateliê derruba o programa e sobe outro.

A versão `2` do canal trouxe as peças: na `1`, a resposta certa era só `certo\n` e o texto. Quem fala outra versão é recusado ao subir, com
`Blender fala a versão 1 do canal, e este Ateliê fala a 2`.

O lado do Blender é [pontes/blender/espera.py](../pontes/blender/espera.py), GPL 3.0 ou mais nova. O lado do Ateliê é MIT.

## Quanto custa

Medido em 31/12/2026, com o Blender 5.3.1, numa máquina de 16 threads, pelo teste `sidecar_blender`, que escreve os números ao passar:

| O quê | Quanto |
|---|---|
| subir, até dizer que está pronto | 0,4 s |
| um pedido pequeno, `print(1)`, ida e volta | 0,3 ms |
| o mesmo pedido, cinquenta em fila | 5,3 ms cada |
| memória do Blender parado | 272 MB, dos quais 107 MB são só dele |
| fechar | 0,07 s |

A diferença entre o pedido sozinho e o da fila é a limpeza: abrir o arquivo vazio leva uns 5 ms. Ela é feita depois da resposta, e o pedido não
espera por ela; o seguinte, se vier em cima, espera. O resto da memória é o próprio programa, que o sistema divide com outro Blender aberto.

## Testar

```
ferramentas/pesado.py ferramentas/ctest.py build -R sidecar
```

`sidecar` confere o canal, as peças, o limite de tempo, a volta e o teto com um programa de mentira, e roda em qualquer máquina. `sidecar_blender` sobe o
Blender de verdade, um por vez na máquina, e é pulado onde ele não existe. Os dois conferem, no fim, que nenhum processo que subiram ficou para trás.

## O que ainda não faz

- Não faz os controles da peça, que são da tarefa 6.4, nem confere a qualidade dela: a [conferência de peça](conferencia-de-peca.md) já existe, mas ainda
  não recebe a malha que chega por aqui. O que a peça ainda não traz está [no guia dela](peca-na-memoria.md#o-que-ainda-não-faz).
- Não cerca o script: ele lê e grava arquivo e abre programa, como qualquer script do Blender. Rode só o que você leria.
- Não acha o script de espera sozinho: quem chama diz onde está `pontes/blender/espera.py`.
- Só Linux. Em outro sistema, o aviso de que o Ateliê morreu é outro.
