# Comandos

Um comando é o único jeito de mudar uma cena. Tem nome, parâmetros com limites e desfazer. Botão, script e agente usam os mesmos.

```
criar nome="Banco" em=[2, 1, 0]
mover peca="banco-k3f9q" em=[3, 1, 0]
```

O comando vem primeiro, e depois `nome=valor`, em qualquer ordem. O valor se escreve como na [cena](formato-da-cena.md): texto entre aspas, número com
ponto, lista entre colchetes. Os exemplos deste guia são de uma cena 3D; numa 2D, o lugar tem dois números, e o giro, um só.

## Os que já vêm

Entre parênteses, o que pode faltar.

| Comando | Parâmetros | O que faz |
|---|---|---|
| `criar` | `nome` (`numero`, `pai`, `em`) | cria uma peça e diz o número dela |
| `usar` | `arquivo` (`nome`, `numero`, `pai`, `em`) | põe outra cena dentro desta, como [peça pronta](pecas-prontas.md) |
| `copiar` | `peca` (`em`, `nome`) | faz outra igual, com tudo o que está nela, e diz o número da nova; com `nome`, ela ganha esse |
| `apagar` | `peca` | tira a peça e tudo o que está nela |
| `mover` | `peca`, `em` | põe num lugar |
| `girar` | `peca`, `giro` | vira, em graus |
| `escalar` | `peca`, `escala` | muda o tamanho |
| `nomear` | `peca`, `nome` | muda o nome; o número continua |
| `anotar` | `peca`, `nota` | deixa um recado; vazio tira o que havia |
| `prender` | `peca` (`pai`) | põe dentro de outra; sem `pai`, fica solta na cena |
| `mudar` | `peca`, `campo`, `valor` | dá um valor a um campo, como `campo="vida.maxima"` |
| `tirar` | `peca`, `campo` | tira um campo |
| `criar_ficha` | `tipo`, `nome` | cria uma [ficha do jogo](fichas.md), com o padrão do tipo em cada campo |
| `apagar_ficha` | `tipo`, `nome` | tira uma ficha; se outra aponta para ela, é recusado |
| `mudar_ficha` | `tipo`, `nome`, `campo` (`valor`) | dá um valor a um campo de uma ficha; sem `valor`, volta ao padrão |
| `nomear_ficha` | `tipo`, `nome`, `novo` | muda o nome fixo de uma ficha, e quem apontava para ela acompanha |
| `ver_fichas` | (`tipo`, `nome`, `desde`) | mostra os tipos, as fichas de um tipo ou uma ficha, sem mudar nada; o que não cabe em 32 KiB se pede com `desde` |
| `trazer` | `arquivo` (`nome`, `numero`, `pai`, `em`, `para`) | traz um `.glb` ou `.gltf` de fora para a pasta do projeto e cria a peça que o mostra: [materiais.md](materiais.md) |
| `revestir` | `peca` (`material`, `parte`) | dá um material do projeto à peça, ou a uma parte do modelo dela |

Os cinco de nome terminado em `_ficha` ou `_fichas` mexem nas [fichas do jogo](fichas.md), e não na cena: o tipo declara os campos e os limites, e o desfazer é o mesmo.

`trazer` e `revestir` mexem com arquivos, e por isso não nascem com o editor: quem os quer os ensina, com `teach_models`. A ferramenta `cena`
já ensina; a janela do editor e o servidor [MCP](mcp.md), ainda não.

Em `nomear`, `anotar`, `mudar` e `tirar`, `peca="cena"` é a cena inteira. Nesses e em `mover`, `girar` e `escalar`, `peca="porta/trinco"` é o trinco de dentro
da porta, quando a porta é uma peça pronta.

`mover`, `girar` e `escalar` dizem como a peça fica, e não quanto ela anda. Repetir o mesmo comando não muda mais nada. Ao mudar de pai, os números do
lugar continuam os mesmos e passam a contar do pai novo.

## Limites

Cada parâmetro é conferido antes. Se algo não serve, a resposta diz o quê, e a cena fica como estava:

```
mover: em: 2000000 passa do limite, que vai de -1000000 a 1000000
girar: falta giro, o giro em graus: um número na cena 2D, [x, y, z] na 3D
prender: mesa, pai: ela está dentro dela mesma, por vaso
```

O limite é do campo, e não do comando: `mudar` com `campo="lugar.em"` obedece ao mesmo limite de `mover`. Os campos que ainda não têm regra aceitam
qualquer valor que caiba no arquivo.

## Desfazer

- Desfazer devolve a cena idêntica, e refazer também. As fichas do jogo, igual: cena e fichas estão na mesma fila.
- Vários comandos mandados juntos valem todos ou nenhum, e um desfazer tira todos. É assim que o pedido inteiro de um agente sai de uma vez: no
  [MCP](mcp.md), pela ferramenta `fazer`.
- O que foi recusado, ou não mudou nada, não conta como passo.
- Um comando novo depois de desfazer toma o lugar do que se podia refazer.

Os passos ficam na memória e se perdem ao fechar. Guardar a história é papel do git.

**O teto é de dez mil passos.** Além dele, o mais antigo sai a cada passo novo, e não se desfaz mais: os dez mil últimos continuam valendo. No código,
é `Editor::keep`, e `undoable()` e `redoable()` dizem quantos há para desfazer e para refazer.

A peça criada sem `numero` ganha um sorteado. Com `Editor::counted = 0`, ganha o próximo de uma conta, e os mesmos comandos dão sempre os mesmos
números: é o que usa o [jogar no lugar](jogar.md).

## Num arquivo, sem abrir o editor

```
build/nucleo/cena --comandos
build/nucleo/cena --fazer fase.cena.toml 'criar nome="Banco" numero="banco"' 'mover peca="banco" em=[2, 1, 0]'
```

Se um comando for recusado, o arquivo fica como estava. Se der certo, ele é gravado arrumado, como em `--arrumar`.

## Um comando do jogo

```cpp
#include "atelie/commands.h"

editor.teach(atelie::Rule{"vida.maxima", "quanto aguenta", atelie::Rule::Whole, 1, 100});      // o limite de um campo
editor.teach(atelie::Command{"curar", "Enche a vida.", {{"peca", "a peça", atelie::Rule::OnePiece}},
    [](atelie::Change& change, const atelie::Arguments& with) {
        atelie::Piece& piece = change.edit(*with.at("peca").as<std::string>());
        piece.fields.insert_or_assign("vida.resto", piece.number("vida.maxima", 1));
        return std::string();                                                             // ou por que não deu
    }});
```

Aqui, `editor` é um `atelie::Editor`. Não é preciso escrever como se desfaz: `Change` guarda cada peça antes de entregá-la. O que o comando recebe já foi conferido, e a cena é conferida
depois dele. Os [scripts](scripts.md) já leem esta lista: cada comando é uma função deles. O [servidor MCP](mcp.md) também: o comando novo
aparece para o agente sem mais nada. O comando que roda código, e por isso alcança mais do que a cena, se declara com `code = true`:
pelo servidor, ele [pede o sim de uma pessoa](mcp.md#o-que-pede-o-sim). Os botões vão ler a mesma, no marco 0.4.
