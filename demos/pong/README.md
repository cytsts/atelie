# Pong

Duas raquetes, uma bola e duas tabelas. É uma das [onze demos](../../docs/demos.md), e prova o tempo real: dois jogando no mesmo passo, e a mesma
gravação que dá o mesmo jogo.

**Por enquanto só as regras, a máquina que joga e a gravação.** Ainda não há tela, toque, som nem menu: não dá para jogar com a mão.

## As regras

- A bola parte do meio. Quem a deixa passar dá um ponto ao outro. Ganha quem chega primeiro a 7 pontos, ou aos que se pedir, de 1 a 99.
- Em cima e embaixo há tabelas, que devolvem a bola.
- **O lugar da batida escolhe o ângulo:** do meio da raquete a bola sai quase reta; da beira, a 45 graus, para o lado dessa beira.
- **A bola acelera a cada raquete,** até o dobro. No ponto seguinte volta ao começo.

O que nós decidimos:

- Entre um ponto e outro há um segundo de espera. O saque sai sozinho, para quem fez o ponto; o primeiro, para um lado sorteado.
- O que cresce é o avanço de uma raquete à outra. A bola inclinada anda o mesmo de lado e mais no total: a 45 graus, 1,4 vez.
- Nunca fica quase em pé, porque não passa de 45 graus, nem bem reta: o menor ângulo é de 3 graus. Assim toda bola chega ao outro lado, em 2
  segundos no máximo.
- Só a frente da raquete pega. Bola que já passou dela é ponto, mesmo que a raquete ainda a alcance por cima.
- Não é preciso abrir dois pontos de vantagem.

## Como jogar

Cada lado manda com o dedo, com a tecla ou com os dois:

- **Dedo:** a raquete vai até a altura dele. Não salta: anda na mesma velocidade da tecla, 240 pontos por segundo, e cruza a quadra em 0,6 segundo.
- **Tecla ou alavanca:** sobe e desce. A alavanca pela metade anda metade.
- Com os dois ao mesmo tempo vale a tecla; ao soltá-la, a raquete volta a seguir o dedo.

### Contra a máquina

Ela olha a bola de tempos em tempos e só age sobre o que viu no olhar anterior. A raquete dela é igual à sua, e ela não recebe a semente nem o que
você está mandando. A mira erra, com um erro sorteado a cada bola que vem, e maior quanto mais depressa ela vem.

| Nível | Atraso | Erro da mira no saque | Como joga |
|---|---|---|---|
| fácil | 0,4 a 0,8 s | até 20 pontos | vai para a altura em que viu a bola |
| médio | 0,27 a 0,53 s | até 33 pontos | faz a conta de onde ela chega, mas esquece da tabela |
| difícil | 0,17 a 0,33 s | até 15 pontos | faz a conta, com a tabela |

A raquete pega até 18,5 pontos do meio dela. Na bola mais rápida o erro dobra: é assim que até o difícil perde um ponto comprido.

Cem partidas de 7 pontos em cada linha, trocando de lado, com sementes fixas:

| Quem | Contra | Vitórias | Pontos | Duração média |
|---|---|---|---|---|
| quem joga simples | fácil | 96 | 696 a 377 | 32 s |
| quem joga simples | médio | 22 | 454 a 654 | 48 s |
| quem joga simples | difícil | 0 | 3 a 700 | 52 s |
| quem joga bem | difícil | 94 | 687 a 301 | 4 min 6 s |
| médio | fácil | 98 | 697 a 308 | 35 s |
| difícil | médio | 100 | 700 a 17 | 61 s |

**Quem joga aqui são programas, não pessoas.** O simples só tem teclas, vê com um quarto de segundo de atraso e vai para a altura em que a bola está.
O bom vê com um quinto de segundo, sabe onde ela chega, devolve com a beira e erra a mira em até 6 pontos, o dobro na bola mais rápida. Estão em
[testes/apoio/common.lua](testes/apoio/common.lua). Falta pôr gente para jogar: os níveis podem mudar depois disso.

## Como está feito

