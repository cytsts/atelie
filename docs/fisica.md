# Física

Corpos que caem, batem e param, e perguntas como "o que há na frente?". O jogo só fala com `atelie/physics.h`. Quem faz a conta é o
[Jolt](https://github.com/jrouwe/JoltPhysics), que fica escondido e se pode trocar.

```cpp
#include "atelie/physics.h"
using namespace atelie;

World world;                                                   // gravidade para baixo, em z
world.add(Shape::box({20, 20, 1}), {.at = {{}, {0, 0, -.5f}}}); // chão parado, com o topo em z = 0
const Body ball = world.add(Shape::ball(.5f), {.at = {{}, {0, 0, 5}}, .motion = Motion::Free, .bounce = .6f});

world.step();                                                  // 60 vezes por segundo
const Rigid now = world.place(ball);                           // onde desenhar a bola
```

No CMake: `target_link_libraries(jogo PRIVATE atelie::physics)`. Não precisa de placa de vídeo nem de janela.

## Formas

| Forma | Medida | Serve a |
|---|---|---|
| `box` | de ponta a ponta | qualquer corpo |
| `ball` | raio | qualquer corpo |
| `capsule` | raio e altura total, em pé | qualquer corpo; é a do personagem |
| `mesh` | triângulos | só corpo parado |
| `terrain` | alturas numa grade; `NAN` é buraco | só corpo parado |

Medidas em metros. Uma forma serve a quantos corpos se quiser. Medida impossível é recusada com o motivo.

## Quem se mexe

| `Motion` | O que é | Exemplo |
|---|---|---|
| `Fixed` | nunca se mexe sozinho | chão, parede |
| `Driven` | o jogo leva com `drive`, nada o segura, e ele empurra | elevador, porta |
| `Free` | tem peso, cai e é empurrado | caixa, barril |

- **Peso:** sem `mass`, o corpo pesa o mesmo que água do tamanho dele. Um metro cúbico tem uma tonelada.
- **Veloz e pequeno:** com `fast`, uma bala não atravessa parede fina. Custa mais; use só onde precisa.
- **Descanso:** quem parou deixa de gastar tempo. Acorda se alguém bate nele, ou se o apoio sai.
- **Afundar:** um corpo parado entra até 2 cm no que o segura. É a folga do Jolt, e evita que ele trema.

## Grupos

Cada corpo tem um grupo, de 0 a 15, e diz com quais se encontra. Os dois precisam querer:

```cpp
enum { Ground, Hero, Ghost };
world.add(shape, {.at = place, .motion = Motion::Free, .group = Ghost, .meets = Groups(1 << Ground)});  // passa pelo herói, e não pelo chão
```

As perguntas também aceitam grupos: `world.ray(from, way, 1 << Ground)` só vê o chão.

## Perguntas

| Pergunta | Responde |
|---|---|
| `ray` | o primeiro corpo num segmento de reta |
| `sweep` | o mesmo, com uma forma andando: "cabe até onde?" |
| `touching` | todos os que encostam numa forma posta ali |

`ray` e `sweep` dizem o corpo, o ponto, para onde a superfície olha e quanto se andou até lá.

## O mesmo resultado sempre

Mesmos corpos, na mesma ordem, com os mesmos passos, dão o mesmo lugar até a última casa, com uma thread ou oito, no PC e no celular. Um teste confere
com 600 corpos caindo uns nos outros. O do celular rodou num processador ARM imitado, compilado com o kit do Android; num aparelho, ainda não.

Use sempre `step()` com o mesmo tempo. Se o quadro demorou, dê mais passos, e não um passo maior.

## Quanto custa

Medido em 31/12/2026, num PC de 16 threads, com outros programas abertos:

| O quê | Tempo |
|---|---|
| mil caixas caindo e se empilhando, por passo | 0,4 ms |
| cinco mil, por passo | 1,4 ms na média, 11 ms no pior |
| 60 mil caixas paradas, por passo | menos de 0,01 ms |
| mil raios | 0,9 ms |
| criar um terreno de um quilômetro, com um ponto por metro | 53 ms |

## Trocar de biblioteca

Só `fisica/src/jolt.cpp` conhece o Jolt. O validador recusa quem incluir o Jolt em outro lugar, até no nosso cabeçalho.

Para trocar: escreva outro arquivo que faça o que `atelie/physics.h` diz, mude `fisica/CMakeLists.txt` e passe em
`ctest --test-dir build -R physics`. O jogo não muda uma linha. O jeito de cair e pular muda um pouco, porque duas bibliotecas nunca dão a mesma
conta: reveja os ajustes do personagem.
