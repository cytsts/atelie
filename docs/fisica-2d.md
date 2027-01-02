# Física em 2D

Corpos que caem, batem e param, sensores, raios, o mapa de azulejos como chão e um personagem de plataforma pronto. O jogo só fala com
`atelie/physics2d.h`. Quem faz a conta é o [Box2D](https://github.com/erincatto/box2d), que fica escondido e se pode trocar. Em 3D, é a
[física](fisica.md). Num [projeto 2D](projeto.md) nada disto se escreve: a cena e o script bastam, em [fisica-na-cena.md](fisica-na-cena.md). Este guia é para quem
usa a física direto do C++.

```cpp
#include "atelie/physics2d.h"
using namespace atelie;

World2D world;                                                      // gravidade para baixo: y cresce para baixo, como na cena
world.add(Shape2D::box({40, 1}), {.at = {{0, .5f}}});               // chão parado, com o topo em y = 0
world.add(Shape2D::ramp({4, 2}), {.at = {{10, -1}}});               // rampa que sobe para a direita
world.add(Shape2D::box({3, .25f}), {.at = {{6, -2}}, .one_way = true});  // plataforma: se passa por baixo dela
Character2D hero(world, {0, -2});

world.step();                                                       // 60 vezes por segundo
hero.step({.way = 1, .jump = pressed});
sprite.at = camera.points(hero.at());                               // de metros para pontos da cena
```

No CMake: `target_link_libraries(jogo PRIVATE atelie::physics2d)`. Não precisa de placa de vídeo nem de janela.

## Medidas

A física mede em **metros**, com y para baixo e giro em graus, positivo de x para y: o mesmo lado da [cena 2D](imagens-2d.md#medidas), que mede em
pontos. `camera.points` e `camera.metres` convertem. Não use pontos direto na física: uma caixa de 16 metros cai devagar como um prédio.

## Formas

| Forma | Medida |
|---|---|
| `box` | de ponta a ponta |
| `ball` | raio |
| `capsule` | raio e altura total, em pé |
| `ramp` | largura e altura de um triângulo com a base embaixo; `true` no fim faz subir para a esquerda |
| `convex` | de 3 a 8 pontos, sem parte para dentro |

O lugar do corpo é o meio da forma, e na rampa é o meio do retângulo em volta dela. Medida impossível é recusada com o motivo.

## Corpos

`Motion` é o mesmo do 3D: `Fixed` fica parado, `Driven` é levado com `drive`, e `Free` tem peso. Estes campos de `Put2D` só existem em 2D:

| Campo | O que faz |
|---|---|
| `one_way` | segura só quem vem por cima. O lado de cima gira com o corpo. Em rampa, segura os soltos até 45°, e o personagem até o `steep` dele, se for mais, e no máximo 60° |
| `sensor` | não segura ninguém, e avisa quem entrou e quem saiu |
| `drag`, `spin_drag` | quanto perde de velocidade e de giro por segundo: com 1, sobram uns 37% depois de um segundo. Sem isto, a bola que rola não para. Só vale no `Free` |
| `upright` | não gira: bom para inimigo e para caixa que não pode tombar |
| `fast` | para o que é veloz não atravessar outro que se mexe. Parede parada ninguém atravessa, com ou sem isto |

Num jogo visto de cima, como minigolfe, o mundo é `World2D({0, 0})` e quem para a bola é o `drag`: ela anda ao todo cerca de velocidade ÷ `drag`, em metros, e
`resting()` diz quando parou.

Sem `mass`, o corpo pesa 100 kg por metro quadrado. Grupos são os [do 3D](fisica.md#grupos).

## Avisos

Depois de cada `step`, `touches()` diz quem encostou em quem e quem largou:

```cpp
for (const Touch& t : world.touches())
    if (t.sensor && t.began && t.a == door && t.b == hero.body()) open();
```

Num sensor, `a` é ele e `b` é quem entrou. Nos outros, a ordem não quer dizer nada. O aviso de um corpo tirado vem no passo seguinte, com o número
que ele tinha. Dois corpos parados ou levados não se avisam: para o personagem saber de um espinho ou de uma moeda, faça deles um sensor.

## Perguntas

`ray`, `sweep` e `touching` são as [do 3D](fisica.md#perguntas). Nenhuma vê sensor. O raio não vê o corpo em que começa, e por isso pode sair do meio do personagem.
`sweep` para a meio centímetro do que encontrou, para mais ou para menos.

## O mapa vira chão

```cpp
std::vector<Body> ground = add_solids(world, map, camera.points_per_metre, {}, {.friction = .8f});
```

No CMake: `atelie::physics2d_tiles`. Para escolher outros lugares, há `TileMap::blocks` e `add_blocks`. Cada retângulo de `solid_blocks` do [mapa de azulejos](mapa-de-azulejos.md#sólido) é um corpo parado, e o chão sai
sem emenda. Se o mapa mudar, tire os corpos que vieram e peça outra vez. Rampa e plataforma de um lado só são corpos à parte: na cena, é a peça do mapa que
[diz quais são](fisica-na-cena.md#o-mapa).

## Personagem

`Character2D` anda, sobe rampa, pula, empurra caixa, vai junto com a plataforma que o carrega e passa por baixo da de um lado só. A cada passo, diga o
que o jogador quer:

| `Intent` | O que é |
|---|---|
| `way` | de -1, para a esquerda, a 1 |
| `jump` | o botão está apertado. Pula uma vez só, até soltar; soltar no meio faz subir menos |
| `drop` | desce da plataforma de um lado só em que está, e das vizinhas em que encosta |

Os ajustes ficam em `hero.skills`, e podem mudar no meio do jogo, como quando se ganha uma habilidade:

| Ajuste | Padrão | O que é |
|---|---|---|
| `speed` | 6 m/s | o mais que anda |
| `gain`, `air_gain` | 60 e 30 m/s² | quão depressa chega lá, no chão e no ar |
| `jump` | 2,2 m | a altura do pulo |
| `fall` | 18 m/s | o mais depressa que cai |
| `steep` | 50° | rampa mais íngreme que isso é parede |
| `late`, `early` | 0,08 e 0,1 s | ainda pula logo depois de sair da beira, e o botão apertado pouco antes do chão vale |
| `strength` | 600 N | a força para empurrar. Uma caixa de 100 kg com atrito 0,5 pede 490 |

Ajuste negativo ou que não é número, e `steep` fora de 1 a 89, `hero.step` recusa com `std::invalid_argument`, dizendo qual.

Para as habilidades há o que ler e o que mandar. Pulo duplo, mola e pancada: `hero.speed({vx, -7})`. Pulo na parede: `hero.wall()` diz de que lado ela
está. Arranco: `hero.dash({12, 0}, .2f)` anda 2,4 m, no chão ou no ar, sem cair e sem ouvir o `way`; bater, pular ou descer o acaba, e `dashing()`
diz se ainda dura. Pela rampa que se sobe, ele segue. Para cima, sobe só o que se pediu: no fim a subida zera, e a velocidade para o lado vai sumindo. `grounded()`, `ground()` e `speed()` escolhem a animação.

Ele não é um corpo solto: pergunta ao mundo o que há em volta e decide onde parar. Por isso não treme, não escorrega parado na rampa, não engancha
em emenda e sobe sozinho degrau de até 10 cm. O corpo dele, `hero.body()`, vai atrás: os soltos batem nele, e os sensores o veem. É um
centímetro mais magro que ele em toda a volta. `hero.at(lugar)` o põe lá parado; `hero.reshape` muda o lugar, o tamanho e o grupo sem parar, e aí o corpo
é outro.

**O que ele não faz:** não pesa na caixa nem na gangorra em que sobe; não se abaixa; e, esmagado entre duas paredes, não avisa.

## Pelo script

```cpp
#include "atelie/physics2d_script.h"

auto list = script_functions(editor);
for (auto& f : script_functions(world)) list.push_back(f);
auto script = lua_script(list);
script->send("bateu", {double(crate.id)});
```

```lua
function bateu(caixa)
  corpo_empurrar(caixa, {200, 0})
  local chao = raio({5, -9}, {0, 20})       -- {corpo, x, y, distância}, ou nil
end
```

São quatro: `corpo_em`, `corpo_velocidade`, `corpo_empurrar` e `raio`. No CMake: `atelie::physics2d_script`. Servem ao programa em C++ que tem o mundo na
mão: o script conhece o corpo pelo número, que o jogo manda no evento, e mede em metros. Num projeto, são [outras](fisica-na-cena.md#o-que-o-script-ganha), pela
peça e em pontos.

## O mesmo resultado sempre

Os mesmos corpos, na mesma ordem, com os mesmos passos, dão o mesmo lugar até a última casa. Um teste repete um percurso de 25 segundos, com mapa,
rampa, elevador, 90 corpos soltos e o personagem, e confere um número feito do caminho inteiro. Para isso:

- Use sempre `step()` com o mesmo tempo. Se o quadro demorou, dê mais passos, e não um passo maior.
- O módulo é compilado sem conta aproximada (`-fno-fast-math -ffp-contract=off`), e seno e cosseno são nossos: os do sistema mudam de um para outro.
- A conta que o seu jogo faz e entrega à física, como o lugar de um elevador, também precisa dar igual: compile essa parte com
  `-ffp-contract=off`.
- Cada mundo roda numa thread só.

O número foi o mesmo em todo jeito de compilar que se tentou no PC. **Em ARM, como no celular, ainda não se conferiu.**

## Quanto custa

Medido em 01/01/2027, num Ryzen 7 5700G, com outros programas abertos. A física em 2D usa uma só:

| O quê | Tempo |
|---|---|
| mil caixas caindo e se empilhando, por passo | 0,2 ms na média, 0,4 ms no pior |
| cinco mil, por passo | 1,5 ms na média, 3 ms no pior |
| mil raios | 0,3 ms |
| o personagem andando e pulando, por passo | 0,001 ms |

## Trocar de biblioteca

Só `fisica/src/box2d.cpp` conhece o Box2D. O validador recusa quem o incluir em outro lugar, até no nosso cabeçalho. Para trocar: escreva outro arquivo que
faça o que `atelie/physics2d.h` diz, mude `fisica/CMakeLists.txt` e passe em `ctest --test-dir build -R physics2d`. O número do percurso, em
`testes/fisica/physics2d.cpp`, se escreve de novo, e os ajustes do personagem pedem revisão.

## O que falta

- Juntas, como corda, dobradiça e mola, existem no Box2D e ainda não têm interface nossa.
- Chão em curva, como morro, se faz com várias formas `convex`. O personagem passa liso nas emendas; uma bola solta pode dar um pulinho.
