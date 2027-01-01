# Pôquer

Texas hold'em sem limite, de dois a seis à mesa, do menu ao fim: uma pessoa contra a máquina, ou várias no mesmo aparelho.

**As fichas não valem nada.** Não há dinheiro, compra, anúncio nem prêmio, e a tela do começo também o diz.

![Uma mão de pôquer, na hora de escolher o aumento](../../docs/imagens/poquer.jpg)

## Como jogar

```
build/jogador/jogador demos/poquer
```

| Para | Toque ou mouse | Teclado | Controle |
|---|---|---|---|
| sair, passar, pagar e aumentar | nos botões embaixo da mão | setas, e **espaço** ou **Enter** | direcional, e **A** |
| escolher o aumento | **Mínimo**, **½ pote**, **Pote** ou **Tudo**; **-** e **+** andam de cega em cega | os mesmos, com as setas | os mesmos |
| desistir do aumento | em **Voltar** | **Backspace** | **B** |
| apressar o que está andando | em qualquer lugar | **espaço** | **A** |
| pausar | no botão | **Esc** | **Start** |

- Você fica embaixo, e a vez anda no sentido do relógio. A placa amarela diz de quem é, e o disco com o **D**, quem dá as cartas.
- No meio, as cartas da mesa e o pote. Quando alguém aposta tudo e o pote se divide, as partes aparecem embaixo dele.
- À direita da sua mão está o que ela vale agora, em palavras.
- O foco começa em **Passar** ou **Pagar**: uma tecla a mais não tira ninguém da mão. **Sair** só aparece quando há o que pagar.
- No fim da mão, quem ganhou, quanto e com quê. As cinco cartas que ganharam ficam acesas.
- **Mais de uma pessoa** joga em seguida no mesmo aparelho. Entre a vez de uma e a de outra, as cartas se viram para baixo, e uma tela pede para passá-lo.
  Quem o recebe vê o que os outros disseram desde a sua última vez. Se pedirem mais pessoas do que a mesa tem de lugares, jogam as que cabem, e um aviso o diz.
- A partida acaba quando alguém fica com tudo, ou quando nenhuma pessoa tem mais fichas. É guardada a cada jogada: volte em **Continuar**.

Em **Tamanho da partida** se escolhe com quantas fichas cada um começa: 400, 1000 ou 2000. As cegas são sempre 10 e 20.

## As regras

Ganha quem ficar com todas as fichas. Em cada mão:

1. **O botão anda** um lugar para a esquerda. O primeiro depois dele põe a cega pequena, e o seguinte, a cega grande. De dois, quem tem o botão
   põe a pequena e fala primeiro antes da mesa.
2. **Cada um recebe duas cartas**, que só ele vê.
3. **São quatro rodadas de aposta:** antes da mesa; no flop, com três cartas abertas; na virada, com a quarta; e no rio, com a quinta.
4. **Quem ficou mostra as cartas.** Vale a melhor mão de cinco entre as duas dele e as cinco da mesa. Se só um ficou, ele leva sem mostrar.

| Na sua vez | O que acontece |
|---|---|
| desistir | sai da mão e deixa no pote o que já pôs |
| passar | não põe nada; só quando não há aposta a pagar |
| pagar | cobre a aposta, ou põe o que tem, se não chega |
| aumentar | de, no mínimo, o mesmo tanto do último aumento; o primeiro é de uma cega grande |
| apostar tudo | vale sempre para pagar; para aumentar, quando o aumento é permitido |

As mãos, da maior para a menor: sequência real, sequência do mesmo naipe, quadra, trinca com par, mesmo naipe, sequência, trinca, dois pares, um
par e carta alta. Empate se decide pelas cartas mais altas; nenhum naipe vale mais que outro. O ás também começa a sequência 2, 3, 4, 5.

### Os casos difíceis

- **Potes laterais.** Quem apostou tudo só disputa o que cobriu. O que passou disso vai para outro pote, entre os outros.
- **Aposta que ninguém cobriu** volta para quem a fez.
- **Ficha que sobra na divisão** vai, uma a uma, aos vencedores a partir da esquerda do botão.
- **Apostar tudo por menos que um aumento inteiro** não deixa quem já falou aumentar de novo, a não ser que a soma de vários chegue a um inteiro.
- **Botão.** Pula quem ficou sem fichas. Quando sobram dois, ele se acerta para ninguém pagar a cega grande duas vezes seguidas.
- **Cegas fixas** do começo ao fim. Não se queima carta antes de abrir a mesa: com baralho embaralhado por sorteio, não muda nada.