| Arquivo | O que oferece |
|---|---|
| [regras/rules.lua](regras/rules.lua) | `new_game`, `order`, `step`, `view`, `restore`, e as medidas da quadra |
| [regras/machine.lua](regras/machine.lua) | `new`, `play`, `restore` e `levels` |
| [regras/recording.lua](regras/recording.lua) | `new`, `add`, `save`, `open`, `replay`, `advance` |

```lua
local game = rules.new_game(semente, 7)                      -- a semente, de sortear(0, 1000000000000000)
local memory = machine.new("medium", outra_semente)          -- outra: a dos erros dela
local tape = recording.new(semente, 7)

-- a cada passo de 1/60 de segundo, até game.winner deixar de ser 0
local left = rules.order(dedo, tecla)                        -- dedo: o y em pontos da cena, ou nil; tecla: de -1, para cima, a 1, ou nil
local right
memory, right = machine.play(memory, rules.view(game, 2))    -- ou rules.order(...) de outra pessoa
local after, notices = rules.step(game, left, right)         -- recusado, nil e o motivo
if after then
  game = after
  recording.add(tape, left, right)                           -- só o passo aceito, e por isso depois dele
end
```

`rules.step` e `machine.play` devolvem uma tabela nova, e a que receberam continua como era. Só `recording.add` muda a fita que recebe: copiá-la a
cada passo custaria caro.

**As medidas** são inteiros, em milésimos de ponto da cena, com y para baixo: divida por `rules.POINT` para desenhar. A quadra tem 320 por 180
pontos, o que a câmera mostra numa tela de 16 por 9. `paddles` e `ball` dão o meio de cada coisa. A raquete tem `2 * rules.PADDLE` de altura e
`rules.THICK` de grossura, com a frente a `rules.FACE` do fundo. A bola tem `2 * rules.BALL` de lado.

**A partida** é só número e lista de números:

| Campo | O que é |
|---|---|
| `score`, `goal`, `winner` | os pontos de cada lado, quantos ganham, e quem ganhou: 0, 1 (esquerda) ou 2 (direita) |
| `paddles`, `ball` | o meio de cada raquete, em y; e `x`, `y`, `vx` e `vy` da bola, com a velocidade por passo |
| `wait`, `receiver` | passos até o saque, e para que lado ele vai: dá para mostrar uma seta |
| `hits` | quantas batidas houve neste ponto |
| `seed` | a semente do próximo sorteio |

**Os avisos** de cada passo vêm em `notices`, na ordem em que aconteceram. Quase sempre é uma lista vazia.

| `kind` | O que mais vem |
|---|---|
| `serve` | `side`: para quem vai |
| `wall` | `side`, `"top"` ou `"bottom"`, e `x` |
| `paddle` | `side`, `x`, `y` e `offset`, de -1000, na beira de cima, a 1000, na de baixo |
| `point` | `side`, de quem é, e `y`, a altura em que a bola saiu |
| `over` | `side`: quem ganhou. Vem logo depois do `point` |

### O que a tela decide

- **De que lado é cada dedo:** do lado da quadra em que ele encostou, até soltar, mesmo que atravesse o meio.
- **Dois dedos do mesmo lado:** vale o que encostou primeiro. O outro só passa a valer quando esse solta. `rules.order` recebe um dedo só: quem
  escolhe é a tela.
- **Fita cheia:** `recording.add` devolve `nil` e o motivo, e daí em diante recusa tudo. O jogo segue; mostre uma vez que a gravação parou ali. O que
  já está nela se guarda e se repete, até aquele passo.
- **Repetir em blocos:** para mostrar, um passo de `advance` por passo do jogo. Para pular adiante, no máximo 2.000 por chamada, que gastam uns 600 mil
  do milhão de instruções; menos, se a função que você passa fizer muita conta. O resto fica para o passo seguinte do jogo.

### Guardar e abrir

```lua
guardar({partida = game, maquina = memory, fita = recording.save(tape)})

local saved = recuperar()
local game, why = rules.restore(saved and saved.partida)     -- estragada: nil e o motivo
local memory = machine.restore(saved and saved.maquina)
local tape = recording.open(saved and saved.fita)
```

Serve em qualquer passo, também com a bola no ar. Cada uma confere o que recebe: campo que falta, bola fora da quadra, velocidade que não combina
com o número de batidas, placar que não combina com o vencedor.

