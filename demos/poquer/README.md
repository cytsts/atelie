# Pôquer

Texas hold'em sem limite, de dois a dez lugares, com fichas que não valem nada: não há dinheiro, compra, anúncio nem prêmio.

**Por enquanto só existem as regras e o adversário.** Ainda não há tela, som, menu nem partida salva; por isso a demo ainda não se joga com o
dedo ou o mouse, e sim pelas funções abaixo.

## Como se joga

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

## As regras, para quem programa

São quatro arquivos em [Lua](../../docs/scripts.md), em `regras/`. Não conhecem tela, som, toque, arquivo nem hora.

| Arquivo | O que oferece |
|---|---|
| `hands.lua` | `score(cartas)`, o valor de cinco a sete cartas, maior ganha; `best(cartas)`, as cinco escolhidas; `category(valor)`, de 1 a 10 |
| `table.lua` | `new`, `start`, `moves`, `act`, `view`, `pots`, `sum` e `winner` |
| `machine.lua` | `decide(visão, nível, semente, contas)`, a jogada; `chance(visão, contas, semente)`, a parte do pote que se espera ganhar. |
| `draw.lua` | `draw(semente, n)`, um inteiro de 1 a `n` e a semente seguinte |

`table.lua` recebe as mãos e o sorteio de quem o carrega, e `machine.lua` também. `decide` e `chance` devolvem, por último, a semente seguinte.

```lua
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

## Testes

```
ferramentas/pesado.py demos/poquer/testes/rodar.sh rapido   # as regras, uma a uma, e a mão escondida
ferramentas/pesado.py demos/poquer/testes/rodar.sh longo    # as 2.598.960 mãos, mil partidas e os níveis da máquina
```

Na primeira vez, o `rodar.sh` compila em `out/` o Lua que mora no projeto. Os dois ainda não entram no validador: rode à mão.

Medido em 1/1/2027, num PC de 16 threads, usando uma:

| O quê | Resultado |
|---|---|
| teste rápido, com 20 conferências | 4 s |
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
- **Vários arquivos.** No motor não há `require`, e um script abre um arquivo só. Aqui cada arquivo devolve uma tabela e recebe as outras de que
  precisa por `...`; quem junta é quem carrega. É o requisito S4 da [Seriema](../../docs/seriema.md).
- **Tipo conferido antes de rodar** (S9). Ficha quebrada, como 20,5, só é percebida na hora, por uma conferência escrita à mão.
- **Valor com nomes fixos** (S2). Jogada e rodada são textos: `"fold"` escrito errado só aparece quando roda.
- **Tabela que não se pode mudar.** Para entregar a visão sem risco, foi preciso copiar tudo.
- **Gravar uma tabela.** O teste traz o próprio jeito de escrever e ler; a partida guardada do motor é de campos soltos, não de listas
  dentro de listas.

**Ficou feio**

- Lista que começa em 1 e carta que começa em 0: a conta das mãos tem `+ 1` por todo lado.
- O teto de um milhão de instruções por chamada limita quantos sorteios a máquina faz de uma vez.

## Créditos

Regras e código feitos do zero, com licença MIT. Não há arte, letra nem som ainda.