## A tela

| Arquivo | O que faz |
|---|---|
| [scripts/jogo.lua](scripts/jogo.lua) | põe a mesa, escuta a pessoa, chama a máquina, guarda e diz quem levou cada pote |
| [scripts/cartas.lua](scripts/cartas.lua) | cartas que andam e viram, textos na cena, botões e balões; igual no [truco](../truco/README.md) |
| [arte/baralho.py](arte/baralho.py), [arte/pintar.py](arte/pintar.py) | o baralho, as letras e a mesa, pintados por programa; o primeiro é igual no truco |
| `telas/`, `idiomas/` | as escolhas do começo, a passagem do aparelho e os textos |
| `comum/` | o menu, a pausa, a mesa e o pincel, iguais em todas as demos |

Cada carta aparece pelo que `view` diz que quem está olhando vê, e à máquina vai só a visão dela e a semente dela. As regras aceitam até dez lugares; a tela mostra
seis, que é o que cabe com letra grande numa janela de 480 pontos de largura.

## As regras, para quem programa

São quatro arquivos em [Lua](../../docs/scripts.md), em `regras/`. Não conhecem tela, som, toque, arquivo nem hora.

| Arquivo | O que oferece |
|---|---|
| `hands.lua` | `score(cartas)`, o valor de cinco a sete cartas, maior ganha; `best(cartas)`, as cinco escolhidas; `category(valor)`, de 1 a 10 |
| `table.lua` | `new`, `start`, `moves`, `act`, `view`, `pots`, `sum` e `winner` |
| `machine.lua` | `decide(visão, nível, semente, contas)`, a jogada; `chance(visão, contas, semente)`, a parte do pote que se espera ganhar. |
| `draw.lua` | `draw(semente, n)`, um inteiro de 1 a `n` e a semente seguinte |

`table.lua` e `machine.lua` incluem as mãos e o sorteio. `decide` e `chance` devolvem, por último, a semente seguinte.

```lua
local game, bot = incluir("regras/table.lua"), incluir("regras/machine.lua")
local t = game.new{players = 3, chips = 1000, small = 10, big = 20,
  seed = seed, machine_seed = machine_seed}                 -- dois inteiros sorteados fora, um de cada vez
while not game.winner(t) do
  game.start(t)
  while t.turn > 0 do
    local move, amount
    move, amount, t.machine_seed = bot.decide(game.view(t, t.turn), 2, t.machine_seed)
    assert(game.act(t, move, amount))                       -- "fold", "check", "call", "raise" ou "all_in"
  end
end
```

- **A mesa é uma tabela só de dados, com os sorteios dentro.** Grava-se em qualquer ponto, fecha-se o jogo, e a partida aberta do zero segue
  igual até o fim: as mesmas cartas e as mesmas jogadas da máquina.
- **São dois sorteios, e cada um é um inteiro na mesa.** `seed` embaralha as cartas, e `machine_seed` é o da máquina. Por isso as cartas não mudam
  com o nível nem com o que ela pensa.
- **As duas primeiras sementes vêm de fora, e uma não sai da outra.** Nenhuma das duas está em `view`. A máquina recebe só a dela, e dela não se
  chega ao baralho.
- **Use números grandes e difíceis de adivinhar.** Com as mesmas sementes e as mesmas jogadas, a partida é a mesma: quem conhece a das cartas
  conhece o baralho.
- **Elas têm 52 bits**, porque o Ateliê grava número como `double`: uma de 64 perderia o fim ao gravar, e a partida tomaria outro rumo.
- **Jogada que não vale é recusada**, com o motivo, e a mesa fica como estava.

## A máquina

Ela recebe só `view`: as cartas dela, a mesa e as fichas de todos. Sorteia muitas vezes as cartas que não vê e conta quantas ganharia. Pensa por
número de contas, não por tempo: uma conta é a mão de um rival num sorteio.

| Nível | Contas | Como joga |
|---|---|---|
| 1 | 30 | paga quase tudo, sem olhar o preço, e quase nunca aumenta |
| 2 | 120 | compara a chance com o preço, e aumenta com mão boa |
| 3 | 300 | também desconfia de quem apostou alto, varia o tamanho da aposta e às vezes blefa |

