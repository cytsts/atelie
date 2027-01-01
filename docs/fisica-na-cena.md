# Física na cena

Num [projeto 2D](projeto.md), a peça cai, bate, para e é empurrada com poucas linhas na cena, sem C++. O mapa de azulejos vira chão sozinho, e há um
personagem que já sabe andar e pular. Quem faz a conta é a [física em 2D](fisica-2d.md).

![À esquerda, a fase de plataforma, com a caixa, a moeda e a ponte; à direita, o campo de minigolfe visto de cima, com a mira saindo da bola](imagens/fisica-na-cena.jpg)

```
python3 exemplos/fisica/criar.py ~/fisica            # cria as duas cenas da foto
build/jogador/jogador ~/fisica/plataforma            # A e D andam, espaço pula, S desce da ponte
build/jogador/jogador ~/fisica/minigolfe             # puxe o mouse para trás e solte; ou A e D viram a mira, e espaço dá a tacada
```

## Um jogo inteiro

Estes são todos os arquivos, menos as imagens. O teste roda este texto como está.

```toml
# projeto.toml
[projeto]
formato = 1
nome = "Exemplo"
cena = "cenas/fase.cena.toml"
pontos_por_metro = 16
```

```toml
# cenas/fase.cena.toml
[cena]
formato = 1
tipo = "2d"

[caixa]
corpo.tipo = "solto"
imagem.arquivo = "arte/caixa.png"
lugar.em = [200, 153]

[camera]
camera.segue = "heroi"

[chao]
corpo.um_lado = ["ponte"]
mapa.arquivo = "mapas/fase.mapa.toml"

[elevador]
corpo.medida = [48, 8]
corpo.tipo = "levado"
lugar.em = [440, 150]
script.arquivo = "scripts/elevador.lua"

[heroi]
corpo.tipo = "personagem"
imagem.apoio = [0.5, 1]
imagem.arquivo = "arte/heroi.png"
lugar.em = [40, 160]
personagem.pulo = 40
personagem.velocidade = 80
script.arquivo = "scripts/heroi.lua"

[moeda]
corpo.forma = "bola"
corpo.sensor = true
corpo.tipo = "parado"
imagem.arquivo = "arte/moeda.png"
lugar.em = [120, 148]
script.arquivo = "scripts/moeda.lua"
```

```toml
# mapas/fase.mapa.toml
[mapa]
formato = 1
folha.arquivo = "arte/azulejos.png"
folha.azulejo = [16, 16]
folha.colunas = 4
folha.beira = 0
folha.espaco = 0

[terreno.grama]
regra = "um"
primeiro = 0
solido = true

[terreno.ponte]
regra = "um"
primeiro = 1

[camada.chao]
ordem = 0
y7.x16 = [-1, -1, 1, 1, 1]
y8.x0 = [0]
y8.x16 = [-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 0]
y9.x0 = [0]
y9.x16 = [-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 0]
y10.x0 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]
y10.x16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]
```

```lua
-- scripts/heroi.lua
local eu

function comeco(quem) eu = quem end

function passo()
  andar(eu, acao("direita") - acao("esquerda"))
  if apertou("pular") then pular(eu) end
  if apertou("baixo") then descer(eu) end
end
```

```lua
-- scripts/moeda.lua
local eu

function comeco(quem) eu = quem end

function entrou(quem)
  if quem ~= "heroi" then return end
  mudar(quem, "conta.moedas", (ler(quem, "conta.moedas") or 0) + 1)
  apagar(eu)
end
```

```lua
-- scripts/elevador.lua
local eu, base
local tempo = 0

function comeco(quem) eu = quem; base = ler(eu, "lugar.em") end

function passo(segundos)
  tempo = tempo + segundos
  mover(eu, {base[1], base[2] - 30 + 30 * math.cos(tempo)})
end
```

## O corpo

Quem diz se a peça tem corpo é `corpo.tipo`:

| `corpo.tipo` | Como se mexe |
|---|---|
| `"parado"` | fica onde está: chão, parede, espinho, moeda |
| `"levado"` | vai aonde o script manda com `mover` e `girar`, nada o segura, e leva quem está em cima: elevador, porta |
| `"solto"` | tem peso: cai, bate e se empurra. A física escreve o lugar e o giro dele na peça |
| `"personagem"` | anda e pula quando o script manda. A física escreve o lugar |

