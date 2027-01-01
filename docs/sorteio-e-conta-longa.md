# Sorteio, relógio e conta longa

Três coisas de que um jogo precisa para a mesma partida se repetir, e para a máquina pensar muito sem travar a tela. Servem aos
[scripts](scripts.md).

```lua
-- Palitos: cada um tira de 1 a 3, e quem tira o último ganha. A máquina pensa ao lado do jogo.
local palitos

local function ganha(sobram)                                 -- quem joga agora consegue ganhar?
  for tira = 1, math.min(3, sobram) do
    if not ganha(sobram - tira) then return true end
  end
  return false
end

function escolher(mesa)                                      -- roda ao lado: só recebe e devolve valores
  for tira = 1, math.min(3, mesa.palitos) do
    if not ganha(mesa.palitos - tira) then return {tira = tira} end
  end
  return {tira = 1}
end

function comeco() palitos = sortear(13, 15) end

function vez_da_maquina()
  pensar("escolher", {palitos = palitos}, function(lance, erro)
    if erro then dizer(erro) return end
    palitos = palitos - lance.tira
    dizer("tirei " .. lance.tira .. ", sobram " .. palitos)
  end)
end
```

Este é o script de [testes/nucleo/palitos.lua](../testes/nucleo/palitos.lua), que o teste roda.

## No jogo

```cpp
#include "atelie/match.h"
using namespace atelie;

Editor editor;
Match match(2027);                                          // a semente desta partida
auto list = script_functions(editor);
for (auto& f : match_functions(match)) list.push_back(f);   // sortear, embaralhar, semear e relogio
auto script = lua_script(list);

match.clock.step(1 / 60.);                                  // a cada passo: o relógio anda,
script->send(Script::Step, {1 / 60.});                      // e o script recebe as contas que ficaram prontas
```

No CMake: `target_link_libraries(jogo PRIVATE atelie::script)`. Não precisa de placa de vídeo nem de janela.

## Sorteio

| Função | Argumentos | O que devolve |
|---|---|---|
| `sortear` | `de`, `ate`, (`sorteio`) | um número inteiro de `de` até `ate`, contando os dois, todos com a mesma chance |
| `embaralhar` | `lista`, (`sorteio`) | outra lista, em ordem sorteada. Só de números ou só de textos |
| `semear` | `semente` | nada. Recomeça todos os sorteios desta semente |
| `relogio` | nenhum | os segundos de jogo |

- **A mesma semente dá a mesma sequência.** A conta é toda com inteiros de 64 bits, e por isso não muda com o processador nem com o compilador.
- **Cada nome é um sorteio.** `sortear(1, 52, "cartas")` não mexe em `sortear(1, 6)`: um efeito na tela não muda as cartas que virão. Cabem 256.
- **Use estes, e não `math.random`**, que começa sempre igual e não conhece a semente da partida.
- Para uma chance de trinta em cem: `sortear(1, 100) <= 30`.

### A semente de uma partida nova

Ela vem do motor: `Match match(fresh_seed())` dá outra a cada vez, e o [jogador](projeto.md) já faz isso. Uma regra que guarda a própria semente a pede assim,
a cada jogo novo:

```lua
jogo = regras.nova(sortear(0, 1000000000000000))             -- na conta do jogo, daqui em diante só vale esta
```

