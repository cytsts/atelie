# Caminhos

Bichos e pessoas perguntam por onde ir, e a resposta desvia do que os para. O jogo só fala com `atelie/paths.h`. Por trás há uma grade de chão, tirada
do [mundo da física](fisica.md), que um dia pode dar lugar a outra coisa sem mudar quem chama.

```cpp
#include "atelie/paths.h"
using namespace atelie;

Paths paths(world, {-50, -50, -1}, {50, 50, 10});              // olha o chão dentro desta caixa, uma vez
auto path = paths.find(feet, door);                            // do pé de quem anda até a porta; sem valor, não há por onde ir
if (path) walk(path->points);                                  // os pontos do meio são as viradas

world.add(Shape::box({.2f, 6, 2}), {.at = {{}, {0, 0, 1}}});   // uma parede nova
paths.changed({-.1f, -3, 0}, {.1f, 3, 2});                     // avisa a caixa em que ela cabe: só ali o chão é olhado de novo
if (path && !paths.valid(*path)) path = paths.find(feet, door);  // o caminho antigo passava por lá: pede-se outro, que desvia
```

No CMake: `target_link_libraries(jogo PRIVATE atelie::paths)`. Não precisa de placa de vídeo nem de janela.

## Quem anda

| Campo de `Walker` | De saída | O que é |
|---|---|---|
| `radius` | 0,3 m | o raio da cápsula em que ele cabe, em pé |
| `height` | 1,8 m | a altura dela |
| `step` | 0,3 m | o degrau mais alto que sobe ou desce andando |
| `slope` | 45 graus | a rampa mais inclinada |

Cada tamanho de quem anda pede a sua `Paths`: o gato passa onde a pessoa não cabe. A altura, menos o degrau, tem de passar de dois raios.

Os pontos que entram e saem são do **pé**, no chão, e não do meio do corpo. `find` parte do chão mais perto de cada ponto: o da célula dele ou, se
ali não se cabe, o meio de uma vizinha, a até dois detalhes de distância. Chão mais alto que um degrau acima do pé não serve. Sem caminho, não há
valor: não há por onde ir, ou um dos pontos está longe de qualquer chão.

## Como o chão é olhado

A caixa é cortada em colunas, com o lado de um `detail`, de saída 25 cm. No meio de cada coluna:

1. um raio desce do alto e para em cada superfície. Cada uma é um andar possível: por isso ponte, sobrado e telhado funcionam;
2. a superfície mais inclinada que `slope` não é chão;
3. a cápsula de quem anda é posta ali, levantada de um degrau. Se encosta em alguma coisa, ali não se cabe. Teto baixo também conta;
4. dois vizinhos se ligam quando o chão de um, seguido até o outro, chega a menos de um degrau dele, ou quando os dois se cruzam no meio, como no pé
   de uma rampa. E a cápsula tem de andar de um meio ao outro sem esbarrar;
5. na diagonal só se passa com chão dos dois lados da quina: não se corta o canto de um buraco.

O caminho é o mais curto pela grade (A\*), e depois é alisado: some todo canto de onde se vê o ponto seguinte. Ver, aqui, é ter chão ligado embaixo
da reta inteira e a cápsula andar por ela sem esbarrar.

## Parede posta, parede tirada

A grade só sabe do que lhe contam. Depois de pôr, tirar ou mudar um corpo parado, chame `changed` com a caixa em que ele cabe. Se mudou de lugar, a
de antes e a de depois. Só as colunas perto da caixa são olhadas de novo.

`valid` diz se um caminho antigo ainda serve. É falso quando alguma mudança avisada depois dele toca em algum trecho, com a folga de um raio e um
detalhe. É uma conta de caixas, sem perguntar nada ao mundo: serve para chamar a cada quadro. Caminho mais velho que as últimas 64 mudanças é dado
como inválido.

Sem o aviso, o caminho continua passando por dentro da parede nova.

## O que ela não vê

- **Passagem estreita:** é achada com certeza quando a largura passa de dois raios mais o detalhe. Com raio de 30 cm, a porta de 90 cm pede o
  detalhe de 25 cm; com meio metro, ela some.
- **Rente à parede:** o caminho passa pelo meio de células livres, e fica a até um detalhe além da folga de que precisa.
- **Vão menor que o detalhe:** uma fresta no chão entre dois meios de coluna não é vista.
- **O que se mexe:** caixa solta e porta que abre entram na grade como parede, no lugar em que estavam. Dê a `Paths` só os grupos do que fica parado,
  e desvie do resto na hora de andar.
- **Dentro de um modelo fechado e oco**, maior que quem anda, a grade acha chão. É uma ilha sem ligação: gasta memória e não muda caminho nenhum.
- **Pular, nadar, escada de mão e porta trancada** não existem: só andar.
- **Área:** no máximo quatro milhões de colunas, o que dá 500 m de lado no detalhe de 25 cm. Cada lado conta arredondado para cima, e no mínimo
  uma coluna: a faixa muito comprida também bate no teto, por mais estreita que seja. Mundo maior pede uma `Paths` por região.
- **Andares:** uma coluna guarda no máximo 64, contando de cima. O que houver abaixo deles não entra na grade.

## O mesmo caminho sempre

O mesmo mundo, olhado do mesmo jeito, dá os mesmos pontos até a última casa: os empates da busca se resolvem pelo número do lugar, as contas não
juntam multiplicação com soma, e o cosseno, que cada sistema arredonda de um jeito, é feito com o dobro das casas.

O teste atravessa um ziguezague doze vezes e confere o número que junta todos os pontos. Saiu igual com GCC e Clang, com e sem otimizar, no mesmo
PC. Em outro processador, como ARM, **ainda não foi conferido**.

Os pontos pedidos também contam: `5 - i * 0.9f` dá um último bit diferente conforme o compilador junta ou não as duas contas, e o caminho sai
de outro ponto.

## Quanto custa

Medido em 31/12/2026, num PC de 16 threads, com outros programas abertos. Tudo roda numa thread só. O chão tem 100 m de lado, e quem anda é o de
saída.

| O quê | Detalhe de 0,5 m | Detalhe de 0,25 m |
|---|---|---|
| fazer a grade do chão vazio | 38 ms, para 40 mil lugares | 0,15 s, para 160 mil |
| fazer a grade com nove paredes de 90 m | 50 ms | 0,2 s |
| achar o caminho de um canto ao outro, 136 m em linha reta | 0,4 ms | 1,3 ms |
| o mesmo, em ziguezague pelas nove paredes, 770 m | 5 ms | 25 ms |
| avisar de uma parede nova, de 6 m | 0,2 ms | 0,6 a 0,8 ms |

Para repetir: `build/testes/fisica/atelie_paths_test --medir`.

- `find` zera um número por lugar a cada pedido. Numa grade de milhões de lugares, isso pesa mais que a busca: faça uma `Paths` por região.
- O caminho comprido e torto é o caro. Para muita gente indo ao mesmo lugar, peça um por quadro, e não todos de uma vez.
- **Não medido:** a memória, e o `valid`.

## Trocar a grade

Só `fisica/src/paths.cpp` sabe que é uma grade, e ele só usa as três perguntas do mundo: `ray`, `touching` e `sweep`. Para pôr uma malha de
navegação no lugar, escreva outro arquivo que faça o que `atelie/paths.h` diz e passe em `ctest --test-dir build -R paths`. Quem chama não muda. Os
caminhos mudam um pouco, e os comprimentos que o teste confere têm folga para isso: vão do menor caminho que existe ao que a grade faz.