Os outros campos podem faltar:

| Campo | Vale em | O que é |
|---|---|---|
| `corpo.forma` | todos, menos o personagem | `"caixa"`, que é a de quem não diz, `"bola"`, `"capsula"`, em pé, ou `"rampa"`, que sobe para a direita; com `imagem.espelhada`, para a esquerda |
| `corpo.medida` | todos | `[largura, altura]` em volta da forma, em pontos. Sem ela, é a da imagem |
| `corpo.sensor` | todos, menos o personagem | `true`: não segura ninguém, e avisa quem entra e quem sai |
| `corpo.um_lado` | todos, menos o personagem | `true`: segura só quem vem por cima |
| `corpo.atrito`, `corpo.quique` | todos, menos o personagem | de 0 a 1. Sem dizer, 0,5 e 0. Entre dois corpos vale o maior quique |
| `corpo.amortecimento` | o solto | quanto perde de velocidade e de giro por segundo. Com 1, sobram uns 37% depois de um segundo. É o que faz a bola parar |
| `corpo.grupo` | todos | o grupo dele, de 0 a 15. Sem dizer, 0 |
| `corpo.encontra` | todos | a lista dos grupos em que ele bate, como `[0, 2]`. Os dois precisam querer. Sem dizer, todos |
| `personagem.velocidade` | o personagem | pontos por segundo. Sem dizer, seis metros |
| `personagem.pulo` | o personagem | a altura do pulo, em pontos. Sem dizer, 2,2 metros |
| `personagem.pulos` | o personagem | quantos pulos antes de voltar ao chão: 2 é o pulo duplo |
| `personagem.inclinacao` | o personagem | a rampa mais íngreme que ele sobe, em graus. Sem dizer, 50 |

**As medidas** são em pontos, como o resto da cena, e `pontos_por_metro`, do projeto, diz quanto isso pesa. Uma caixa de um metro pesa 100 kg.

**O lugar.** A forma fica onde a imagem fica: com `imagem.apoio = [0.5, 1]`, o lugar da peça é o meio do pé, também quando a medida é outra. O tamanho
acompanha `lugar.escala` e os pais. A peça com pai pode ser solta ou personagem: a cena guarda o lugar a partir dele.

**Mudar no meio do jogo.** Qualquer campo muda com `mudar`, e o corpo é refeito com a velocidade que tinha. Peça criada ganha corpo no mesmo passo, e a
apagada, ou que perde o `corpo.tipo`, fica sem. `mover` leva o corpo junto: o solto segue com a velocidade dele, o personagem para, e o levado vai
até lá empurrando quem encontra. Mais longe que dois metros num passo só, o levado aparece lá, sem empurrar.

**O que não para o personagem.** Espelhar com `escalar`, para virar de lado, crescer, encolher, girar e estar num pai que anda: ele segue com a velocidade,
o pulo e o chão que tinha, e o passo do pai soma-se ao dele. Ele está sempre em pé: `girar` só vira a imagem. Só `mover` para outro lugar o para.

**O que não se guarda.** A velocidade, o pulo, o arranco e os encostos não são campos da peça. A cena gravada no meio do jogo abre com tudo parado: para
continuar de onde estava, guarde `velocidade(eu)` num campo seu e use `lancar` no `comeco`.

**O alcance** é de um milhão de pontos para cada lado. Além dele, a peça ou o mapa fica sem corpo, e quem cai sem fim perde o seu ao chegar lá, com
aviso. Apague antes quem caiu da fase.

**Campo errado** aparece na tela e no terminal, com a cena, a peça e o motivo, e o jogo segue: `cenas/fase.cena.toml: caixa, corpo.forma: é caixa, bola,
capsula ou rampa, e não quadrada`. Um número fora do limite vale como se faltasse, e uma forma ou um tipo que não há deixa a peça como caixa ou sem corpo.

## A gravidade

