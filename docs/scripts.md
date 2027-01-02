# Scripts

Um script dá comportamento às peças. Ele é escrito em [Lua](https://www.lua.org) 5.4, muda a cena pelos mesmos [comandos](comandos.md) do editor e
atende aos eventos que o jogo manda.

```lua
-- Uma caixa que nasce no começo, sobe um metro por segundo e atende quando mandam pular.
local caixa

function comeco()
  caixa = criar{nome = "Caixa", em = {0, 0, 1}}
  dizer("nasceu " .. ler(caixa, "nome"))
end

function passo(segundos)
  local em = ler(caixa, "lugar.em")
  mover(caixa, {em[1], em[2], em[3] + segundos})
end

function pulou(altura, quem)
  mudar(caixa, "pulo.altura", altura)
  anotar(caixa, quem)
end
```

Este é o script de [testes/nucleo/caixa.lua](../testes/nucleo/caixa.lua), que o teste roda.

## No jogo

```cpp
#include "atelie/script.h"
using namespace atelie;

Editor editor;                                              // a cena, com os comandos e o desfazer
auto script = lua_script(script_functions(editor));
script->open("scripts/caixa.lua");                          // lê e deixa as funções prontas
script->send(Script::Start);                                // comeco()
script->send(Script::Step, {1 / 60.});                      // passo(segundos), a cada passo do jogo
script->send("pulou", {2.5, "Ana"});                        // pulou(altura, quem)
```

Num projeto 2D nada disso é preciso: a cena diz `script.arquivo`, e o [jogador](projeto.md#o-que-o-script-ganha) carrega, manda os eventos e dá mais funções.

No CMake: `target_link_libraries(jogo PRIVATE atelie::script)`. Não precisa de placa de vídeo nem de janela.

## Eventos

O jogo manda um evento com um nome e, se quiser, alguns valores. O script o atende se tiver uma função com esse nome. Se não tiver, nada acontece.

| Evento | Quando | O que vem |
|---|---|---|
| `comeco` | uma vez, quando o jogo começa | nada; ao [jogar no lugar](jogar.md), o número da peça que traz o script |
| `passo` | a cada passo do jogo | os segundos que passaram |
| o nome que o jogo quiser | quando o jogo mandar | o que o jogo mandar |

Um evento não pode ter o nome de uma função do motor ou do Lua, como `criar` ou `type`: esse não chega ao script.

Uma função que o script chamou não consegue avisar nem recarregar esse mesmo script: `send` e `load` devolvem falso, e ele segue. No jogador, o aviso vai para
uma fila e chega quando o script volta.

## O que o script chama

Todo comando de [comandos.md](comandos.md) é uma função, com o mesmo nome, os mesmos parâmetros e os mesmos limites. Um comando que o jogo
ensina ao editor também vira função, se for ensinado antes de `script_functions`. Além deles há as perguntas, que não mudam a cena:

| Função | Argumentos | O que devolve |
|---|---|---|
| `ler` | `peca`, `campo` | o valor do campo, ou `nil` se a peça não o tem. Em `campo` também valem `nome`, `pai` e `nota` |
| `achar` | `nome` | o número da primeira peça com esse nome, ou `nil` |
| `filhas` | (`pai`) | a lista dos números das peças que estão em `pai`; sem ele, das que estão soltas na cena |
| `ficha` | `tipo`, `nome`, `campo` | o valor de um campo de uma [ficha do jogo](fichas.md), ou o padrão do tipo se ela não diz; `nil` se não há a ficha ou o campo |
| `fichas` | `tipo` | a lista dos nomes das fichas desse tipo, em ordem |
| `dizer` | `recado` | nada. Escreve um recado para quem está fazendo o jogo |

Num jogo de azulejos, o script também pergunta ao mapa se dá para passar, o que há num lugar e aonde a porta leva, e vai por ela:
[mapa-para-o-jogo.md](mapa-para-o-jogo.md#no-jogador).

Para abrir e mudar menu, opções e placar há outra lista, em [telas.md](telas.md#no-script).

Num jogo 2D há ainda os [movimentos e efeitos](movimentos-e-efeitos.md), como `deslizar`, `virar`, `tremer` e `chuva`: o programa os põe na lista.

Os argumentos vão na ordem da tabela, ou pelo nome, entre chaves:

```lua
mover(caixa, {1, 2, 0})
mover{peca = caixa, em = {1, 2, 0}}
local vaso = criar{nome = "Vaso", pai = mesa}                -- pelo nome dá para pular o que pode faltar
```

O som tem as dele, que entram na lista se o jogo quiser: [som.md](som.md#no-script).

`criar`, `usar` e `copiar` devolvem o número da peça nova. Um valor é sim ou não, número, texto, ou uma lista só de números ou só de textos, como
num campo da [cena](formato-da-cena.md). Tabela com nome dentro, como `{x = 1}` ou `{1, 2, x = 3}`, não é lista, e é recusada com erro. Como tudo
passa pelos comandos, o que o script fez se desfaz como o que uma pessoa fez.

Sorteio com semente, relógio do jogo e conta que roda ao lado, com `pensar`, têm um guia só deles: [sorteio e conta longa](sorteio-e-conta-longa.md).

## Vários arquivos

`incluir` roda outro `.lua` do projeto e dá o que ele devolveu com `return`:

```lua
-- regras/mesa.lua
local mesa = {}
function mesa.nova() return {casas = {0, 0, 0}} end
return mesa
```
```lua
-- scripts/jogo.lua
local mesa = incluir("regras/mesa.lua")
```

| Função | Argumentos | O que devolve |
|---|---|---|
| `incluir` | `arquivo` | o que o arquivo devolveu com `return`, ou `nil` |

- O caminho conta a partir da pasta do projeto, sem `.` nem `..`. O que sai dela, também por um atalho do disco, é recusado.
- **Cada arquivo roda uma vez por script.** Incluído de novo, por qualquer outro, dá a mesma tabela. Dois scripts não dividem nada.
- O arquivo não recebe argumentos, e `...` é vazio ali: ele roda uma vez só, para todos. Precisa de algo de quem o inclui? Devolva uma função que receba isso.
- Em [teste](testar-o-jogo.md#regras-que-não-usam-nada-de-fora), `incluir` aceita também o ambiente em que o arquivo roda.
- O erro diz o arquivo e a linha em que aconteceu, com o caminho inteiro: `regras/mesa.lua, linha 2: ...`.
- Dois arquivos que se incluem um ao outro são recusados, com a volta que deram.
- Os tetos são os do script inteiro: o que roda ao incluir conta nas instruções daquela chamada, e tudo cabe na mesma memória.
- A [conta ao lado](sorteio-e-conta-longa.md#conta-longa) usa os mesmos textos que o jogo já leu. Mudou o arquivo? Vale ao carregar o script de novo.

Para o que não é Lua, como uma fase desenhada num `.txt`, há `ler_texto`:

```lua
local fase = ler_texto("fases/1.txt")
for linha in fase:gmatch("[^\r\n]+") do dizer(linha) end
```

| Função | Argumentos | O que devolve |
|---|---|---|
| `ler_texto` | `arquivo` | o texto inteiro, como está no arquivo |

O caminho segue as regras de `incluir`, com qualquer fim de nome. Só serve arquivo comum, em UTF-8 e de até 1 MB; o resto é erro, com o motivo. Também é lido uma
vez por script: o que mudou no disco vale ao carregar de novo. Funciona no jogador, no [`testar`](testar-o-jogo.md), no [pacote exportado](exportar.md) e na conta ao lado.

Quem lê é o motor. Num programa seu, dê a `lua_script` a pasta, ou qualquer função que receba o caminho e dê o texto:

```cpp
auto script = lua_script(list, {}, project_files("jogos/velha"));
```

Duas funções com o mesmo nome são recusadas ao carregar o script, com o nome delas. Vale para um comando seu com o nome de outra função, daqui ou do Lua.

## Quando dá erro

Erro no script não derruba a cena. O script para, e `script->error()` diz o arquivo, a linha e o que houve:

```
caixa.lua, linha 12: mover: em: 2000000 passa do limite, que vai de -1000000 a 1000000
caixa.lua, linha 3: unexpected symbol near '='
```

- A cena fica com o que deu certo antes do erro, e continua aceitando comandos.
- O script parado não atende mais nada, até ser carregado de novo com `open` ou `load`. Carregar começa do zero: ele esquece o que guardava.
- Um comando recusado também é erro. Para tentar sem parar, o script usa `pcall(mover, caixa, lugar)`.
- A mensagem do próprio Lua vem em inglês, como ele a escreve.

## Depurar

No editor, com uma cena 2D aberta, o painel **Depurar** faz tudo na janela:

- Escolha o script e clique na margem de uma linha: ali o jogo para. **Condição** faz parar só quando a conta vale, como `passos == 3`. **Depurar** abre o jogo.
- Parado: **Seguir** (F6), **Entrar** na função (F7), **Passar** por cima (F8) e **Sair** dela (F9). Ao lado ficam a pilha, as variáveis e os campos da peça.
- Clique num nome com **+** para ver dentro, e num valor para o mudar: escreva uma conta em Lua e **Enter**.
- Num erro que o script não segura, o jogo para sozinho. O que ele diz vai para o **Registro**.

Os pontos de parada ficam com a arrumação do editor, um conjunto por projeto, e não vão para a pasta do jogo. **F5** joga sem depurador.

### Por outro programa

O jogador espera um depurador antes de abrir o jogo, e fala com ele por um protocolo aberto, o [DAP](https://microsoft.github.io/debug-adapter-protocol/):

```
ATELIE_DEPURAR_SENHA=uma-senha-de-16-letras-ou-mais build/jogador/jogador PASTA --depurar 4711
```

Depois de `--depurar` vem uma porta de `127.0.0.1`, em que `0` é qualquer uma livre, ou o caminho de um soquete do Unix. Ele nunca ouve fora da máquina. A senha é
sua, outra a cada vez, e serve a um programa só: quando ele entra, a porta se fecha. Se ele some, o jogo segue sem depurador.

No VS Code, crie a pasta `~/.vscode/extensions/atelie-0.0.1` com este `package.json`, que só dá nome ao tipo, e abra o programa de novo:

```json
{"name": "atelie", "publisher": "local", "version": "0.0.1", "engines": {"vscode": "^1.70.0"},
 "contributes": {"breakpoints": [{"language": "lua"}], "debuggers": [{"type": "atelie", "label": "Ateliê", "languages": ["lua"]}]}}
```

E no projeto, em `.vscode/launch.json`, com o jogador já aberto e esperando:

```json
{"version": "0.2.0", "configurations": [
  {"name": "Ateliê", "type": "atelie", "request": "attach", "debugServer": 4711, "senha": "uma-senha-de-16-letras-ou-mais"}]}
```

- Há ponto de parada com condição, entrar, passar por cima, sair, pausar, a pilha, as variáveis e os campos da peça, que também se mudam, e contas com o script parado.
- O script para sozinho no erro que ele não segura. Os que ele segura com `pcall`, só se você marcar.
- Parado, o jogo não anda: nem o relógio, nem o som, nem o teto de instruções. A janela continua atendendo. No começo da primeira cena ela ainda não abriu.
- **Pausar** para na próxima linha de script que rodar: numa cena em que nenhum tem `passo`, só quando algo acontecer.
- **Passar por cima** de um `coroutine.yield()` espera aquela corrotina voltar. No fim da função que o motor chamou, para na próxima vez que o script rodar.
- O que o script diz, os avisos do motor e os erros chegam como `output`, com arquivo e linha. Em `data.tipo` vem `dizer`, `aviso` ou `erro`.
- A conta de `pensar` roda ao lado do jogo, e ali não se para. Nas regras de herói dos [eventos](eventos.md) também não.

Sem `--depurar`, nada disso é ligado, e o script custa o mesmo.

## O que o script não faz

- **Não alcança arquivo sozinho nem roda programa.** Só há `incluir` e `ler_texto`, que o motor atende. Não há `io`, `os`, `package`, `debug`, `require`, `dofile` nem `loadfile`: nem são compilados.
- **Não carrega código já compilado.** `load` só lê texto, e não há `string.dump`.
- **Não trava o jogo.** Cada chamada tem um teto de um milhão de instruções. Um laço sem fim vira erro, com a linha, e `pcall` não o segura.
- **Não enche a memória.** Tudo o que o script guarda cabe em 64 MB; passou, é erro.
- **Não tem finalizador.** `setmetatable` recusa a tabela que traz `__gc`: o Lua o rodaria fora do teto de instruções, na coleta e ao fechar,
  já depois do erro. O `__close`, de `local x <close>`, continua valendo: roda dentro da chamada, e o teto vale nele.

Os dois tetos mudam em `lua_script(lista, {.steps = 200000, .memory = 8 << 20})`. Também saíram `print`, que dá lugar a `dizer`, e `collectgarbage`.

O mesmo script dá o mesmo resultado toda vez: `math.random` começa sempre igual, `table.sort` não desempata pela hora, e `pairs` percorre uma tabela de nomes na mesma ordem.

O que o teto de instruções não vê: as funções do próprio Lua são escritas em C, e o que roda dentro delas não conta instruções. É o caso de uma
busca de padrão muito custosa, como `string.find` com vários `.*` seguidos, e de `table.move`, `string.rep` e parecidas com um intervalo enorme.

## Quanto custa

Medido em 31/12/2026, num PC de 16 threads, com outros programas abertos:

| O quê | Tempo |
|---|---|
| mandar um evento a uma função vazia | 0,06 µs |
| `ler` um campo | 0,5 µs |
| `mover` uma peça, numa cena de mil | 1,8 µs |
| um laço sem fim, até bater no teto de um milhão de instruções | 4 ms |

## Uma lista só

`script_functions(editor)` devolve a lista do que o motor oferece: de cada função, o nome, os argumentos com os limites, o que faz e o que devolve.
O Lua nasce dela: nenhuma função é escrita duas vezes. Para oferecer mais uma, o jogo a põe na lista:

```cpp
auto list = script_functions(editor);
list.push_back({"dobro", "Dobra um número.", {{"numero", "o número", Rule::Number}}, "o dobro",
    [](const Arguments& with) { return ScriptReply{Value(*with.at("numero").as<double>() * 2), ""}; }});
auto script = lua_script(list);
```

Se a função muda a cena, faça um [comando](comandos.md#um-comando-do-jogo) em vez disso: ele ganha desfazer, e botão e agente também o usam.

### Outra linguagem

O Lua fica todo em `nucleo/src/lua.cpp`, com o depurador em `lua_debug.h`, que é um pedaço dele, atrás de `Script`, e nenhum outro arquivo o inclui. Outra linguagem entra com outro arquivo como esse e
uma função como `lua_script`, que recebe a mesma lista. O jogo, a cena e os comandos não mudam. Os testes de `testes/nucleo/script.cpp` e
`testes/nucleo/match.cpp` dizem o que ela precisa cumprir.

## O que falta

- Cada comando do script vira um passo de desfazer. Num jogo rodando, isso enche a memória: ponha zero em `Editor::keep`, como fazem o [jogar no lugar](jogar.md) e o [jogador](projeto.md).
- A cena liga o script à peça por `script.arquivo`, mas só quem joga pelo editor, ou por `atelie::play`, o lê. Fora dali e do [jogador](projeto.md), quem carrega é o programa.
- Um script não manda evento para outro: no jogo, quem manda é um módulo, com `Game::send`.
- `incluir` não lê de dentro de um pacote: isso é do exportar.
