# Animação

Personagem com ossos: tocar os movimentos que vieram no modelo, misturar dois ou mais, passar de um para outro sem tranco e assentar os pés no
chão. A conta mora em `atelie/animation.h` e não precisa de placa de vídeo nem de física. Quem dobra a pele é a placa. O personagem 2D, de folha
de quadros, é outra conta, com os mesmos nomes: [animação em quadros](animacao-em-quadros.md).

```cpp
#include "atelie/model.h"                                      // traz atelie/animation.h
using namespace atelie;

std::string why;
auto hero = load_figure("heroi.glb", why);                     // a malha parada, os ossos e os movimentos; vazio se não deu
const int model = models.add(hero->mesh);                      // sobe para a placa, com os ossos de cada ponto

Mixer mixer;
mixer.play(hero->clips[0]);                                    // começa no primeiro movimento
mixer.play(hero->clips[1], .3f);                               // e passa para o segundo em 0,3 s

// A cada quadro:
mixer.advance(seconds);
Pose pose = mixer.pose(hero->skeleton);
plant(hero->skeleton, pose, legs, where, ground);              // os pés vão para o chão
const std::vector<Affine> bones = skin(hero->skeleton, pose);
copies.push_back({model, place, bones.data()});                // `bones` tem de durar até `models.draw` voltar
```

No CMake: `target_link_libraries(jogo PRIVATE atelie::summary)` para ler do arquivo, ou só `atelie::animation` para quem faz os ossos por código.
Metros, com z para cima; a frente do personagem do glTF é −y.

## Ver

```
build/modelos/modelos --boneco                          # um boneco de caixas: um segundo parado, e passa a andar em volta de uma rampa
build/modelos/modelos --animar heroi.glb                # o seu modelo, tocando o primeiro movimento
build/modelos/modelos --sem-janela --boneco --tempo=1.2 foto.png   # a foto de um instante
```

Na janela, **P** liga e desliga os pés no chão, e **1** a **9** trocam de movimento. O boneco, os ossos, os dois movimentos e a rampa são feitos por
código, em [walker.cpp](../exemplos/modelos/walker.cpp); nada foi baixado.

## O que se lê do modelo

`load_figure` lê de um `.glb` ou `.gltf`:

- **Ossos:** toda peça do arquivo vira um osso, com nome e pai. A peça que não é pele, como uma espada presa na mão, vai inteira com o osso dela.
- **Pele:** até quatro ossos por ponto. Se o arquivo traz mais, ficam os quatro que mais puxam.
- **Movimentos:** lugar, giro e tamanho de cada osso, com os três jeitos de ir de uma marca a outra: em degrau, em linha reta e em curva
  (`STEP`, `LINEAR` e `CUBICSPLINE`).

Parado, o personagem fica igual ao que `load_mesh` lê do mesmo arquivo; um teste confere. Trilha estragada, com tempo que anda para trás ou número
que não existe, fica de fora, e o resto do movimento vale.

## Misturar

| Para | Use |
|---|---|
| tocar um movimento | `mixer.play(clip)` |
| passar para outro sem tranco | `mixer.play(outro, segundos)`: um some enquanto o outro entra. Com zero, troca na hora: a pose seguinte já é só a dele |
| tocar dois juntos, como andar e correr | ponha os dois em `mixer.playing` e mude o `weight` de cada um |
| mais devagar, mais rápido, de trás para a frente | `speed` |
| tocar uma vez só | `loop = false`: para no fim. Depois de acabar, `mixer.play` nele de novo recomeça |
| a conta crua | `sample` põe um instante de um movimento numa pose; `mix` mistura duas poses |

Os pesos não precisam somar um: a mistura acerta. O lugar e o tamanho vão em linha reta; o giro, pelo caminho mais curto. Com três ou mais, cada um
entra na ordem da lista.

## Pé no chão

Um movimento é feito num chão reto. `plant` conserta a pose para o chão de verdade:

```cpp
const std::vector<Leg> legs = {{thigh_left, shin_left, foot_left, .09f}, {thigh_right, shin_right, foot_right, .09f}};  // os ossos, e do tornozelo até a sola
const Ground ground = [&](float x, float y) { return Floor{terrain.height(x, y), terrain.up(x, y)}; };
plant(skeleton, pose, legs, where, ground);
```

- **Quem diz onde é o chão é o jogo.** `Ground` é uma função que recebe um ponto do mundo e devolve a altura e para onde o chão olha. Pode vir de
  um mapa de alturas, de uma conta ou de um raio da [física](fisica.md): a animação não conhece nenhum deles. Ligar os dois é a tarefa 7.3.
- **O corpo vai com o pé mais baixo**, para ele alcançar; as outras pernas dobram, com o joelho do lado em que já estava. Com a perna reta, vale
  `Leg::knee`, que nasce apontando para a frente.
- **O pé inclina** como o chão debaixo dele.
- **O que o movimento levanta continua levantado:** o pé que está no ar num passo fica no ar, o mesmo tanto.
- **Buraco e barranco:** se o chão está mais de `most` (40 cm) acima ou abaixo, ou a altura não é número, essa perna fica como o movimento a deixou.
- A perna são três ossos em fila: coxa, canela e pé, cada um filho do anterior. Só `reach`, sem o resto, serve para um braço alcançar uma maçaneta.

`plant` não lembra do quadro anterior. Num degrau o pé troca de altura de uma vez; quem quiser a troca macia mistura a pose nova com a de antes.

## Na placa

A malha com ossos leva mais 12 bytes por ponto: quem puxa e quanto. A cada quadro sobem três linhas de quatro números por osso de cada cópia à vista,
e a sombra dobra a pele. `posed` faz a mesma conta no processador; o teste `models` tira a foto dos dois jeitos e compara.

Cada cópia tem a sua pose, e todas as de um modelo continuam num desenho só. Para pular a cópia que não aparece, o motor usa uma bola que guarda a
pose inteira, tirada de onde cada osso leva a malha parada: é folgada, e nunca corta o que se vê.

## O mesmo resultado sempre

A conta não usa relógio, sorteio nem thread, e é compilada sem juntar multiplicação com soma. O mesmo programa dá os mesmos números, até a última
casa: um teste confere com 600 quadros de caminhada, passagens e pés no chão. Entre máquinas de processador diferente, a mistura de giros passa
pelo seno e pelo arco-cosseno da biblioteca do sistema, e ainda não foi conferida fora do PC.

## Quanto custa

Medido em 31/12/2026, num Ryzen 7 5700G, com outros programas abertos: a conta de um quadro de um personagem de 64 ossos, com dois movimentos
misturados, os pés no chão e a pele pronta para a placa, leva 0,01 ms numa thread. Cem personagens assim, 1 ms. O teste `animation` mostra o número
da sua máquina. O que a placa gasta para dobrar a pele ainda não foi medido com um personagem de verdade: o boneco tem uns 200 triângulos.

## O que ainda não faz

- **Troca de forma da malha** (morph): o rosto que fala e pisca não se lê.
- **Ligação com a cena e com a física:** o personagem ainda não é uma peça da cena, e o chão vem de quem chama. A física entra na tarefa 7.3.
- **Passo que não escorrega:** andar não empurra o personagem; quem o leva é o jogo, e o pé pode deslizar.
- **Camadas e máscaras:** acenar só com o braço enquanto anda pede dizer que ossos cada movimento mexe.
- **Peça espelhada presa num osso:** fica do avesso.
- **Celular:** nada disto foi medido no Android.
