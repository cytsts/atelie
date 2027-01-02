# Fichas do jogo

Heróis, itens, habilidades e inimigos de um jogo são fichas: cada uma tem um nome fixo e os campos do tipo dela. Você declara os tipos em texto, e
edita as fichas na janela do editor, num editor de texto ou por um agente de IA. O caminho é sempre o mesmo comando, com os mesmos limites.

```
build/nucleo/fichas testes/nucleo/fichas              # confere a pasta e diz cada defeito com o arquivo e a linha
build/atelie/atelie --fichas testes/nucleo/fichas     # abre a tabela na janela
```

Os textos dos exemplos são inventados. Os quatro tipos estão em [testes/nucleo/fichas](../testes/nucleo/fichas).

## Os arquivos

Numa pasta, cada tipo tem dois arquivos, com o nome do tipo na frente. O nome do tipo tem minúsculas sem acento, algarismos e `_`, até 40 letras.

| Arquivo | O que tem | Quem escreve |
|---|---|---|
| `heroi.tipo.toml` | o tipo: os campos, com tipo, limite e padrão | você, à mão. O Ateliê nunca mexe nele |
| `heroi.fichas.toml` | as fichas desse tipo | você ou o Ateliê, que grava sempre do mesmo jeito |

### O tipo

```toml
[tipo]
formato = 1
nome = "Heróis"

[campos.nome]
nome = "Nome"
tipo = "texto"
ate = 40
padrao = ""

[campos.oficio]
nome = "Ofício"
tipo = "escolha"
opcoes = ["ferreira", "curandeiro", "batedora"]
padrao = "ferreira"

[campos.vida]
nome = "Vida"
tipo = "inteiro"
de = 1
ate = 9999
padrao = 100

[campos.ataque]
nome = "Ataque"
tipo = "inteiro"
de = 0
ate = 999
padrao = 10

[campos.arma]
nome = "Arma"
tipo = "ficha"
aponta = "item"

[campos.habilidades]
nome = "Habilidades"
tipo = "fichas"
aponta = "habilidade"
ate = 8
```

- `[tipo]` diz a versão do formato e o nome que aparece na janela. `sobre` é uma frase para quem lê, e pode faltar.
- Cada `[campos.NOME]` é um campo, e a ordem do arquivo é a ordem das colunas. `nome` é o título da coluna, e `sobre` pode faltar.
- Comentário, com `#`, vale em qualquer linha deste arquivo.

| `tipo` | O que guarda | O que o campo precisa dizer |
|---|---|---|
| `sim` | `true` ou `false` | `padrao` |
| `inteiro` | número sem casas | `de`, `ate` e `padrao` |
| `numero` | número com casas | `de`, `ate` e `padrao` |
| `texto` | texto | `ate`, quantas letras cabem, até 10000, e `padrao` |
| `escolha` | um dos textos de uma lista | `opcoes`, a lista, e `padrao` |
| `ficha` | o nome de uma ficha de outro tipo, ou `""` para nenhuma | `aponta`, o tipo dela |
| `fichas` | uma lista de nomes de fichas de outro tipo | `aponta` e `ate`, quantas cabem, até 1000 |

**Campo sem limite ou sem padrão é recusado.** Os limites de número vão de -1000000000 a 1000000000. `ficha` e `fichas` não têm `padrao`: começam
sem apontar para nada.

### As fichas

```toml
[fichas]
formato = 1

[lia]
nome = "Lia"
vida = 120
ataque = 14
arma = "espada-curta"
habilidades = ["corte"]

[tomas]
nome = "Tomás"
oficio = "curandeiro"
vida = 80
arma = "cajado-de-cedro"
habilidades = ["cura", "brasa"]
```

- `[fichas]` diz a versão do formato. Depois vem uma ficha por trecho, separadas por uma linha em branco.
- O que está entre colchetes é o nome fixo da ficha: minúsculas sem acento, algarismos, `-` e `_`, até 80 letras. É por ele que outra ficha aponta
  para esta. O nome que o jogador lê é um campo comum, como `nome`.
