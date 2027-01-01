# Pong

Duas raquetes, uma bola e duas tabelas. É uma das [onze demos](../../docs/demos.md), e prova o tempo real: dois jogando no mesmo passo, e a mesma
gravação que dá o mesmo jogo. Contra a máquina, em três níveis, ou contra outra pessoa no mesmo aparelho.

![Uma troca, com o rastro curto da bola e o anel da batida](../../docs/imagens/pong.jpg)

Na tela ele se chama **Raquetes**, por enquanto. O nome está num lugar só, `nome`, em [projeto.toml](projeto.toml): mude ali, e mudam a janela, o menu e a pasta
das partidas guardadas.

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

```
build/jogador/jogador demos/pong
```

Antes de começar se escolhem o adversário, o nível e até quantos pontos vai: 3, 7 ou 11.

| Para mandar na raquete | Contra a máquina | Duas pessoas: esquerda | Duas pessoas: direita |
|---|---|---|---|
| teclado | **W** e **S**, ou as setas | **W** e **S** | setas |
| mouse | mova, sem apertar | | mova, sem apertar |
| controle | direcional ou alavanca | | direcional ou alavanca |
| dedo | encoste onde a raquete deve ir | | |

**Esc**, **Start** ou o botão pausam. Ao voltar, há um segundo para achar a bola, e uma seta diz para onde ela vai.

- **Dedo e mouse:** a raquete vai até a altura deles. Não salta: anda na mesma velocidade da tecla, 240 pontos por segundo, e cruza a quadra em 0,6 segundo.
- **Tecla ou alavanca:** sobe e desce. A alavanca pela metade anda metade.
- **Em dois,** o mouse é sempre do lado direito, onde quer que aperte.
- Com os dois ao mesmo tempo vale a tecla. Ao soltá-la, a raquete volta a seguir o dedo; o mouse só volta a mandar quando se move.
- **Dois dedos ao mesmo tempo ficam para o Android.** No Linux o [motor](../../motor/LEIA-ME.md) só vê o primeiro. A tela já dá cada dedo ao lado da quadra em que ele
  encostou, até soltar, mas isso não foi jogado por ninguém.

A partida é guardada a cada ponto e em cada pausa. Quem fecha a janela no meio de uma troca volta ao começo dela, ou, se pausou
naquela troca, ao ponto em que pausou pela última vez.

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
| [scripts/jogo.lua](scripts/jogo.lua) | a tela: ouve cada lado, chama as regras a cada passo, grava, mostra, toca e guarda |
| [scripts/titulo.lua](scripts/titulo.lua) | põe no menu o nome que está em `projeto.toml` |
| [arte/pintar.py](arte/pintar.py) | a quadra, as raquetes, a bola e os números, pintados por programa |
| `telas/`, `idiomas/` | os botões e os textos |
| `comum/` | o menu, a pausa, a partida nova e o pincel, iguais em todas as demos |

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

### O som na hora

O som da batida é pedido no mesmo passo em que as regras dizem que ela houve, e antes de o quadro aparecer. De pedir até se ouvir, medido em 01/01/2027 com
`atelie_sound_delay_test`, que mistura na memória, sem placa de som:

| Som | Ler do disco, só na primeira vez | A chamada, depois | Até a primeira amostra que se ouve |
|---|---|---|---|
| raquete | 0,1 ms | menos de 0,01 ms | 0,3 ms |
| tabela | 0,1 ms | menos de 0,01 ms | 0,2 ms |
| ponto | 0,1 ms | menos de 0,01 ms | 0,5 ms |

A cena lê os quatro do disco ao abrir, tocando-os sem volume. O que se soma a isso:

- **O passo.** As regras andam de 1/60 em 1/60 de segundo: a batida é percebida até 17 ms depois do instante exato dela. A imagem espera o mesmo.
- **A placa de som,** que pede o som aos pedaços. **Falta medir:** só com a placa, filmando a tela e gravando o som, e contando os quadros entre a bola na raquete e o
  estalo. Um fone sem fio costuma somar bem mais que todo o resto.

