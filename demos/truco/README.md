# Truco

Truco em dupla, com pedido, aumento, mão de onze e blefe, do menu ao fim: uma pessoa com a máquina nos outros lugares, ou duas no mesmo aparelho. O paulista
e o mineiro saem do mesmo código: muda só um arquivo de dados, e se escolhe ao começar.

Sem dinheiro, sem compra, sem anúncio e sem prêmio.

![Uma mão de truco, com a virada e as manilhas à direita](../../docs/imagens/truco.jpg)

## Como jogar

```
build/jogador/jogador demos/truco
```

| Para | Toque ou mouse | Teclado | Controle |
|---|---|---|---|
| jogar uma carta, ou apertar um botão da mesa | nele | setas, e **espaço** ou **Enter** | direcional, e **A** |
| pedir, aceitar, correr e aumentar | nos botões em cima da mão | **seta para cima** chega a eles | o mesmo |
| apressar o que está andando | em qualquer lugar | **espaço** | **A** |
| pausar | no botão | **Esc** | **Start** |

- Você fica embaixo. Zefa, em cima, é a sua dupla; Tonho, à direita, e Nico, à esquerda, são a outra. A placa amarela diz de quem é a vez.
- No alto, à direita, está a carta virada, e sob ela as quatro manilhas, da mais forte à mais fraca. Toda manilha que você vê ganha uma estrela.
- No alto, à esquerda, um disco por vaza, da cor de quem a fez, e quanto a mão vale.
- **Duas pessoas** jogam em dupla ou uma contra a outra. Entre a vez de uma e a da outra, as cartas se viram para baixo, e uma tela pede para passar o aparelho.
- A partida é guardada a cada jogada: saia quando quiser, e volte em **Continuar**. Não há desfazer: a carta jogada já foi vista.

## As regras

- Quatro jogadores, em duas duplas: 1 e 3 contra 2 e 4. Baralho de 40 cartas, sem 8, 9 e 10. Três cartas para cada um.
- A mão tem até três vazas. Em cada uma, cada jogador joga uma carta, e a maior ganha. A dupla que faz duas vazas ganha a mão.
- Da mais forte à mais fraca: as quatro manilhas, 3, 2, ás, rei, valete, dama, 7, 6, 5 e 4. Entre as manilhas, paus ganha de copas, copas de
  espadas, e espadas de ouros. Nas outras cartas o naipe não conta.
- **Empate de vaza.** Empatou a primeira, decide a segunda; empatou também, a terceira. Empatou a segunda ou a terceira, vale quem fez a
  primeira. Cartas iguais de dois parceiros não empatam: a vaza é da dupla.
- **Pedido.** Na sua vez, antes de jogar, dá para pedir truco. O adversário seguinte aceita, corre ou aumenta. Aumentar é aceitar e pedir mais, e
  quem responde é quem pediu antes. Quem pediu por último não pede de novo: a vez de pedir é da outra dupla.
- **Correr** dá a quem pediu o que a mão já valia antes do pedido.
- Ganha quem chega a 12.

| | Paulista | Mineiro |
|---|---|---|
| Manilhas | as quatro cartas do valor seguinte ao da virada; depois do 3 vem o 4 | sempre 4 de paus, 7 de copas, ás de espadas e 7 de ouros |
| A mão vale | 1, e com os pedidos 3, 6, 9 e 12 | 2, e com os pedidos 4, 8, 10 e 12 |
| Três vazas empatadas | ganha a dupla de quem abriu a mão | ninguém marca |
| Depois de uma vaza empatada | abre quem abriu a vaza | abre quem jogou primeiro a carta do empate |
| Uma dupla quase lá | mão de onze: vê as cartas do parceiro; jogar vale 3, correr dá 1 | mão de dez: jogar vale 4, correr dá 2 |
| As duas quase lá | mão de ferro: ninguém vê as cartas, nem as suas | a mesma coisa |

Na mão de onze, de dez e de ferro ninguém pede truco: o pedido é recusado, em vez de dar a mão ao adversário. Jogar carta encoberta, passar ou queimar
cartas do mão, que é quem joga primeiro, sinais entre parceiros e a queda de 24 pontos ficaram de fora.

### De onde vêm as regras

