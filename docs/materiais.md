# Modelos de fora e materiais

Um modelo feito em outro programa entra no projeto por um [comando](comandos.md), e o material dele pode ser trocado por um do projeto: um arquivo de
texto pequeno, que vai para o git.

```
build/nucleo/cena --fazer fase.cena.toml 'trazer arquivo="/baixados/mesa.glb" em=[2, 0, 0]'
build/nucleo/cena --fazer fase.cena.toml 'revestir peca="mesa-k3f9q" material="materiais/pedra.material.toml"'
build/modelos/modelos fase.cena.toml      # a cena, com cada peça no material que ela escolheu
```

Rode na pasta do projeto. Os dois são comandos como os outros: têm limites, desfazem e aparecem em `cena --comandos`. Script e agente os usam onde o
programa os ensinou ao editor, com `teach_models`. Hoje quem ensina é a ferramenta `cena`; a janela do editor e o servidor
[MCP](mcp.md), ainda não.

## Trazer

`trazer` confere o modelo, copia para a pasta do projeto e cria a peça que o mostra. A resposta é o número da peça.

| Parâmetro | O que é |
|---|---|
| `arquivo` | o `.glb` ou `.gltf`, onde ele estiver no disco: o caminho inteiro, ou a partir da pasta de onde o programa roda |
| `nome`, `numero`, `pai`, `em` | como em `criar`; sem `nome`, a peça fica com o do arquivo |
| `para` | a pasta do projeto em que ele entra; sem isto, `modelos` |

- O `.gltf` leva junto os arquivos de dados e as imagens que ficam ao lado dele, nas mesmas subpastas.
- A peça guarda `malha.arquivo`, o caminho do modelo a partir da pasta do projeto, e fica com o material que veio nele.
- O modelo que já está na pasta do projeto fica onde está, e o mesmo modelo trazido duas vezes não se copia de novo.
- Já há no projeto outro arquivo com esse nome? O comando recusa: nada é trocado sem você saber.
- Desfazer tira a peça. O arquivo fica na pasta, como qualquer outro do projeto, e refazer volta a apontar para ele.

### O que é recusado

O modelo é conferido inteiro antes de entrar. Se algo não serve, a resposta diz o arquivo e o motivo, a cena fica como estava e nada sobra na pasta,
nem quando o que falha é o comando seguinte do mesmo pedido.

```
trazer: /baixados/mesa.glb: não é um glTF 2.0 inteiro
trazer: /baixados/mesa.gltf: a imagem madeira.png falta, ou não é PNG nem JPEG
trazer: /baixados/mesa.gltf: a imagem ../madeira.png fica fora da pasta do modelo: ponha ao lado dele, com nome simples
trazer: /baixados/mesa.glb: o modelo aponta para dados que não existem: exporte de novo
trazer: /baixados/mesa.glb: pesa 1300 MB com o que vai ao lado dele, e o limite é 1024 MB
trazer: para: é uma pasta do projeto, como "modelos", sem .. nem barra no começo
```

| O que está errado | O que o comando diz |
|---|---|
| arquivo cortado, ou que não é glTF 2.0 | não é um glTF 2.0 inteiro |
| face que aponta para ponto que não existe, ou lista mais curta do que diz | o modelo aponta para dados que não existem |
| imagem de um material que falta, ou que não é PNG nem JPEG | a imagem, pelo nome |
| dados ou imagem fora da pasta do modelo, com `..` ou caminho inteiro | o arquivo que está fora |
| precisa de Draco, ou só tem imagem KTX2 ou WebP | o que falta ao Ateliê, e como exportar |
| pesa mais de 1 GB com o que vai junto | o peso e o limite |
| `para` que sai da pasta do projeto | como se escreve a pasta |