### A batida e o rastro

Na batida a raquete recua e engorda, abre-se um anel e sobe poeira, mais forte quanto mais depressa vem a bola. No ponto, a tela treme de leve. É tudo enfeite: as regras não o veem, e
o fim é o mesmo sem ele. Em **Opções**, na aba **Efeitos**, cada um se desliga; o rastro e o anel saem com a poeira, e também com **Menos movimento**.

### O que a tela decide

- **De que lado é cada dedo:** do lado da quadra em que ele encostou, até soltar, mesmo que atravesse o meio. Contra a máquina, todo dedo é seu.
- **Dois dedos do mesmo lado:** vale o que encostou primeiro. O outro só passa a valer quando esse solta.
- **Fita cheia:** `recording.add` devolve `nil` e o motivo, e daí em diante recusa tudo. O jogo segue, e o alto da tela diz que a gravação encheu. O que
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
build/nucleo/testar demos/pong                    # as regras, a máquina e a gravação, em 20 segundos
python3 ferramentas/conferir.py demo demos/pong   # tudo: também o percurso do menu ao fim, nos dois idiomas, e o pacote exportado
```

Rodam [no mesmo script do jogo](../../docs/testar-o-jogo.md), com os tetos dele, sem placa de vídeo nem janela. O `ctest` os roda. As regras abrem num
ambiente que só tem contas com inteiros: se usarem `math.sin`, o sorteio do Lua ou a cena, o teste cai.

Um passo com duas máquinas e a gravação gasta 460 instruções, de um teto de um milhão por chamada. Repetir mil passos de uma gravação, 298 mil.

O percurso joga com duas pessoas nas teclas, sai para o menu e começa outra contra a máquina, com o dedo, o mouse e as teclas; fecha no meio, volta e ganha. A partida que ele
guarda está em `testes/partidas/percurso.partida.toml`, e um teste repete só a gravação dela, sem tela: o placar e a partida inteira são os mesmos.

`testes/tela.lua` joga com `scripts/jogo.lua`, num motor de mentira: quem manda em cada raquete, e dez partidas ao acaso em que se pausa, sai e reabre em qualquer passo. No fim de cada uma, a gravação
repetida dá a mesma partida. Mais uma, de trocas longas, confere que a gravação tem cada passo que a tela deu.

`testes/textos.lua` confere, nos dois idiomas, o que cada tela pode escrever de mais comprido, com a largura de cada letra que está em `testes/apoio/letra.lua`: nenhuma palavra se parte, nenhum texto de botão se corta, e nada curto sobra
sozinho na última linha. O que vai em cima da quadra não fica mais alto que o botão da pausa.

## Exportar

```
python3 ferramentas/exportar.py build/jogador/jogador demos/pong
```

Sai um pacote que abre em outra máquina, sem instalar nada: [como exportar](../../docs/exportar.md).

## O que falta

- **Dois dedos,** no Android: [Como jogar](#como-jogar).
- **Dois controles.** O motor só lê o primeiro.
- **Trocar as teclas de cada lado.** A tela de Opções só troca as sete ações de sempre; as de cada lado estão em `projeto.toml`.
- **O atraso da placa de som,** que só se mede nela.
- **Gente jogando:** se os níveis estão bem postos, e se a batida se sente, só uma pessoa diz.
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
- A tela procura cada dedo de 1 a 10 em todo passo: não há quem diga quais encostam.
- A ordem é um número com faixas, para tecla e para dedo, e só o comentário diz quais são.

## Créditos

Escrito do zero para o Ateliê, com licença MIT. O jogo de duas raquetes vem do *Pong*, da Atari, de 1972; nada dele foi copiado.
A arte sai de [arte/pintar.py](arte/pintar.py), e os sons são os do Ateliê, todos em CC0. Cada arquivo tem a sua ficha em [fichas.toml](fichas.toml).