Da [Wikipédia](https://pt.wikipedia.org/wiki/Truco) e do [Pagat](https://www.pagat.com/put/truco_br.html), lidos em 01/01/2027. Os dois não
concordam em tudo, e cada mesa tem a sua regra. Onde divergem, o projeto escolheu assim:

- os valores do mineiro são os da Wikipédia. O Pagat dá a ele os mesmos do paulista, com mão de onze, e conta que há quem jogue em 2, 4, 6, 8 e
  12, com mão de dez;
- **o pedido vale a mão inteira nas duas variantes.** No Pagat isso é só do paulista: no mineiro o truco é pela vaza em curso, e quem a ganha leva a
  mão;
- aumentar vale mesmo quando só aceitar já daria a vitória. O Pagat proíbe isso no mineiro;
- a mão de ferro é às cegas nas duas. O Pagat conta que há quem a jogue, no mineiro, vendo as próprias cartas;
- quem abre depois do empate, a ordem das manilhas e as quatro do mineiro são do Pagat;
- quem responde ao pedido é quem jogaria em seguida, que é o costume segundo o Pagat. Lá, qualquer um da dupla pode responder; aqui, só ele.

Mudou a sua regra? Copie `regras/mineiro.lua`, troque os valores e passe a tabela nova às funções. O código não conhece nenhuma variante pelo nome.
Não apague `iron` sem querer: sem ele não há mão de ferro, e com as duas duplas quase lá a mão é comum, com as cartas à vista e com pedido.

## A tela

| Arquivo | O que faz |
|---|---|
| [scripts/jogo.lua](scripts/jogo.lua) | põe a partida na mesa, escuta a pessoa, chama a máquina, guarda e diz como cada mão acabou |
| [scripts/cartas.lua](scripts/cartas.lua) | cartas que andam e viram, textos na cena, botões e balões; igual no [pôquer](../poquer/README.md) |
| [arte/baralho.py](arte/baralho.py), [arte/pintar.py](arte/pintar.py) | o baralho, as letras e a mesa, pintados por programa; o primeiro é igual no pôquer |
| `telas/`, `idiomas/` | as escolhas do começo, a passagem do aparelho e os textos |
| `comum/` | o menu, a pausa, a mesa e o pincel, iguais em todas as demos |

**Ninguém vê o que não pode, nem a tela.** Nenhuma carta aparece direto da partida: ela se abre pelo que `rules.view` diz que quem está olhando vê, e à máquina vai só a
visão dela e a semente dela. Uma carta que ninguém viu é o verso, e a folha só troca de pedaço quando ela se abre.

## As regras em Lua

| Arquivo | O que tem |
|---|---|
| `regras/rules.lua` | a partida: dar as cartas, o que se pode fazer, fazer, e o que cada um vê |
| `regras/paulista.lua`, `regras/mineiro.lua` | os dados de cada variante |
| `regras/machine.lua` | o adversário, em três níveis: `easy`, `normal` e `hard` |

```lua
local rules = incluir("regras/rules.lua")
local machine = incluir("regras/machine.lua")(rules)
local variant = incluir("regras/paulista.lua")

local state = rules.new_game(variant, seed, machine_seed)    -- dois inteiros sorteados fora das regras
while state.stage ~= "over" do
  if state.stage == "scored" then
    rules.next_hand(variant, state)
  else
    local view = rules.view(variant, state, state.turn)      -- só o que esse jogador vê
    local action, after = machine.choose(view, variant, "normal", state.machine_seed)
    state.machine_seed = after                               -- guarde a semente seguinte da máquina, e depois jogue
    rules.apply(variant, state, action)
  end
end
```

`state` é uma tabela só de dados. `rules.actions` diz o que quem está na vez pode fazer, e `rules.apply` recusa o resto, com o motivo.

**As sementes.** Todo sorteio sai de `rules.draw(seed, n)`, que devolve um inteiro de 1 a `n` e a semente seguinte, só com contas de inteiros. Há
duas, e as duas ficam na partida: `state.seed` dá as cartas, e `state.machine_seed` é da máquina. Por isso a partida gravada no meio e aberta
depois segue igual até o fim, desde que se guarde a semente que `choose` devolve.

- As duas primeiras vêm de quem cria a partida, que as sorteia uma de cada vez. Uma não pode sair da outra: quem sabe a das cartas sabe a mão de
  todos. `rules.new_game` recusa duas iguais, mas não tem como ver uma conta entre elas.
- Nenhuma vai na visão, e a máquina nunca recebe a das cartas.
- Elas têm 52 bits, porque o Ateliê grava número como `double`: uma de 64 perderia o fim ao gravar, e a partida tomaria outro rumo.

## A máquina

Ela recebe só a visão do jogador dela. Sorteia muitas vezes as cartas que não vê, joga cada mão até o fim e conta quantas ganha. Com essa
chance decide pedir, aceitar ou correr. O nível difícil também escolhe a carta assim; o normal joga uma carta qualquer
metade das vezes, e o fácil, sempre.
Com mão fraca, às vezes pede truco mesmo assim: é o blefe.

Medido com as contas de [docs/demos.md](../../docs/demos.md), em mil partidas cada, trocando de lado:

| | Paulista | Mineiro |
|---|---|---|
| normal contra fácil | 65,1 pontos em cem | 61,5 |
| difícil contra normal | 66,6 | 62,4 |
| blefe do fácil | 9,4% dos pedidos | 9,4% |
| blefe do normal | 14,1% | 13,9% |
| blefe do difícil | 12,2% | 11,8% |

- O piso é 60 pontos em cem, e o blefe fica entre 5% e 30%. A tabela olhou todos os pedidos das mil partidas, com `EVERY = 1`, em nove
  minutos. De costume o teste olha um em cada oito, e a conta muda até um ponto.
- "Ganhar a mão", nessa conta, é jogar as cartas sorteadas até o fim do jeito simples da própria máquina, sem ninguém correr.
- Gravada no meio, aberta e jogada até o fim, a partida acabou igual à de quem não parou nas 264 vezes, nos três níveis.
- Trocando só as cartas que ela não vê, e a semente delas, a decisão foi a mesma nas 4.884 vezes comparadas, incluindo resposta a
  pedido, mão de onze e mão de ferro.
- A vez mais cara medida, com a visão, a decisão e a jogada, gastou 167 mil instruções. O teto do script é um milhão, e o teste para em 800 mil.
- Ela não lembra como cada adversário joga, não combina nada com o parceiro e não desconfia mais de quem pediu.

## Testar

```
python3 ferramentas/conferir.py demo demos/truco  # tudo: também o percurso do menu ao fim, nos dois idiomas, e o pacote exportado
build/nucleo/testar demos/truco                   # as regras, a mão escondida, gravar e abrir, e a tela, em meio minuto
build/nucleo/testar demos/truco --longos          # os níveis e os blefes, em mil partidas cada: três testes de um a dois minutos
build/nucleo/testar demos/truco --longos --so mineiro   # um só, pelo nome
```

Rodam [no mesmo script do jogo](../../docs/testar-o-jogo.md), com os tetos dele, sem placa de vídeo nem janela. O `ctest` roda os
primeiros; os demorados são à mão, depois de mexer aqui.

`testes/tela.lua` joga partidas inteiras com `scripts/jogo.lua`, num motor de mentira, nas duas variantes e com uma e duas pessoas. A cada passo olha as cartas da mesa:
nenhuma está aberta para quem não pode vê-la, e a máquina recebeu a visão dela e nada mais. Enquanto o aparelho passa de mão, a tela é a mesma que seria com outras cartas
em todas as mãos. Também fecha e abre a partida em passos sorteados, e ela chega ao fim.

## Exportar

```
python3 ferramentas/exportar.py build/jogador/jogador demos/truco
```

Sai um pacote que abre em outra máquina, sem instalar nada: [como exportar](../../docs/exportar.md).

## O que a linguagem precisou

**Foi fácil**

- A variante é um arquivo que devolve uma tabela, e a partida é outra tabela: copiar, comparar e guardar saem em poucas linhas.
- Conta de inteiros com os bits à mão: o sorteio cabe em cinco linhas, e a partida se repete.

**Faltou**

- **Um sorteio com a semente à vista.** O `math.random` a esconde, e a partida gravada precisa dela.
- **Jogada com dados, e a conta de todas as opções.** Uma jogada é `{kind = "play", card = "4P"}`. Errar o nome do campo não dá erro: dá `nil`, e
  a recusa não aponta o campo errado. O mesmo vale para `state.stage`.
- **Tabela que não muda.** Nada impede a máquina de mexer na visão. O que protege a partida é a cópia.
- **Comparar e copiar tabela.** `==` compara só o endereço. Os dois foram escritos à mão.
- **Dizer que um valor é segredo.** A tela tem a partida inteira na mão; só um teste garante que ela passe pela visão.
- **Esperar.** "Mostre a vaza por um segundo, recolha e siga" vira três funções, uma dentro da outra.

**Ficou feio**

- Lista que começa em 1 com jogador que dá a volta: `player % 4 + 1`, `(player - 1) % 2 + 1`.
- Campo que não existe e campo vazio são a mesma coisa, e `nil` no meio de uma lista a corta.
- A função que pensa ao lado e a que ouve um aviso têm de ser globais, e se chamam pelo nome, entre aspas.

Do motor, faltou **escrever na cena**: só as telas têm letras, e elas não ficam ao lado de uma carta. Por isso esta demo desenha as suas.

## Créditos

Código do Ateliê, com licença MIT. A arte e as letras saem de [arte/pintar.py](arte/pintar.py), e os sons são os do Ateliê, todos em CC0. Cada arquivo tem a sua ficha em
[fichas.toml](fichas.toml).