- Só aparece o campo que a ficha diz. O que falta vale o padrão do tipo: `lia` é `ferreira` sem escrever.
- O Ateliê grava as fichas pela ordem do nome e os campos pela ordem do tipo. Mudar um campo muda uma linha, e o `git diff` mostra só ela.
- Comentário só vale no começo do arquivo, antes de `[fichas]`. No meio das fichas ele se perderia ao gravar, e por isso é recusado.

Arquivo de um formato mais novo que o programa é recusado com um motivo só, sem tentar adivinhar.

### Um de cada tipo

```toml
# habilidade.fichas.toml
[brasa]
nome = "Brasa"
custo = 12
forca = 1.5
alvo = "todos os inimigos"

# item.fichas.toml
[pocao-pequena]
nome = "Poção pequena"
gasta = true
usa = "cura"

# heroi.fichas.toml
[tomas]
nome = "Tomás"
oficio = "curandeiro"
vida = 80
arma = "cajado-de-cedro"
habilidades = ["cura", "brasa"]

# inimigo.fichas.toml
[lobo-cinzento]
nome = "Lobo cinzento"
vida = 45
ataque = 9
habilidades = ["mordida"]
deixa = "pocao-pequena"
```

## O que é recusado

A leitura confere tudo, de todos os arquivos, antes de entregar qualquer ficha. Cada defeito diz o arquivo, a linha, a ficha, o campo e o motivo:

```
heroi.fichas.toml: linha 7, lia, sorte: o tipo heroi não tem este campo; tem nome, oficio, vida, ataque, arma, habilidades
heroi.fichas.toml: linha 7, lia, vida: é um número
heroi.fichas.toml: linha 7, lia, vida: 10000 passa do limite, que vai de 1 a 9999
heroi.fichas.toml: linha 12, lia: este nome já está na linha 5: dê outro a um dos dois, ou junte-os
heroi.fichas.toml: linha 9, lia, arma: não há a ficha machado em item
heroi.tipo.toml: linha 19, campos.vida, ate: falta o limite de cima: campo sem limite é recusado
```

Também é recusado: escolha fora da lista, texto comprido demais, lista com fichas demais, o mesmo campo duas vezes, linha que não se entende, arquivo
que não é UTF-8 ou que não se consegue ler, sobra de briga do git (`<<<<<<<`), fichas sem o arquivo do tipo e tipo que aponta para um tipo que não há.
Vêm os vinte primeiros defeitos e quantos faltam. Com um defeito que seja, nada abre: conserte o arquivo e abra de novo.

## Os comandos

São [comandos](comandos.md) como os da cena: têm limites, entram na mesma lista e se desfazem na mesma fila.

| Comando | Parâmetros | O que faz |
|---|---|---|
| `criar_ficha` | `tipo`, `nome` | cria uma ficha, com o padrão do tipo em cada campo |
| `apagar_ficha` | `tipo`, `nome` | tira uma ficha. Se outra aponta para ela, é recusado |
| `mudar_ficha` | `tipo`, `nome`, `campo` (`valor`) | dá um valor a um campo. Sem `valor`, o campo volta ao padrão |
| `nomear_ficha` | `tipo`, `nome`, `novo` | muda o nome fixo. Quem apontava para ela passa a apontar para o nome novo |
| `ver_fichas` | (`tipo`, `nome`, `desde`) | não muda nada. Mostra os tipos e os campos; com `tipo`, as fichas dele; com `nome`, uma só. Até 32 KiB por vez: se não cabe, a última linha diz com que `desde` seguir |

```
build/nucleo/fichas --fazer minha-pasta 'criar_ficha tipo="item" nome="anel-de-cobre"' 'mudar_ficha tipo="item" nome="anel-de-cobre" campo="preco" valor=35'
build/nucleo/fichas --arrumar minha-pasta      # grava as fichas escritas à mão como o Ateliê gravaria
```

