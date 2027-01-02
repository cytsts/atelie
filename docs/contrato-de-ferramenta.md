# Contrato de ferramenta

Uma ferramenta faz uma peça a partir de medidas: uma parede, uma escada, uma árvore. O contrato é um arquivo de texto ao lado do script dela, que
se chama `NOME.ferramenta.toml` e diz o nome, o que ela faz, o script que roda e cada medida, com limite e padrão. É [TOML](https://toml.io/pt/), como a
[cena](formato-da-cena.md): qualquer linguagem lê.

Dele saem os controles, o catálogo e a conferência dos valores antes de o script rodar. Quem não diz o limite de uma medida é recusado. Ele
também diz o que a [peça pronta](#a-peça) promete.

```toml
[ferramenta]
formato = 1
nome = "Parede com porta"
faz = "Levanta uma parede reta, com ou sem o vão de uma porta."
script = "parede.py"

[medidas.largura]
nome = "Largura"
tipo = "metros"
de = 1
ate = 12
padrao = 4
passo = 0.25

[medidas.porta]
tipo = "sim"
padrao = true

[medidas.material]
tipo = "escolha"
opcoes = ["pedra", "tijolo", "taipa"]
padrao = "pedra"
```

O [exemplo inteiro](../testes/nucleo/parede.ferramenta.toml) tem uma medida de cada tipo.

## A ferramenta

| Campo | O que é |
|---|---|
| `formato` | a versão deste formato: `1`. Contrato de um Ateliê mais novo é recusado com um motivo só; quando ela sobe, está em [formatos.md](formatos.md) |
| `nome` | como a pessoa vê a ferramenta |
| `faz` | o que ela faz, numa frase |
| `script` | o script que ela roda: o caminho a partir da pasta do contrato, sem `..` nem barra no começo |

Os quatro são obrigatórios.

## Medidas

Cada medida começa por `[medidas.nome]`. O nome é como o script a recebe: minúsculas sem acento, algarismos e `_`, começado por letra, com até 40
letras. A ordem do arquivo é a ordem dos controles. Uma ferramenta pode não ter medida nenhuma.

| Campo | O que é |
|---|---|
| `tipo` | um dos seis da tabela de baixo |
| `de`, `ate` | o limite, com os dois valendo; `de` é menor que `ate` |
| `padrao` | o valor com que a medida começa, dentro do limite |
| `passo` | de quanto em quanto o controle anda; pode faltar |
| `opcoes` | só na escolha: a lista de textos de onde se escolhe |
| `nome` | como a pessoa vê a medida; se falta, vale o da tabela |
| `sobre` | uma frase sobre o que ela muda; pode faltar |

| `tipo` | O valor | O limite |
|---|---|---|
| `sim` | `true` ou `false` | é do tipo; `de`, `ate` e `passo` não valem |
| `inteiro` | número sem casas | `de` e `ate`, também inteiros |
| `numero` | número sem unidade | `de` e `ate` |
| `metros` | comprimento, em metros | `de` e `ate` |
| `graus` | ângulo, em graus | `de` e `ate` |
| `escolha` | um dos textos de `opcoes` | a lista; `de`, `ate` e `passo` não valem |

Nenhum limite passa de um milhão, para cima ou para baixo: é o mesmo teto dos campos da [cena](comandos.md#limites).

## A peça

A tabela `[peca]` diz o que a peça pronta promete. Quem cobra é a [conferência de peça](conferencia-de-peca.md), depois que o script roda. A tabela
pode faltar, e cada campo dela também: vale o padrão, que é o que menos promete.

```toml
[peca]
fechada = true
grade = [0.5, 0, 0.5]
uv_de_0_a_1 = true
```

| Campo | O que é | Padrão |
|---|---|---|
| `fechada` | a peça não tem aresta de borda. Com `false`, a borda é abertura de propósito | `false` |
| `grade` | o passo da grade em que a peça encaixa, em metros: um número para os três eixos, ou `[x, y, z]`, com zero no eixo livre | sem grade |
| `folga_da_grade` | quanto a caixa e os pontos de borda podem fugir da grade, em metros; menos da metade do menor passo | `0.0001` |
| `uv_de_0_a_1` | todo UV fica de 0 a 1. Com `false`, a imagem pode se repetir | `false` |
| `folga_entre_rodadas` | quanto duas rodadas com as mesmas medidas podem diferir, de 0 a 1. Zero é igual bit a bit | `0` |

## O que é recusado

O contrato com defeito não é lido pela metade: nada dele vale, e cada defeito vem com a linha, a tabela, o campo e o que fazer. Primeiro os de escrita,
todos juntos; sem eles, os de conteúdo.

- medida sem `de`, sem `ate` ou, na escolha, sem `opcoes`;
- medida sem `padrao`, ou com o padrão fora do limite;
- tipo ou campo que não existe, como `até` com acento;
- `inteiro` com limite, padrão ou passo quebrado;
- script que sai da pasta do contrato;
- a mesma tabela ou o mesmo campo duas vezes;
- em `[peca]`, campo que não existe, grade sem nenhum passo maior que zero, e folga sem grade ou que não cabe nela.

Comentário vale em linha própria e depois de um valor; dentro de uma lista, não. Do TOML, não cabe o mesmo que
[não cabe na cena](formato-da-cena.md#do-toml-o-que-não-cabe), com uma diferença: a medida é uma tabela dentro de outra, `[medidas.nome]`, e é a única que vale.
As tabelas são três: `[ferramenta]`, `[medidas.nome]` e `[peca]`.

## Conferir e preencher

```
build/nucleo/ferramenta parede.ferramenta.toml
build/nucleo/ferramenta parede.ferramenta.toml largura=5.5 porta=false 'material="taipa"'
```

Sem valores, o programa diz o que entendeu: o que ela faz, o que a peça promete e, em cada linha que é TOML, a medida, o valor com que ela vai e,
no comentário, o limite.

```
parede.ferramenta.toml: certa, "Parede com porta", roda "parede.py", 3 medidas
# "Levanta uma parede reta, com ou sem o vão de uma porta."
# a peça sai aberta, sem grade, UV livre, duas rodadas iguais bit a bit
largura = 4  # metros, de 1 a 12, de 0.25 em 0.25
porta = true  # sim
material = "pedra"  # escolha, uma de ["pedra", "tijolo", "taipa"]
```

Com `medida=valor`, escrito como no arquivo, diz com que valores a ferramenta rodaria: os que você deu e, no resto, o padrão. Valor que não serve
é recusado, e nenhum é devolvido. Um contrato sem o `ate` da largura, um valor fora do limite e uma medida que não existe:

```
parede.ferramenta.toml: linha 7, medidas.largura, ate: falta o limite de cima: medida sem limite é recusada
parede.ferramenta.toml: largura: 20 passa do limite, que vai de 1 a 12
parede.ferramenta.toml: espessura: a ferramenta não tem esta medida
```

O programa sai com 0 quando aceita, 1 quando recusa e 2 quando foi chamado errado.

## No código

Está em `atelie/tool.h`, no núcleo, e não precisa de janela nem de placa de vídeo.

```cpp
atelie::Flaws flaws;
const auto tool = atelie::Tool::load("parede.ferramenta.toml", flaws);   // nada, se tem defeito: leia `flaws`
const auto values = tool->fill({{"largura", 5.5}}, flaws);              // todas as medidas, com o padrão nas que faltam
const atelie::Promise& promise = tool->promise;                          // o que a peça promete: fechada, grade, UV e folgas
```

## O que ainda não faz

- Não roda o script nem confere se ele existe: quem roda é o [programa ao lado](programa-ao-lado.md), com as medidas que `fill` devolve. Os
  controles são da tarefa 6.4.
- Não confere a peça: quem cobra o que `[peca]` promete é a [conferência](conferencia-de-peca.md).
- `passo` é só para o controle: um valor fora do passo, mas dentro do limite, é aceito.
- Não grava contrato: quem cria ferramentas é a tarefa 6.7.
