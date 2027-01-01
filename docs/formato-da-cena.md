# Formato da cena

Uma cena é um arquivo de texto que acaba em `.cena.toml`. O mesmo formato serve a 2D e a 3D. É [TOML](https://toml.io/pt/): qualquer linguagem lê, o
git mostra o que mudou e uma IA entende sem programa nenhum.

```toml
[cena]
formato = 1
tipo = "3d"
nome = "Pátio"
sol.altura = 35

[mesa]
nome = "Mesa de pedra"
lugar.em = [2, -1.25, 0]
lugar.giro = [0, 0, 45]
malha.arquivo = "modelos/mesa.glb"

[vaso]
nome = "Vaso em cima da mesa"
pai = "mesa"
lugar.em = [0.3, 0, 0.75]
lugar.escala = 1.5
malha.arquivo = "modelos/vaso.glb"
```

Há um exemplo [em 2D](../testes/nucleo/praca.cena.toml) e um [em 3D](../testes/nucleo/patio.cena.toml).

`formato` é a versão do arquivo. Só sobe quando uma mudança quebra as cenas que já existem, e o Ateliê novo continua abrindo as antigas:
[formatos.md](formatos.md).

## Peças

Cada peça começa pelo **número fixo** dela, entre colchetes. Ele não muda quando o nome muda, e é por ele que as outras a chamam. O Ateliê faz um a
partir do nome, como `arvore-grande-k3f9q`: duas pessoas criam peças em ramos diferentes e o git junta sem briga. À mão, pode ser qualquer um com
minúsculas sem acento, algarismos, `-` e `_`, começado por letra. `cena` é a própria cena.

| Campo | O que é |
|---|---|
| `nome` | como a pessoa a chama; pode repetir e ter acento |
| `pai` | a peça em que ela está; anda e gira junto. Sem pai, fica direto na cena |
| `nota` | um recado para quem abrir a cena |
| `parte.campo` | todo o resto: `lugar.em`, `imagem.arquivo`, `vida.maxima` |

O valor é `true` ou `false`, um número, um texto entre aspas duplas, uma lista de números ou uma lista de textos. A cena aceita e guarda partes que
este programa não conhece: o jogo inventa as dele.

## Peça pronta

Uma peça com `cena.arquivo` recebe outra cena, e `["porta/trinco"]` guarda o que o trinco desta porta tem de diferente. Está em
[pecas-prontas.md](pecas-prontas.md).

## Lugar

Com `cena.arquivo`, é o que a cena já entende. Campo que falta fica em zero, e a escala em um.

| Campo | Em 2D | Em 3D |
|---|---|---|
| `lugar.em` | `[x, y]`, em pontos, com y para baixo | `[x, y, z]`, em metros, com z para cima |
| `lugar.giro` | graus; positivo gira de x para y | `[x, y, z]` em graus, nessa ordem, como o "XYZ" do Blender |
| `lugar.escala` | um número, ou `[x, y]` | um número, ou `[x, y, z]` |

Quem para quem anda se diz, em 3D, com `colisao.forma` e `colisao.medida`, em [fisica.md](fisica.md#a-cena-vira-colisão); em 2D, com `corpo.tipo`, em
[fisica-na-cena.md](fisica-na-cena.md). O modelo que a peça mostra é `malha.arquivo`, e o material que ela escolheu, `material.arquivo`:
[materiais.md](materiais.md).

Tudo é medido a partir do pai. Uma cena 3D pode ter imagem, e uma 2D pode ter malha: o que muda é só como se mede.

Giro de 90 em 90 graus sai exato: os eixos só trocam de lugar e de sinal, sem seno nem cosseno. É o que deixa dois módulos encostados sem fresta.

## Grade e pontos de encaixe

| Campo | Onde | O que é |
|---|---|---|
| `grade.passo` | em `[cena]` | de quanto em quanto a peça para ao ser arrastada, em metros (em 2D, em pontos). Sem ele, 0,5 m em 3D e solta em 2D; 0 solta |
| `grade.giro` | em `[cena]` | o passo do giro, em graus. Sem ele, 15; 0 solta |
| `encaixe.<nome>` | numa peça | um ponto por onde ela se liga às outras: `[x, y, z, dx, dy, dz]`, o lugar e para onde aponta, a partir da peça. Em 2D, `[x, y, dx, dy]` |

São campos como os outros: o arquivo os guarda e devolve iguais, e a versão do formato não mudou por eles. Quem os lê é o editor, ao
[montar a cena](montar.md): ponto com a lista errada, ou que não aponta para lugar nenhum, não gruda, e o resto vale.

Ao [jogar no lugar](jogar.md#o-que-roda), a cena também diz `script.arquivo`, `jogo.heroi`, `corpo.solto` e `corpo.massa`.

## O que o programa garante

- **Gravar, ler e gravar de novo dá o mesmo arquivo.** As peças vão em ordem de número, os campos em ordem de letra e os números na forma mais curta.
- **Mudar um campo de uma peça muda uma linha.** Tirar ou pôr uma peça só mexe nas linhas dela.
- Cena com defeito não se grava, e a que estava no disco fica.
- Arquivo estragado é recusado com a linha, a peça, o campo e o que fazer. Primeiro vêm os de escrita, todos juntos;
  sem eles, os de conteúdo, como um pai que não existe.

O que se perde: a ordem e os espaços de quem escreveu à mão. Comentário só no topo do arquivo; no meio é recusado, para não sumir calado. Use `nota`.

## Conferir e arrumar

```
build/nucleo/cena fase.cena.toml               # confere e diz cada defeito
build/nucleo/cena --arrumar fase.cena.toml     # e grava como o Ateliê gravaria
build/nucleo/cena --fazer fase.cena.toml ...   # muda por comandos
```

```
fase.cena.toml: linha 5, mesa, lugar.em: numa cena 3D pede uma lista de 3 números
fase.cena.toml: linha 6, mesa, pai: não há peça sala
```

## Do TOML, o que não cabe

Tabela dentro de tabela, lista dentro de lista, data, texto entre aspas simples ou de várias linhas, número com `_`, em hexadecimal, `inf` e `nan`.

## O que ainda não faz

O arquivo aceita qualquer campo; o limite de cada um vale nos [comandos](comandos.md). Quem desenha as 2D é o [jogador](projeto.md), que diz lá os campos que entende; o editor já mostra
as 3D, para [montar](montar.md).