`fisica.gravidade`, em `projeto.toml`, é quanto a queda acelera, em pontos por segundo ao quadrado. Sem ela, é a da Terra: 157, com 16 pontos por metro.
Em `[cena]`, vale só naquela cena. As duas são lidas quando a cena abre.

**Num jogo visto de cima**, é `0`. Quem anda ali é uma peça solta, com `corpo.amortecimento` e `lancar`: o personagem é para quem vê de lado, mas também serve, com
`voar` a cada passo, como na casa de [exemplos/mapas](../exemplos/mapas/LEIA-ME.md).

## O mapa

Segura por todos os lados o que as [regras do mapa](mapa-para-o-jogo.md#no-jogador) fecham dos quatro: o terreno `solido` e o azulejo com `fecha` inteiro. O que
fecha em cima e deixa algum lado aberto é plataforma, como a de `corpo.um_lado`; os outros lados soltos não seguram, e camada com `paralaxe` diferente de 1 também não.

O mapa que dá a volta segura em todas as voltas: o chão, a parede, a plataforma e a rampa se repetem a até 4 metros de cada peça `solto` ou `personagem`, por mais
longe que ela vá, e um pouco além para a muito rápida. Num mapa com menos de 4 metros, repetem-se a até uma largura dele, e nunca a menos de 1 metro. `raio` e as outras perguntas só acham o chão repetido perto delas.

Mais três coisas se dizem na peça que tem o mapa, pelo nome do terreno:

| Campo | O que são os azulejos desse terreno |
|---|---|
| `corpo.um_lado = ["ponte"]` | plataforma em que se sobe por baixo, e da qual `descer` desce |
| `corpo.rampa = ["subida"]` | rampa de um canto ao outro do azulejo, que sobe para a direita |
| `corpo.rampa_esquerda = ["descida"]` | a que sobe para a esquerda |

`corpo.atrito`, `corpo.quique`, `corpo.grupo` e `corpo.encontra` também valem nessa peça, para o mapa inteiro. `solido(x, y)`, do script, só responde pelo
lugar fechado dos quatro lados: para a ponte e a rampa, use `raio`.

Cada azulejo de rampa é um corpo, e cabem cinco mil deles nos mapas de uma cena. Os que passam disso não seguram, com aviso.

## O que o script ganha

A primeira coisa é sempre a peça. Velocidade e lugar são em pontos.

| Função | Argumentos | O que faz, ou devolve |
|---|---|---|
| `andar` | `peca`, `lado` | o personagem anda neste passo: -1 é a esquerda, 1 a direita |
| `pular` | `peca`, (`segura`) | pula, se pode. Chame uma vez a cada pulo, com `apertou`. `pular(eu, false)` corta a subida |
| `descer` | `peca` | desce da plataforma de um lado só |
| `arrancar` | `peca`, `velocidade`, `segundos` | por esse tempo vai nessa velocidade, sem cair. Bater, pular ou descer o acaba |
| `voar` | `peca`, `velocidade` | neste passo o personagem vai nessa velocidade, sem peso: escada, água, voo. Chame a cada passo; no que não chamar, ele volta a cair |
| `no_chao` | `peca` | se o personagem pisa em algo |
| `na_parede` | `peca` | -1 se empurra uma parede à esquerda, 1 à direita, 0 nenhuma |
| `pisa` | `peca` | a peça em que o personagem pisa, ou `nil` |
| `velocidade` | `peca` | `{x, y}` |
| `lancar` | `peca`, `velocidade` | dá essa velocidade ao solto ou ao personagem: mola, tiro, pulo na parede |
| `empurrar` | `peca`, `impulso` | dá uma pancada no solto, em quilos vezes pontos por segundo: o pesado sai mais devagar |
| `encostadas` | `peca` | a lista de quem encosta nela, e dos sensores em que ela está; de um sensor, quem está nele |
| `raio` | `de`, `por` | a primeira peça com corpo de `de` até `de + por`, ou `nil`. Não vê sensor, nem o corpo em que começa |
| `raio_ate` | `de`, `por` | onde esse raio bate: `{x, y, distância}`, ou `nil` |

`andar` e `descer` valem só naquele passo. Dar e tirar corpo se faz com `mudar(peca, "corpo.tipo", "solto")` e `tirar(peca, "corpo.tipo")`.

O script da peça atende a mais quatro eventos:

| Evento | Quando |
|---|---|
| `encostou(outra)`, `largou(outra)` | uma peça com corpo encostou nesta, ou a largou. Cada uma das duas é avisada |
| `entrou(quem)`, `saiu(quem)` | só no script do sensor: quem entrou nele, e quem saiu |

O mapa é uma peça como as outras: andar de um azulejo ao outro não avisa. O personagem avisa de tudo em que encosta, também do que é parado e de outro
personagem. Entre dois parados ou levados não há aviso. Um sensor parado não vê o que é parado.

**Quem nasce no meio do jogo** também ouve. O golpe de espada, um sensor que o script cria com o inimigo já dentro, recebe `entrou` no mesmo passo, depois do
`comeco`. Um script posto no lugar de outro ouve de novo o que já encosta, no mesmo passo ou no seguinte. Todo `largou` e todo `saiu` vem depois do `encostou` ou do `entrou` dele.

**A outra pode já não existir.** O aviso traz só o número dela. `largou` e `saiu` chegam também quando ela foi apagada, e em `encostou` e `entrou` o script
dela pode tê-la apagado antes. Ler, mudar ou mover uma peça que não há para o script. Confira antes, pelo que ela sempre tem:

```lua
-- scripts/espinho.lua
function entrou(quem)
  if not pcall(ler, quem, "lugar.em") then return end      -- já foi apagada
  mudar(quem, "conta.vida", (ler(quem, "conta.vida") or 3) - 1)
end
```

Quatro habilidades comuns:

```lua
if apertou("pular") and na_parede(eu) ~= 0 and not no_chao(eu) then lancar(eu, {-na_parede(eu) * 90, -130}) end   -- pulo na parede
if apertou("agir") then arrancar(eu, {olhando * 200, 0}, 0.2) end                                                -- arranco
mudar(eu, "personagem.pulos", 2)                                                                                -- ganhou o pulo duplo
for _, outra in ipairs(encostadas(eu)) do                                                                        -- escada: um sensor com esse número
  if outra == "escada" then voar(eu, {0, (acao("baixo") - acao("cima")) * 50}) end
end
```

O lugar do dedo e do mouse, para mirar e arrastar, quem diz é `dedo` e `cursor`, [do projeto](projeto.md#o-que-o-script-ganha).

## A mesma entrada, o mesmo fim

A mesma cena, com a mesma entrada, dá a mesma partida até a última casa: um teste joga 25 segundos duas vezes, com mapa, elevador, quarenta corpos soltos e
o personagem, e compara as cenas inteiras. A ligação é compilada sem conta aproximada, como a física. De um sistema para outro, a última casa ainda pode
mudar onde entram o seno e o cosseno dele, ou a conta dos pais: no seu script, na peça com pai e na girada com apoio fora do meio.

## Quanto custa

Medido em 01/01/2027, num Ryzen 7 5700G, com outros programas abertos, com `atelie_game_physics_test --medir`:

| O quê | Por passo |
|---|---|
| mil peças paradas na cena, sem corpo, e um personagem | 0,02 ms |
| mil peças soltas, caindo e se empilhando | de 2,3 a 2,4 ms na média, de 4 a 5 ms no pior |
| o mesmo, com um script que muda a cena a cada passo | de 2,8 a 3 ms na média, de 4 a 6 ms no pior |

Quase todo esse tempo é escrever o lugar das que se mexem na cena. A que dorme, parada, não custa isso. O passo inteiro tem 16 ms: fique nas centenas.

## O que não faz

- **Juntas,** como corda, dobradiça e mola.
- **Personagem visto de cima, que se abaixa ou que pesa** no que está embaixo dele.
- **Peso e empurrão por peça.** O peso sai do tamanho, e a força do personagem é sempre a mesma: ele empurra caixa de até um metro.
- **Solto que não tomba.** Uma caixa empurrada de uma beira gira ao cair.
- **Tamanho que muda com o quadro.** Numa folha de quadros, a forma é a do primeiro quadro da primeira animação.