### A gravação

Guarda a semente e as ordens dos dois lados, também as da máquina, e por isso se repete sem ela. Cada troca de ordem são seis letras; enquanto a
ordem é a mesma, nada se acrescenta. Uma partida de 37 segundos, de tecla contra a máquina, deu 5.430 letras. Com o dedo sem parar são seis letras por
passo, e a fita enche em 27 minutos: `add` avisa, e o que já está gravado continua servindo.

```lua
local run, why = recording.replay(saved.fita)
local done, why = recording.advance(run, 1, function(game, notices) ... end)  -- um passo: true acabou, false ainda há, nil estragada
```

**Por que se repete em toda máquina:** a partida não tem número com vírgula. O lugar do dedo e a força da alavanca são arredondados uma vez, ao virar
ordem, e é a ordem que se grava. Não há seno nem potência: o ângulo é uma fração, tantos milésimos para o lado em cada mil para a frente.

## Como mudar

| Para | Mude |
|---|---|
| a bola mais rápida, ou que acelera mais | `START`, `GAIN` e `TOP`, no começo de `regras/rules.lua` |
| a raquete maior, ou mais veloz | `PADDLE`, `PADDLE_SPEED` |
| ângulos mais abertos | `STEEPEST`. Acima de 1000 passa de 45 graus, e um teste cai |
| um nível, ou mais um | `machine.levels` e `machine.order`, em `regras/machine.lua`. Depois rode os testes, que dizem quantas ele ganha |

Mudou uma medida ou uma conta das regras? As gravações antigas acabariam em outro placar. Aumente `RULES` em `regras/recording.lua`, para elas serem
recusadas, apague `testes/partidas/simples-contra-medio.partida.toml` e grave outra.

## Testar

```
build/nucleo/testar demos/pong                    # todos, em 20 segundos
```

Rodam [no mesmo script do jogo](../../docs/testar-o-jogo.md), com os tetos dele, sem placa de vídeo nem janela. O `ctest` os roda. As regras abrem num
ambiente que só tem contas com inteiros: se usarem `math.sin`, o sorteio do Lua ou a cena, o teste cai.

Um passo com duas máquinas e a gravação gasta 460 instruções, de um teto de um milhão por chamada. Repetir mil passos de uma gravação, 298 mil.

## O que falta

- **A tela:** desenho, menu, pausa, som, opções e exportar. E o passo a passo, `COMO-FOI-FEITO.md`.
- **Dois dedos.** As regras aceitam um de cada lado no mesmo passo. Mas o script ainda não recebe o lugar de cada dedo, e, no Linux, o
  [motor](../../motor/LEIA-ME.md) só vê o primeiro.
- **Duas pessoas no teclado.** As ações `cima` e `baixo` são uma só para W e S e para as setas: faltam duas para cada lado.
- **O atraso do som,** que só se mede com a tela.
- Conferir a gravação em outro processador: só rodou em x86-64.

## O que a linguagem precisou

**Foi fácil**

- Inteiro de 64 bits: a quadra inteira em milésimos, e o produto de duas medidas ainda cabe com folga.
- Devolver dois valores: a partida e os avisos, a memória da máquina e a ordem.
- Texto como fita: `string.byte` lê seis letras de uma vez, e `table.concat` junta cem mil pedaços quase sem gastar instruções.

**Faltou**

- Tipo de medida. Ponto, milésimo e décimo são todos número, e só o nome da função diz qual ela quer.
- Divisão inteira que corte para o lado do zero. A `//` corta para baixo, e com ela a bola que sobe andaria diferente da que desce.
- Valor que não muda. Só um teste garante que um passo não mexe na partida que recebeu.

**Ficou feio**

- Copiar o estado à mão, campo por campo. Um campo novo esquecido em `copy` some no passo seguinte.
- A ordem é um número com faixas, para tecla e para dedo, e só o comentário diz quais são.

## Créditos

Escrito do zero para o Ateliê, com licença MIT. O jogo de duas raquetes vem do *Pong*, da Atari, de 1972; nada dele foi copiado. Ainda não há arte nem som.
