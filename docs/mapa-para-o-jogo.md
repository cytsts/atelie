# Mapa que o jogo entende

Parede barra, lava machuca, porta leva a outro mapa. O [mapa de azulejos](mapa-de-azulejos.md) guarda, junto da pintura, o que cada lugar quer dizer, e o
jogo pergunta. No [jogador](#no-jogador), o script pergunta, a física segura e a passagem leva, sem C++. Tudo se pinta [na janela](montar-2d.md#o-que-o-jogo-entende) ou por comando, com desfazer. Por enquanto no Linux.

| O quê | Onde se diz | O que o jogo pergunta |
|---|---|---|
| lado que não se atravessa, parede | no azulejo da folha, ou no terreno | `can_go`, `solid` |
| dano, balcão, escada, marca livre | no azulejo da folha, ou no terreno | `here`, `ahead` |
| região, com quem aparece nela | pintada por cima do mapa | `zone_at`, `zones` |
| fundo que anda mais devagar | na camada | `show` já desenha assim |
| tamanho do mapa, e se ele dá a volta | no mapa | `can_go`, `wrap` |
| passagem para outro mapa | num retângulo do mapa | `passage_at` |
| árvore dos mapas | em cada mapa, que diz quem é o pai | `MapTree` |

## Perguntar

```cpp
#include "atelie/tilemap.h"

if (map.can_go(x, y, x + 1, y)) x++;                      // posso ir daqui para lá? Só para um vizinho
const TileRules here = map.here(x, y);                    // o que há aqui: here.shut, harm, counter, ladder e mark
const auto with = map.ahead(x, y, side_named("cima"));    // com que lugar se fala, olhando para cima: passa por cima do balcão
if (const int zone = map.zone_at(x, y)) fight(map.zones.at(zone).encounters);
if (const Passage* door = map.passage_at(x, y)) travel(door->to, door->x, door->y, door->facing);  // `to` vazio é este mesmo mapa
```

No script, são estas. O [jogador](projeto.md) já as põe na lista; num programa seu, junte-as com `map_questions`:

```cpp
auto list = script_functions(editor);
for (auto& question : map_questions([&] { return current; })) list.push_back(question);  // `current` é o mapa de agora: um ponteiro, nulo se não há
```

```lua
if posso_ir(eu, la) then eu = la end
vida = vida - no_lugar(eu, "dano")
local mapa = passagem_em(eu, "para")
if mapa == "" then eu = passagem_em(eu, "chega")
elseif mapa then ir(mapa, passagem_em(eu, "chega"), passagem_em(eu, "olha")) end
```

Em Lua, `""` é verdadeiro: ele quer dizer que a passagem leva a outro lugar deste mapa, e `nil`, que ali não há passagem.

| Função | Argumentos | O que devolve |
|---|---|---|
| `posso_ir` | `de`, `ate` | `true` ou `false` |
| `no_lugar` | `em`, `campo`: `fecha`, `dano`, `balcao`, `escada` ou `marca` | o valor; a marca é `nil` se não há |
| `a_frente` | `em`, `lado` | o lugar com que se fala |
| `regiao_em` | `em` | o número da região, ou `nil` |
| `encontros` | `regiao` | a lista de quem aparece nela |
| `passagem_em` | `em`, `campo`: `para`, `chega` ou `olha` | o valor, ou `nil` se ali não há passagem |

## No jogador

Num [projeto 2D](projeto.md), a peça com `mapa.arquivo` basta. Com mais de um mapa na cena, responde o que está em `camera.limite`; sem ele, o da primeira peça,
na ordem dos números. Um jogo pronto, com campo, casa e gruta, está em [exemplos/mapas](../exemplos/mapas/LEIA-ME.md).

```lua
function passo()
  atravessar("heroi")                                       -- está numa passagem? vai
end
```

```lua
ir("mapas/gruta.mapa.toml", {2, 6}, "direita")              -- ou vai de qualquer lugar: o mapa, o lugar na grade e para onde olha
ir{cena = "cenas/vila.cena.toml", em = "cama"}              -- ou a cena, e uma peça dela
```

| Função | Argumentos | O que faz |
|---|---|---|
| `ir` | (`mapa`), (`lugar`), (`olha`), (`cena`), (`em`), (`quem`), (`segundos`) | escurece, troca, põe a pessoa no lugar e clareia. `em` é uma peça, ou `{x, y}` em pontos, no lugar de `lugar`. `segundos` é cada metade, 0.3 se falta; com 0, já |
| `atravessar` | (`quem`) | se ela pisa numa passagem, faz o `ir` que a passagem diz, e devolve `true` |
| `onde` | (`quem`) | `{cena = , mapa = , lugar = }`, para guardar. `ir` aceita essa tabela como está |
| `lugar_de` | `de`: uma peça, ou `{x, y}` em pontos | o lugar na grade em que ela pisa |
| `ponto_de` | `lugar`, (`quem`) | o ponto da cena no meio do azulejo ou, com `quem`, o `lugar.em` dela quando pisa ali |
| `encontrar` | `regiao`, (`sorteio`) | sorteia um nome da lista da região, ou dá `nil`. O repetido sai mais vezes, e a [semente](sorteio-e-conta-longa.md) repete a partida |

Sem `quem`, é quem a câmera segue. Ao chegar, todos os scripts ouvem `chegou(quem, olha, mapa)`, com `olha` vazio se ninguém disse o lado.

- **Mapa ou cena?** `ir` só com o mapa `mapas/vila.mapa.toml` abre a cena `cenas/vila.cena.toml`, se ela existe. Se não, troca o mapa na cena de agora, e as
  outras peças dela ficam: é o jeito de ir de sala em sala. Quem mora num mapa só vai na cena dele.
- **No escuro,** a física e os scripts continuam, mas `acao`, `apertou` e `dedo` respondem que nada está apertado. A tecla que segue apertada volta a valer na
  chegada, sem contar como nova.
- **O escuro do seu jeito:** com `segundos = 0`, `ir` não escurece nem clareia. Se a tela já estava toda coberta por `escurecer`, chega-se com ela coberta, da mesma
  cor, também noutra cena: chame `escurecer(0, 0.3)` na chegada. Se em um segundo ninguém chama `escurecer`, ela clareia sozinha; para ficar mais no escuro, peça
  `escurecer(1, 0)` de novo. Isso só vale quando muda a cena ou o mapa: depois de um `ir` só com `lugar` ou `em`, na mesma cena, ela fica coberta até alguém clarear.
- **Quem chega em cima de uma passagem** não volta por ela: ela vale de novo depois que se sai.
- **Os pés** ficam na beira de baixo do lugar, no meio, pelo `corpo.medida` ou, sem corpo, pela imagem. Num personagem de lado, é o lugar logo acima do chão.
- **Se o mapa ou a cena não abre,** o jogo avisa e segue onde estava.
- **A velocidade não passa.** Quem sobe de uma sala para a de cima chega parado: ponha a chegada ao lado do buraco, sobre chão.

**A partida guardada** leva o mapa e o lugar com uma linha, e volta com outra:

```lua
jogo.onde = onde()
guardar(jogo)
-- e, ao abrir o jogo:
ir(recuperar().onde)
```

O mapa guardado pode ter saído do jogo numa versão nova. `ir` o recusa antes de mexer em qualquer coisa, e `pcall` deixa escolher outro lugar:

```lua
if not pcall(ir, jogo.onde) then ir("mapas/campo.mapa.toml") end
```

**Na física,** segura por todos os lados o lugar fechado dos quatro, seja por `solido`, por `fecha` ou por duas camadas juntas; e só por cima, como uma plataforma,
o que fecha em cima e deixa algum lado aberto. Veja [o mapa na física](fisica-na-cena.md#o-mapa).

**Num evento sem código,** o comando [`ir`](eventos.md#as-peças-de-um-mapa) faz a mesma viagem, e a partida guarda o mapa sozinha.

**De C++,** um módulo que também leva a pessoa usa `GameMaps::go`, com o mesmo escuro e a mesma chegada. Guia em
[game_maps.h](../jogador/include/atelie/game_maps.h).

## As regras

- **Lado fechado** não se atravessa nem para entrar nem para sair. Para passar entre dois lugares, os dois lados que se encostam têm de estar abertos.
  Parede é o lugar fechado dos quatro lados; `solido = true`, no terreno, é o mesmo que fechar os quatro.
- **Na diagonal** só se passa se os dois caminhos em volta do canto estão livres: ninguém corta quina de parede.
- **As camadas se somam.** Fecha o que qualquer uma fecha, vale o maior dano, e a marca é a da camada mais da frente que tem uma. O que um azulejo diz se
  soma ao que o terreno dele diz. Camada escondida conta, e serve para barrar sem aparecer. A de fundo não conta.
- **Lugar sem azulejo é livre.** Com `area`, ninguém sai do tamanho do mapa; sem ela, o mapa não tem beira.
- **O dano é um número.** De quanto em quanto tempo ele vale, se por passo ou por segundo, o jogo decide. O mesmo vale para de quanto em quanto
  se encontra alguém.
- **Balcão** não barra por si: quase sempre se fecha também os quatro lados dele. `ahead` pula um balcão só.

## O fundo

Uma camada com `paralaxe` diferente de 1 anda em outra velocidade: 0.5 é a metade da câmera, 0 fica parada na tela, e mais de 1 passa na frente, mais
depressa. Várias camadas com números diferentes dão a profundidade. `show` cria a camada de desenho já assim, e ela segue o mapa, também quando se troca de
mapa; a que o jogo criou antes, com o mesmo nome, fica como ele quis.

## O mapa que dá a volta

`volta = ["x"]` liga os lados, `["y"]` liga em cima e embaixo, e os dois juntos fazem um mundo sem beira. Ele precisa de `area`. `show` repete o mapa até
encher a tela, ou, de muito longe, 2048 lugares em cada sentido, dentro do [teto de um quadro](mapa-de-azulejos.md#quanto-custa), e todas as perguntas aceitam lugar fora de `area`: valem para o lugar depois da volta.
Deixe a pessoa e a câmera seguirem andando, sem trazê-las de volta: é o que mantém o fundo sem salto. A [física](fisica-na-cena.md#o-mapa) se repete junto. Pintar além da emenda, por comando ou na janela, é
pintar do outro lado. Para guardar o lugar na partida, `wrap` o traz para dentro.

## Passagens e a árvore

Uma passagem é um lugar, ou um retângulo, que leva a um lugar de outro mapa, e diz para que lado se chega olhando. O caminho do mapa é a partir da pasta
do projeto. Ela só diz aonde leva: quem vai é [`atravessar`](#no-jogador). Duas passagens não dividem lugar, e cabem 1000 num mapa.

No mapa que dá a volta, ela pode passar da emenda: num mapa de 0 a 15, a que vai de 14 a 17 vale em 14, 15, 0 e 1, e aparece dos dois lados na janela.

A árvore não tem arquivo: cada mapa diz o pai, e duas pessoas que criam mapas ao mesmo tempo não brigam no git. Ela serve para achar os mapas, e não muda o
jogo.

```
build/nucleo/mapa --arvore fases     # os mapas da pasta, as passagens de cada um, e o que está errado
vila.mapa.toml  Vila
    - porta, em [3, 4], leva a casa.mapa.toml, [2, 7], olhando para cima
  casa.mapa.toml  Casa do ferreiro
```

São defeitos: arquivo que não abre, não é comum ou passa de 64 MB, pai que não há, mapa que fica dentro de si mesmo, e passagem que leva a mapa que não há
ou para fora do tamanho dele. No programa, `MapTree::load(pasta)` lê todos, com `lines()` e `flaws()`, em
[map_tree.h](../nucleo/include/atelie/map_tree.h).

## Comandos

| Comando | O que faz |
|---|---|
| `propriedade azulejo=` ou `terreno=` `[fecha=] [dano=] [balcao=] [escada=] [marca=]` | o que ele faz; muda só o que vier |
| `regiao numero= [nome=] [encontros=]` | cria uma região, de 1 a 999, ou muda uma |
| `marcar em= [ate=] regiao= [balde=]` | pinta a região num lugar, num retângulo ou, com `balde=true`, na área ligada. 0 tira |
| `camada numero= paralaxe=[x, y]` | quanto da câmera a camada acompanha, de 0 a 10 |
| `limites [area=] [volta=]` | o tamanho, `[x, y, x, y]`, com os dois cantos dentro, e a volta. `[]` tira |
| `passagem numero= [em=] [ate=] [para=] [chega=] [olha=]` | cria uma passagem, ou muda uma. A nova pede `em` e `chega` |
| `tirar passagem=` | tira uma passagem |
| `pai mapa=` | de quem este mapa fica dentro, na árvore. Vazio o solta |

```
build/nucleo/mapa --fazer vila.mapa.toml 'propriedade terreno="lava" dano=10' 'propriedade azulejo=12 fecha=["cima"]' \
    'regiao numero=1 nome="Mata" encontros=["lobo", "lobo", "morcego"]' 'marcar em=[0, 0] ate=[9, 4] regiao=1' \
    'passagem numero="porta" em=[3, 4] para="casa.mapa.toml" chega=[2, 7] olha="cima"'
```

## No arquivo

Tudo é campo novo que pode faltar: o arquivo de antes abre igual e, regravado, sai igual.

```toml
[mapa]
pai = "mundo.mapa.toml"
area = [0, 0, 39, 24]
volta = ["x"]

[terreno.lava]
regra = "lados"
primeiro = 64
dano = 10
marca = "quente"

[azulejo.12]
fecha = ["cima", "esquerda"]
escada = true

[regiao.1]
nome = "Mata"
encontros = ["lobo", "lobo", "morcego"]

[passagem.porta]
em = [3, 4]
ate = [4, 4]
para = "casa.mapa.toml"
chega = [2, 7]
olha = "cima"

[camada.serra]
ordem = -5
paralaxe = [0.5, 0.25]

[regioes]
y0.x0 = [1, 1, 1]
```

`[regioes]` tem as fileiras da pintura das regiões, como as de uma camada. Os azulejos sem nada a dizer não aparecem.

## Testes

`map_rules` confere cada pergunta, cada comando com o desfazer, o arquivo, o desenho da volta e a árvore; `tilemap_toml`, que o leitor de TOML do Python lê a
mesma coisa; `game_maps`, o script, a viagem e a física no jogador; `game_maps_example`, o jogo dos três mapas, do começo ao fim, duas vezes; `formats` guarda um exemplo com todos os campos; `paint` e `editor-world`, a [janela](montar-2d.md#testes).

## O que ainda não faz

- **Ponte.** As camadas se somam: por cima de água que barra, a ponte continua barrada. Apague a água embaixo dela.
- **Plataforma que se sobe por baixo, nas perguntas.** Para `posso_ir`, o lado fechado barra nos dois sentidos; na física, o de cima deixa subir.
- **A borda do terreno na emenda da volta.** Ela não olha para o outro lado do mapa: acerte a beira com azulejos postos pelo número.
- **O balde na emenda da volta.** Ele para na beira do mapa, e não segue do outro lado: clique uma vez em cada.
- **Fundo com imagem grande.** O fundo é feito de azulejos da folha do mapa, e não se repete sozinho: pinte-o do tamanho que a câmera alcança, ou use o
  mapa que dá a volta.
- **Na física:** os lados fechados que não são os quatro, nem só o de cima, não seguram; o mapa que dá a volta segura numa volta só; e a beira de `area` não barra:
  ponha parede, ou uma passagem.
- **Ligar ao [achar caminho](caminhos.md)**, que ainda não lê o mapa.
- **Agente pelo [MCP](mcp.md):** os comandos do mapa ainda não estão lá; há a ferramenta `mapa`.