Vários comandos de uma vez valem todos ou nenhum. A recusa diz o comando, a ficha, o campo e o motivo, e nada muda:

```
mudar_ficha: lia, vida: 120000 passa do limite, que vai de 1 a 9999
mudar_ficha: lia, arma: não há a ficha machado em item
apagar_ficha: espada-curta, lia, de heroi, aponta para ela em arma
nomear_ficha: novo: já há a ficha tomas em heroi
```

## Na janela

Com `--fichas PASTA`, ou com a pasta de um [projeto](projeto.md) que as tem em `fichas/`, a aba **Fichas** fica atrás da Vista. Os tipos ficam à esquerda, com quantas fichas cada um tem. À direita, cada ficha é uma
linha e cada campo é uma coluna; a primeira coluna é o nome fixo.

| Para | Faça |
|---|---|
| mudar um campo | clique na célula, escreva e aperte **Enter**. Clicar em outra célula também vale |
| desistir | **Esc** |
| trocar um sim ou não | clique na célula |
| apontar para outra ficha | escreva o nome fixo dela. Numa lista, separe com vírgulas |
| mudar o nome fixo | edite a primeira coluna |
| criar uma ficha | **+ Nova ficha**: ela nasce com o padrão, já aberta para você dar o nome |
| apagar uma ficha | o **×** no começo da linha |
| rolar | a roda do mouse, as setas, **PgUp** e **PgDn**. As setas para os lados trazem as colunas que não cabem |
| desfazer e refazer | **Ctrl+Z** e **Ctrl+Y**: a fila é a mesma da cena |

Cada célula chama o mesmo comando da tabela acima. Se ele é recusado, o motivo aparece no rodapé e a célula continua aberta, com o que você
escreveu, para consertar. Clicar fora da tabela, na vista ou na lista das peças, também manda o que estava na célula. Cada mudança aceita é gravada na hora, e só o arquivo que mudou.

Com a janela aberta, as fichas também podem mudar por fora: num editor de texto, ou por um agente. O que outro escreveu não se perde:

- o arquivo de um tipo que você não mexeu aqui fica como está;
- o de um tipo que mudou dos dois lados é recusado, e o motivo aparece no rodapé: `heroi.fichas.toml: mudou por fora, e nada foi gravado`. Nenhum
  arquivo é tocado, e **não gravado** fica à vista no rodapé enquanto a mudança não for para o disco: fechar a janela assim a perde. Desfaça a mudança daqui, ou abra as fichas de novo para partir do que está lá. Arquivo que sumiu ou apareceu também conta.

A janela não relê a pasta sozinha: o que mudou por fora só aparece ao abrir de novo. Por MCP e em `fichas --fazer` a regra é a mesma.

Numa célula cabem 2000 bytes, perto de duas mil letras. Ao chegar aí, o rodapé avisa: texto maior se escreve no arquivo.

Não é uma planilha: não há copiar e colar, ordenar, filtrar, procurar, nem editar o tipo. O tipo se edita no arquivo dele.

## Por MCP

`build/mcp/mcp` abre as fichas da pasta `fichas` do projeto, se ela existir, e o agente ganha os cinco comandos como ferramentas, além de
`gravar_fichas`, que grava na pasta e não vai junto de outros num `fazer`. `ver_fichas` é como ele lê. `desfazer`, `refazer` e `fazer` valem para as
fichas como para a cena. Veja [mcp.md](mcp.md).

## No script

Duas perguntas, em [Lua](scripts.md), leem as fichas sem mudar nada:

```lua
local vida = ficha("heroi", "lia", "vida")      -- 120; o padrão do tipo, se a ficha não diz; nil, se não há a ficha ou o campo
for _, nome in ipairs(fichas("inimigo")) do     -- os nomes fixos, em ordem
    dizer(nome .. " tem " .. ficha("inimigo", nome, "vida") .. " de vida")
end
```