O limite de peso é de quem ensina o comando ao editor: `teach_models(editor, pasta, bytes)`, em [import.h](../nucleo/include/atelie/import.h). O que
o leitor de modelos abre está em [modelos.md](modelos.md#o-que-ele-lê).

## O material

Um material do projeto é um arquivo `NOME.material.toml`. É [TOML](https://toml.io/pt/), como a [cena](formato-da-cena.md), e se escreve à mão:

```toml
# pedra do pátio
[material]
formato = 1
nome = "Pedra clara"
cor = [0.6, 0.58, 0.52]
aspereza = 0.9
metal = 0
imagem.cor = "materiais/pedra-cor.png"
imagem.relevo = "materiais/pedra-relevo.png"
relevo = 1.5
```

| Campo | Limite | O que é |
|---|---|---|
| `formato` | `1` | a versão deste formato. Material de um Ateliê mais novo é recusado com um motivo só |
| `cor` | três números de 0 a 1 | vermelho, verde e azul. Um quarto número diz o quanto é opaco, e serve ao `recorte` |
| `aspereza` | 0 a 1 | 0 é espelho, 1 é fosco |
| `metal` | 0 a 1 | 0 é pedra, madeira, pano; 1 é metal |
| `nome` | texto | como a pessoa chama o material |
| `relevo` | 0 a 10 | a força de `imagem.relevo`; sem isto, 1 |
| `brilho` | três números de 0 a 1000 | a luz que ele mesmo dá; sem isto, nenhuma |
| `recorte` | 0 a 1 | some onde a imagem da cor é mais transparente que isto, como folha e grade; sem isto, não recorta |
| `dois_lados` | `true` ou `false` | aparece também de costas; sem isto, não |
| `imagem.cor` | uma imagem | multiplica a `cor` |
| `imagem.superficie` | uma imagem | o verde multiplica a `aspereza`, e o azul, o `metal`, como no glTF |
| `imagem.relevo` | uma imagem | o mapa de normais |
| `imagem.brilho` | uma imagem | multiplica o `brilho` |

`formato`, `cor`, `aspereza` e `metal` são obrigatórios. Os números da cor e do brilho são os da luz, como no glTF, e não os da tela: metade da luz é
`0.5`, que na tela aparece mais claro que o cinza do meio.

Cada imagem é o caminho a partir da pasta do projeto, sem `..` nem barra no começo, com até 8192 pontos de lado. Serve PNG e
JPEG, de até 64 MB, e também o arquivo de pintura, `.kra`, `.ora` ou `.psd`: salvou no programa, [a cena mostra](textura-viva.md). Ela assenta na peça pelo mapa
que veio no modelo (o UV); num modelo sem mapa, a peça inteira fica com a cor do primeiro ponto da imagem.

Material estragado é recusado com a linha, o campo e o que fazer, e campo que o Ateliê não conhece também:

```
materiais/pedra.material.toml: linha 6, aspereza: é um número de 0 a 1
materiais/pedra.material.toml: imagem.cor: não há materiais/pedra-cor.png na pasta do projeto, ou está vazia
```

Comentário pode: o programa lê este arquivo e não o regrava.

## Revestir

`revestir` dá um material do projeto a uma peça que mostra um modelo.

| Parâmetro | O que é |
|---|---|
| `peca` | a peça; serve a de dentro de uma [peça pronta](pecas-prontas.md), como `porta/trinco` |
| `material` | o arquivo do material, a partir da pasta do projeto. Sem isto, o comando tira a escolha, e volta o que havia antes |
| `parte` | só uma parte do modelo: o número dela, contado de 1, ou o nome do material que veio nela. Sem isto, o modelo inteiro |

As partes de um modelo são os materiais que vieram nele, na ordem do arquivo, e mais uma no fim, `sem material`, se algum trecho veio sem nenhum.
O [resumo](resumos.md) do modelo as lista em `nomes_dos_materiais`, e o próprio comando as diz quando a parte não existe:

```
revestir: parte: "Gaveta" não é parte de modelos/mesa.glb, que tem 1 "Tampo", 2 "Pés"
```

Na cena, cada escolha é um campo, numa linha:

```toml
[mesa]
malha.arquivo = "modelos/mesa.glb"
material.arquivo = "materiais/pedra.material.toml"
material.parte_2 = "materiais/ferro.material.toml"
```

`material.arquivo` vale para o modelo inteiro, e `material.parte_2`, só para a segunda parte, que passa na frente. A parte sem escolha nenhuma fica
com o material que veio no modelo. O material é conferido na hora do comando, com as imagens dele.

## Como aparece

`build/modelos/modelos fase.cena.toml` desenha cada peça com o material que ela escolheu. Num programa seu:

```cpp
#include "atelie/material.h"
#include "atelie/model.h"

std::string why;
auto mesh = load_mesh(folder + "/" + piece.text("malha.arquivo"), why);
if (mesh && dress(*mesh, piece, folder, why)) add_levels(*mesh), models.add(*mesh);   // `folder` é a pasta do projeto
```

`dress` troca na malha os materiais das partes que a peça escolheu e traz as imagens deles. Duas peças com o mesmo `dressing(piece)` usam a mesma
malha: suba uma vez só.

## O que ainda não faz

- **Na janela do editor:** ela não oferece trazer nem revestir, e a vista desenha cada modelo com o material que veio nele, mesmo que a peça tenha
  escolhido outro.
- **Pelo MCP:** `trazer` e `revestir` não aparecem na lista de ferramentas. A [foto](mcp.md#a-foto) já mostra o material escolhido.
- **Material repetido pesa:** cada combinação de modelo e materiais sobe inteira para a placa, com os pontos de novo.
- **Parte pelo número:** se o modelo for exportado de novo com os materiais em outra ordem, `material.parte_2` passa a valer para outra parte.
- **Assentar a imagem:** não há escala nem giro da imagem no material; vale o mapa do modelo.
- **Vidro:** como nos [modelos](modelos.md#o-que-ainda-não-faz), transparência é recorte.
- **Pedir o sim:** `trazer` lê um arquivo de fora da pasta do projeto. Quando quem manda é um agente, pedir o sim da pessoa é da tarefa 4.9.
- **Modelo trazido não atualiza sozinho:** mudou o arquivo de fora, traga de novo com outro nome, ou troque o arquivo na pasta do projeto.
