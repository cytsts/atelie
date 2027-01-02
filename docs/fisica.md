# Física

Corpos que caem, batem e param, e perguntas como "o que há na frente?". O jogo só fala com `atelie/physics.h`. Quem faz a conta é o
[Jolt](https://github.com/jrouwe/JoltPhysics), que fica escondido e se pode trocar. Jogo em 2D usa a [física em 2D](fisica-2d.md).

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

Medidas em metros. Uma forma serve a quantos corpos se quiser, e `scaled` dá a mesma forma em outro tamanho, sem gastar memória de novo. Medida
impossível é recusada com o motivo.

## A cena vira colisão

O que se vê é o que para quem anda. Não se modela duas vezes:

```cpp
#include "atelie/solids.h"

Flaws flaws;                                                   // o que não deu, com a peça e o motivo; o resto entra
const Solids solids(world, library.whole(*scene, "fase.cena.toml", flaws), read, flaws);

if (const auto hit = world.ray(eye, way)) solids.piece(hit->body);  // o número da peça em que o raio bateu
```

`read` abre o modelo; no computador, é `load_mesh` com a pasta do projeto na frente. No CMake: `atelie::solids`.

Toda peça com `malha.arquivo` entra com a forma do modelo, no lugar, no giro e no tamanho dela. Por folha e grade se
passa: é o pedaço que a imagem fura. O tronco para, mesmo com o material da folha. Grama feita de malha inteira também para: diga `nenhuma` nela. Para
mudar, na cena:

| Campo | O que faz |
|---|---|
| `colisao.forma = "nenhuma"` | passa-se por dentro dela |
| `colisao.forma = "caixa"` | a caixa em volta do modelo inteiro, com folha e grade: mais leve, melhor para móvel e degrau, e é como uma grade ou uma sebe passa a parar alguém |
| `colisao.medida = [4, 0.2, 2]` | uma caixa dessa medida, de ponta a ponta, no lugar da peça. Vale sem modelo nenhum: é a parede invisível |

A forma fica mais leve que o desenho quando dá para tirar mais da metade dos triângulos, e então se afasta dele perto de 2 cm no pior lugar. Chão com
morros não se alivia: o pé fica onde se vê.

Para ver o que uma cena, ou um modelo, tem de colisão, sem placa de vídeo:

```
build/fisica/colisao fase.cena.toml foto.png --de 12,-9,4 --para 0,0,1
```

Ele diz quantos corpos e triângulos são e quanto demorou, e tira uma foto feita só de raios, com um tom para cada peça.

**Falta:** a forma fica pronta só na memória, e se refaz a cada vez que o jogo abre.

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

Para ir de um lugar a outro desviando do que para alguém, há os [caminhos](caminhos.md), feitos em cima destas três perguntas.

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
| um chão de um quilômetro que veio como modelo, com 500 mil triângulos | 0,6 s |
| uma casa de 1,5 milhão de triângulos, que fica com 195 mil | 2,4 s, e mais 3 s para ler o arquivo |
| pôr no mundo cinco mil peças dessas formas | 3 ms |

## Trocar de biblioteca

Só `fisica/src/jolt.cpp` conhece o Jolt. O validador recusa quem incluir o Jolt em outro lugar, até no nosso cabeçalho.

Para trocar: escreva outro arquivo que faça o que `atelie/physics.h` diz, mude `fisica/CMakeLists.txt` e passe em
`ctest --test-dir build -R physics`. O jogo não muda uma linha. O jeito de cair e pular muda um pouco, porque duas bibliotecas nunca dão a mesma
conta: reveja os ajustes do personagem. O teste guarda um número que é o resultado do Jolt, em `testes/fisica/physics.cpp`: com outra biblioteca ele se
escreve de novo, e alguma folga dos testes pode pedir ajuste.
