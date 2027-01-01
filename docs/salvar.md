# Salvar

A partida guardada de um jogo feito no Ateliê. Fica no núcleo: não pede janela nem placa de vídeo. O código está em
`nucleo/include/atelie/save.h`.

- **Vários espaços**, de 1 a 99, cada um com o nome que a pessoa deu.
- **Um espaço automático**, o 0, separado dos outros.
- **A partida de antes fica guardada** a cada gravação, e volta sozinha se o arquivo novo estragar.
- **Arquivo estragado ou cortado é percebido** pela soma, e nunca derruba o jogo.
- **O arquivo tem versão.** Partida de formato antigo abre e sai convertida.

## Usar

```cpp
#include "atelie/save.h"
using namespace atelie;

Saves saves(folder);                                    // a pasta vem de fora
Piece game;
game.name = "Antes do chefe";
game.fields.insert_or_assign("heroi.vida", 2.5);
game.fields.insert_or_assign("portas.abertas", Value::Texts{"torre-1", "torre-2"});

std::string why;
if (!saves.save(1, game, why)) show(why);               // não gravou: a partida que estava no espaço continua lá

const Saved found = saves.load(1);
if (found) hero.life = found.game.number("heroi.vida", 3);  // o segundo número vale quando o campo falta
if (found.state == Saved::Restored) show("A última gravação estragou. Esta é a anterior.");
```

A partida é uma peça sem pai, a mesma `Piece` da [cena](formato-da-cena.md): nome, nota e campos `parte.campo`, com os mesmos valores. O que
está numa peça da cena, como `lugar.em`, vai para a partida e volta sem tradução.

**A pasta vem de quem chama.** O núcleo não sabe onde cada sistema guarda os dados do jogo. No Linux desktop costuma ser uma pasta do jogo dentro
de `~/.local/share`; no Android, a que o sistema entrega ao aplicativo. Se a pasta não existe, a primeira gravação cria.

## Espaços

| Função | O que faz |
|---|---|
| `save(espaço, partida, motivo)` | grava, tudo ou nada. Recusa, com o motivo, o número que não se pode gravar e o texto que não é UTF-8 |
| `load(espaço)` | lê sem mexer no disco. O estado diz o que houve |
| `list()` | os espaços em que há arquivo, o automático primeiro, cada um já lido: serve para montar a tela de partidas |
| `erase(espaço)` | apaga a partida e a cópia de segurança dela, a cópia primeiro. Devolve falso, com a partida inteira, se a cópia não sai |

| Estado | Quer dizer |
|---|---|
| `Empty` | não há partida no espaço |
| `Good` | o arquivo está inteiro |
| `Restored` | o arquivo sumiu ou estragou, e esta é a partida de antes dele. `why` diz o defeito |
| `Broken` | nem o arquivo nem a cópia de segurança servem. `why` diz o defeito dos dois, e não há partida |

## Salvamento automático

O espaço 0, `Saves::Auto`, é dele. Tem cópia de segurança como os outros e não aparece misturado aos da pessoa.

```cpp
saves.every = 120;                                      // segundos; começa em 60, e zero desliga
if (saves.due(frame_seconds)) saves.save(Saves::Auto, snapshot(), why);  // a cada quadro
```

`due` soma o tempo dos quadros e diz quando é hora. Gravar no automático por outro motivo, como ao passar por um ponto de salvar, recomeça a conta.
Quem monta a partida é o jogo, e só quando `due` diz que é hora.

## O arquivo

Cada espaço é um arquivo na pasta: `espaco-1.partida.toml`, ou `automatico.partida.toml`. É texto, em [TOML](https://toml.io/pt/), com um
campo por linha:

```toml
soma = "f7b6b747"
formato = 2
# Partida guardada pelo Ateliê. Mudada à mão, a soma deixa de bater e o jogo volta à cópia de segurança.

[partida]
nome = "Antes do chefe"

[dados]
chefe.vencido = false
fase.nome = "Torre do relógio"
heroi.habilidades = ["pulo duplo", "gancho"]
heroi.moedas = 128
heroi.vida = 2.5
lugar.em = [12, -3.5, 0]
portas.abertas = ["torre-1", "torre-2"]
```

- **`soma`** é a CRC-32, a mesma do zip e do PNG, de tudo o que vem depois da primeira linha, em oito letras hexadecimais minúsculas.
  Um bit trocado ela acusa sempre; um arquivo cortado escapa uma vez em quatro bilhões.
- **`formato`** é a versão do arquivo, sempre na segunda linha. Hoje é 2. Quando ela sobe, e quem cobra o conversor, está em [formatos.md](formatos.md).
- **`[partida]`** tem `nome` e `nota`, e **`[dados]`** tem os campos do jogo, em ordem alfabética.
- Quem muda o arquivo à mão estraga a soma, e o jogo passa a usar a cópia de segurança.

## Formato antigo

O formato 1 tinha o nome e os campos juntos, sem partes, sem nota e sem soma. Um arquivo cortado no fim de uma linha passava por inteiro, e um
campo do jogo não podia se chamar `nome`.

```toml
formato = 1
nome = "Antes do chefe"
fase.nome = "Torre do relógio"
heroi.vida = 2.5
heroi.moedas = 128
heroi.habilidades = ["pulo duplo", "gancho"]
lugar.em = [12, -3.5, 0]
portas.abertas = ["torre-1", "torre-2"]
chefe.vencido = false
```

Ele nunca saiu numa versão: existe para o conversor ter o que converter, e para esse caminho estar testado antes de fazer falta.

- `load` e `read_game` leem os dois formatos. A partida sai a mesma, e `format` diz em qual estava.
- Ler não mexe no arquivo. Na gravação seguinte ele passa ao formato 2, e o antigo fica de cópia de segurança.
- Partida gravada por um Ateliê mais novo é recusada dizendo isso. Para o espaço, conta como arquivo estragado: vale a cópia de segurança, e a
  gravação seguinte passa por cima.

Quando os dados do **seu jogo** mudarem de uma versão para outra, guarde um campo seu, como `jogo.versao`, e converta ao carregar. O formato daqui é
o do arquivo, e não sabe o que os campos querem dizer.

## Gravar sem perder

1. A partida é escrita inteira num arquivo ao lado, `.parte`, e mandada para o disco.
2. Se o arquivo do espaço está inteiro, ele vira a cópia de segurança, `.antes`. Se está estragado, não: a cópia boa de antes continua.
3. O arquivo ao lado toma o nome do espaço.

Faltou luz ou encheu o disco no passo 1: o arquivo do espaço nem foi tocado. Entre o 2 e o 3: o espaço fica sem arquivo, e `load` devolve a cópia
de segurança, com o estado `Restored`. A sobra `.parte` não atrapalha, e some na gravação seguinte.

Se a troca do passo 2 falha, `save` recusa com o motivo e o arquivo do espaço fica como estava. Se a que falha é a do passo 3, `save` também recusa, e
a partida de antes, que já virou `.antes`, volta como `Restored`.

## Limites

- Um arquivo passa de 64 MiB? Não é gravado nem aberto.
- Gravar demora o tempo do disco, no mesmo quadro. Ninguém mediu ainda uma partida grande num celular.
- A cópia de segurança é uma só: a gravação anterior.
- Duas gravações ao mesmo tempo no mesmo espaço, de dois programas ou de duas threads, não foram testadas.
- No Android ainda não rodou: só usa o que ele também tem, arquivos e pastas do padrão do C++ e do POSIX.