## Testar

```
python3 ferramentas/conferir.py demo demos/poquer # tudo: também o percurso do menu ao fim, nos dois idiomas, e o pacote exportado
build/nucleo/testar demos/poquer                  # as regras, uma a uma, a mão escondida e a tela, em 15 segundos
build/nucleo/testar demos/poquer --longos         # as 2.598.960 mãos, mil partidas e os níveis da máquina, em um minuto
```

Rodam [no mesmo script do jogo](../../docs/testar-o-jogo.md), com os tetos dele, sem placa de vídeo nem janela. O `ctest` roda os
primeiros; os demorados são à mão, depois de mexer aqui.

`testes/tela.lua` joga com `scripts/jogo.lua`, num motor de mentira, de dois a seis à mesa, com uma, duas e todas as pessoas. A cada passo olha as cartas: nenhuma está
aberta para quem não pode vê-la, a máquina recebeu a visão dela e nada mais, e as fichas somam o mesmo. Enquanto o aparelho passa de mão, a tela é a mesma que seria com
outras cartas em todas as mãos. Também fecha e abre a partida em passos sorteados, e ela chega ao fim, mesmo quando são as cegas que a acabam.

Medido em 1/1/2027, num PC de 16 threads, usando uma:

| O quê | Resultado |
|---|---|
| teste das regras, com 20 conferências | 4 s |
| teste longo | 42 s |
| mãos de cinco cartas | as dez quantias de [demos.md](../../docs/demos.md#como-se-confere), e 7.462 valores diferentes |
| mil partidas até o fim, com jogadas ao acaso | 6.924 mãos, e as fichas somam o mesmo depois de cada jogada |
| nível 2 contra o 1, em cem partidas | 99 pontos |
| nível 3 contra o 2, em cem partidas | 76 pontos |
| a vez mais cara do nível 3, de dois a dez lugares, com ver, decidir e jogar numa chamada só | 707 mil instruções, de um teto de um milhão |

## O que a linguagem precisou

**Foi fácil em Lua**

- Inteiro de 64 bits com operação de bits: a sequência se acha com cinco deslocamentos, e o valor da mão cabe num número só.
- Tabela para tudo: a mesa inteira se copia, se grava e se compara sem declarar nada.
- Inteiro de 64 bits que dá a volta sem erro: o sorteio é igual em toda máquina, e o estado dele é um número só.
- Devolver vários valores: a jogada, a quantia e a semente seguinte, ou nada e o motivo.

**Faltou**

- **Sorteio que se possa guardar.** O `math.random` esconde o estado, e a partida aberta de novo sairia outra. Aqui o sorteio é do jogo.
- **Tipo conferido antes de rodar** (S9). Ficha quebrada, como 20,5, só é percebida na hora, por uma conferência escrita à mão.
- **Valor com nomes fixos** (S2). Jogada e rodada são textos: `"fold"` escrito errado só aparece quando roda.
- **Tabela que não se pode mudar.** Para entregar a visão sem risco, foi preciso copiar tudo.
- **Esperar.** "Recolha as fichas, abra as cartas e siga" vira três funções, uma dentro da outra.

Do motor, faltou escrever na cena: só as telas têm letras, e elas não ficam ao lado de uma carta. As desta demo são desenhadas por ela.

**Ficou feio**

- Lista que começa em 1 e carta que começa em 0: a conta das mãos tem `+ 1` por todo lado.
- O teto de um milhão de instruções por chamada limita quantos sorteios a máquina faz de uma vez.
- A mesa passa de uma rodada à outra dentro de `act`. Para mostrar a ficha antes de ela ir ao pote, a tela guarda à parte o que já mostrou.

## Exportar

```
python3 ferramentas/exportar.py build/jogador/jogador demos/poquer
```

Sai um pacote que abre em outra máquina, sem instalar nada: [como exportar](../../docs/exportar.md). Antes de publicar numa loja, veja os [limites](../../docs/demos.md#limites).

## Créditos

Regras e código feitos do zero, com licença MIT. A arte e as letras saem de [arte/pintar.py](arte/pintar.py), e os sons são os do Ateliê, todos em CC0. Cada arquivo tem a
sua ficha em [fichas.toml](fichas.toml).