Os cinco comandos também são funções do script, como todo comando. Gravar em disco, não: o script só mexe na memória.

## O teto

Duas mil fichas de cada um dos quatro tipos, oito mil ao todo, com heróis que apontam para itens e habilidades: **abrem em menos de meio segundo e
ocupam menos de 64 MB**. O teste `cards` gera essas fichas e confere os dois números a cada validação.

| O que | Medido | Teto |
|---|---|---|
| ler e conferir as oito mil fichas, 0,9 MB de texto | 17,3 ms | meio segundo |
| memória a mais com elas abertas | 9,3 MB | 64 MB |
| mil mudanças de campo, cada uma conferida | 3,8 ms | um segundo |
| montar e desenhar a tabela de duas mil fichas, por quadro | 0,15 ms | 4 ms |

Medido num processador de dezesseis threads, sem placa de vídeo. A janela monta e desenha só as linhas que aparecem: com duas mil fichas ou com duas,
o quadro custa o mesmo.

## No código

| Arquivo | O que faz |
|---|---|
| [cards.h](../nucleo/include/atelie/cards.h) | os tipos, as fichas, a leitura com os defeitos e a gravação. Não conhece janela |
| [commands.h](../nucleo/include/atelie/commands.h) | o editor guarda as fichas junto da cena, e o desfazer vale para as duas |
| [card_table.h](../editor/include/atelie/card_table.h) | a tabela: o que aparece, o toque, a célula aberta, e o desenho com o pincel. Também sem janela |

```cpp
Flaws flaws;
auto cards = Cards::load("fichas", flaws);                  // nada, se houver defeito; cada um está em `flaws`, com `say()`
Editor editor({}, nullptr, {}, std::move(*cards));
Answer a = editor.run("mudar_ficha", {{"tipo", "heroi"}, {"nome", "lia"}, {"campo", "vida"}, {"valor", 150}});
const Value* life = editor.cards().value("heroi", "lia", "vida");
editor.cards().save("fichas", flaws);                       // só os tipos que mudaram; recusa se outro escreveu no arquivo deles
```

## Testes

| Teste | O que confere | Precisa de |
|---|---|---|
| `cards` | o exemplo, dezenas de recusas com arquivo e linha, os comandos e o desfazer, cem comandos ao acaso, o arquivo mudado por fora, o teto, o programa `fichas` e este guia | nada |
| `card_table` | a tabela sem janela: escolher, abrir célula, escrever, recusa, criar, apagar, rolar, a recusa de gravar, e que só as linhas que aparecem vão para o pincel | nada |
| `mcp_client` | por MCP, de ponta a ponta: criar, mudar, campo errado recusado com o motivo, desfazer, gravar, arquivo mudado por fora e reabrir | Python |
| `editor_keyboard` | na janela, com a vista e a tabela lado a lado: só a que está em uso recebe as teclas, e a fila de desfazer é uma só | placa de vídeo e `Xvfb` |
| `editor_cards` | na janela, com mouse e teclado: o mesmo caminho, o arquivo no disco a cada mudança, e a roda em duas mil fichas | placa de vídeo e `Xvfb` |

Sem placa, os dois últimos rodam como `editor_keyboard-no-card` e `editor_cards-no-card`, na imitada pelo processador.

## Falta

- Editar o tipo pela janela ou por comando: hoje, só no arquivo. Ao tirar um campo do tipo, as fichas que o diziam passam a ser recusadas.
- Escolher numa lista ao editar uma `escolha` ou uma `ficha`: hoje se escreve o texto.
- Copiar e colar, ordenar, filtrar e procurar na tabela.
- Uma pasta por projeto: o servidor MCP e o [jogador](projeto.md#o-que-o-script-ganha) usam `fichas`, e a janela a que você disser.
- Reler a pasta com a janela ou o servidor abertos, e juntar o que mudou dos dois lados.
- O jogo pronto lê as fichas pelo script; ainda não há um jeito de empacotá-las com ele.