No meio da partida, [`guardar`](salvar.md#do-script) leva os sorteios e o relógio, e `recuperar` os traz. O teste diz a semente dele: `match.sow(7)` em C++, ou `game.seed = 7` antes de abrir o jogo, `semear(7)` no script, ou `jogador PASTA --semente 7`.

### A conta

O sorteio é o **SplitMix64**, de Steele, Lea e Flood, escrito por nós. Tem um estado só, de 64 bits, e tudo dá a volta em 2⁶⁴:

```
estado = estado + 0x9E3779B97F4A7C15
z = estado
z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9
z = (z ^ (z >> 27)) * 0x94D049BB133111EB
saída = z ^ (z >> 31)
```

- **Estado de um nome:** a primeira saída de quem começa em `semente ^ FNV-1a(nome)`, com o FNV-1a de 64 bits. Sem nome, vale o texto vazio.
- **De `de` até `ate`:** são `n` números. Saída menor que `2⁶⁴ mod n` é jogada fora, para nenhum sair mais que outro; da que serve, `de + saída mod n`.
- **Embaralhar:** do último ao segundo, cada lugar troca com um sorteado de 0 até ele.

Serve para jogo. Não serve para senha nem para dinheiro: quem vê algumas saídas descobre as próximas.

## Relógio

`match.clock` só anda quando o jogo chama `step`. Com `paused`, não anda. Ele nunca lê a hora da máquina, e o script também não tem como ler.
Conta em nanossegundos inteiros, para muitos passos somados não perderem nada.

## Conta longa

| Função | Argumentos | O que devolve |
|---|---|---|
| `pensar` | `funcao`, `entrada`, `depois`, (`contas`) | o número da conta. A função roda ao lado, e o jogo segue |
| `cancelar` | `conta` | se ainda dava tempo. A conta para, e `depois` não é chamada |
| `restam` | nenhum | quantas instruções ainda cabem nesta chamada, de mil em mil |

Os argumentos vão na ordem. `funcao` é o **nome** de uma função do mesmo script, que não pode ser `local`. Ela recebe `entrada` e devolve um valor.
`depois(resultado, erro)` é chamada no começo de um `passo` seguinte: se deu certo, `erro` é `nil`; se não, `resultado` é `nil` e `erro` diz a
linha e o motivo. Erro na conta não para o script.

**É outro Lua, em outra thread.** O script é carregado de novo só para aquela conta, e depois some. Por isso:

- O que ele [traz](scripts.md#vários-arquivos) vem junto: a conta usa as mesmas regras, com o texto que o jogo já leu.
- O que está fora das funções roda outra vez, lá. Deixe ali só funções e tabelas fixas, e ponha `criar` e o resto em `comeco`.
- Passam só valores: sim ou não, número, texto e tabela deles, uma dentro da outra. A tabela vai copiada: mudar lá não muda aqui.
- A conta não vê as variáveis do jogo, a cena nem o relógio. Mande na `entrada` o que ela precisa.
- As [fichas do jogo](fichas.md) também ficam do lado de cá: `ficha` e `fichas` não valem na conta, e chamá-las lá é erro. Leia antes os números
  que ela usa e mande-os na `entrada`, como em `{vida = ficha("heroi", "ana", "vida")}`.
- Arquivo, programa e rede continuam fora do alcance, como em todo [script](scripts.md#o-que-o-script-não-faz).

### Pensar por contas, e não por tempo

`contas` é o teto de instruções do Lua: sem ele, um bilhão. Passou, é erro. Não há teto de tempo, porque num aparelho lento a máquina jogaria pior.
O número de instruções conta igual toda vez, então **a mesma entrada dá o mesmo resultado**. Para a máquina parar sozinha com o melhor que achou:

```lua
function escolher(mesa)
  local melhor
  local fundo = 1
  while restam() > 100000 do                                 -- guarde o bastante para a última volta
    melhor = procurar(mesa, fundo)
    fundo = fundo + 1
  end
  return melhor
end
```

Os níveis de uma máquina são números de contas diferentes.

Dentro da conta, `sortear` começa sempre da semente zero. Para variar de um lance a outro, sorteie a semente no jogo:

```lua
pensar("escolher", {mao = mao, semente = sortear(1, 1000000000)}, joga)   -- e a função começa com semear(mesa.semente)
```

### Partida gravada

O **resultado** não depende da máquina, mas o passo em que ele chega depende: numa mais lenta, demora mais. Para teste e partida gravada,
`lua_script(list, {.wait = true})` faz o passo esperar as contas, e o resultado chega sempre no passo seguinte ao pedido. Aí a tela para enquanto
a máquina pensa.

### Limites

- Uma conta por vez em cada script, na ordem em que foram pedidas. Cabem 16 esperando; a seguinte é recusada com erro.
- Cada conta tem para si a mesma memória que o script: 64 MB, se o jogo não disser outra coisa.
- `contas` vai de mil a um trilhão, e é conferida de mil em mil.
- Carregar outro script, ou fechar, para as contas e espera a que estava rodando perceber: ela olha a cada mil instruções, e por isso é logo, a não ser que ela esteja
  dentro de uma busca de texto muito custosa, que [não conta instruções](scripts.md#o-que-o-script-não-faz).

### Quanto custa

Medido em 01/01/2027, num PC de 16 threads, com outros programas abertos: uma conta de 717 milhões de instruções levou 3,2 s ao lado, e o jogo fez 191
quadros nesse tempo, sem nenhum passar de um sessenta avos de segundo. Dá uns 220 milhões de instruções por segundo. Cada `pensar` também carrega o
script de novo, e esse tempo não foi medido à parte.

## O que falta

- O que se mostra com `tostring` de uma tabela ou função é um endereço, e muda a cada rodada. `pairs` de tabela que usa outra tabela como chave
  também muda de ordem. Não faça a conta depender disso.
- `math.sin`, `math.exp` e parecidas vêm do sistema, e a última casa pode mudar de um sistema para outro. `sortear` e a conta com inteiros, não.
- No celular, nada disto foi testado: o Android está adiado.
- Uma função que o jogo acrescentou à lista não roda na conta ao lado, mesmo que só faça conta.
