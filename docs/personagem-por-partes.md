# Personagem 2D por partes

Um arquivo de pintura, com as camadas nomeadas por uma convenção, vira um guarda-roupa: cada parte do personagem tem opções que se trocam e mudam
de cor, e de uma receita em texto sai a folha de quadros nas quatro direções, pronta para a [animação em quadros](animacao-em-quadros.md). Antes de
montar, o programa confere que nenhuma parte se solta em nenhum quadro. É só conta com pontos de imagem, em número inteiro, sem placa de vídeo: a
mesma receita dá a mesma folha, bit a bit, em qualquer máquina. Por enquanto no Linux.

![Dois personagens saídos do mesmo arquivo de pintura, andando nas quatro direções](imagens/personagens.png)

```
build/personagens/personagens --boneco pasta             # grava o boneco de exemplo: boneco.ora e duas receitas
build/nucleo/personagem pasta/ruiva.personagem.toml      # monta pasta/ruiva.png e pasta/ruiva.quadros.toml, e diz o que gravou
build/nucleo/personagem pasta/guarda.personagem.toml pasta/soldado.png    # com outro nome; a pasta tem de existir
build/nucleo/personagem --conferir pasta/boneco.ora      # diz as partes e as opções, e confere todas as opções com todas
build/personagens/personagens                            # os dois andando, na janela
```

O boneco é feito por código, em [doll.cpp](../exemplos/personagens/doll.cpp): quatro partes, de duas ou três opções, em quatro quadros por direção.
Nada foi baixado.

## A convenção das camadas

O arquivo é um `.ora` (OpenRaster), que o Krita e o GIMP abrem e gravam. O nome de cada camada, junto com o dos grupos em que ela está, diz o que
ela é:

```
parte/opcao/direcao/quadro        cabelo/curto/baixo/1
```

Tanto faz escrever o nome inteiro numa camada solta ou montar grupos: o grupo `cabelo`, dentro dele o grupo `curto`, dentro o grupo `baixo`, e nele
a camada `1`. O programa junta os nomes com `/`, do grupo de fora para a camada.

| Nome | O que vale |
|---|---|
| `parte`, `opcao` | só minúsculas sem acento, algarismos, `-` e `_`, começando por letra |
| `direcao` | `baixo`, `esquerda`, `direita` ou `cima`: para onde o personagem olha. `baixo` é de frente para quem joga |
| `quadro` | um número de 1 a 16. Toda opção traz todos os quadros, de 1 até o maior do arquivo, em todas as direções |

- **O quadro tem o tamanho da imagem.** Todos os quadros de todas as direções são pintados no mesmo lugar, um por camada; quem os espalha na folha
  é o programa. O lado vai até 256 pontos.
- **A direita pode faltar.** A opção que não traz nenhuma camada de `direita` ganha a `esquerda` espelhada, quadro a quadro. Isso é por opção: uma
  pode ser pintada e as outras espelhadas. O `--conferir` diz quais são espelhadas. Se o personagem não é simétrico, como o que leva a espada numa
  mão, pinte a direita.
- **Quem fica por cima é a ordem das camadas**, como no programa de pintura. Ponha o cabelo acima da cabeça, e a cabeça acima do corpo.
- **Camadas a mais num quadro:** o que vier depois do quarto nome é juntado ao quadro, na ordem: `cabelo/curto/baixo/1/sombra` e
  `cabelo/curto/baixo/1/linha` formam um quadro só. Serve para o grupo `1` com várias camadas dentro.
- **Camada escondida entra.** Para pintar, é preciso esconder as opções que não se está vendo; o olho da camada não muda nada.
- **O que não segue a convenção fica de fora:** a camada com menos de quatro nomes, como `rascunho` ou `referencia/foto`, é ignorada, e o
  `--conferir` diz quantas foram. Com quatro nomes e um deles errado, é recusada, para o erro de digitação não sumir calado.
- **Só a mistura normal.** Camada com outra mistura, como multiplicar, ou dentro de um grupo com outra, é recusada. A opacidade da camada e
  a dos grupos vale.
- A parte que muda de cor é pintada numa cor só, com o claro e escuro dela. Veja [a troca de cor](#a-troca-de-cor).

### A âncora: quem segura quem

Para o programa conferir que a cabeça não se solta do corpo, o arquivo diz onde ela se prende. É uma camada a mais por quadro, no lugar da opção,
com `@` e o nome da parte que segura:

```
cabeca/@corpo/baixo/1             a cabeça se prende ao corpo; os pontos pintados marcam o encaixe
```

Pinte nela, de qualquer cor, um retângulo sobre o lugar em que as duas partes se encontram: o pescoço, a cintura, a raiz do cabelo. A âncora não é
desenhada na folha. Ela vale para todas as opções da parte.

- O encaixe é a caixa dos pontos pintados. Tem de ficar dentro do quadro e pegar pontos das duas partes.
- **Se o corpo sobe e desce ao andar, a âncora sobe e desce junto:** copie a do quadro 1 e mova com o corpo. Ela tem o mesmo tamanho em todos os
  quadros de uma direção.
- Dentro do encaixe, as duas partes são rígidas: aparecem em todos os quadros como no primeiro. Fora dele, cada uma se mexe como quiser.
- Uma âncora por parte. A parte sem âncora não se prende a ninguém, como o corpo. As partes não se prendem em roda.
- A âncora também pode faltar na `direita`, e é espelhada junto.

## A receita

Um personagem é um texto pequeno, que acaba em `.personagem.toml`, no jeito do [arquivo de cena](formato-da-cena.md):

```toml
# SPDX-License-Identifier: MIT
[personagem]
formato = 1
arquivo = "boneco.ora"
anda.tempo = 0.2
anda.passo = [2, 4]

[partes]
corpo = "largo"
roupa = "colete"
cabeca = "quadrada"
cabelo = "moicano"

[cores]
roupa = "#6c3483"      # roxo
cabelo = "#f1c40f"
```

| Campo | Onde | O que é |
|---|---|---|
| `formato` | personagem | a [versão do formato](formatos.md): hoje, 1. Receita de versão mais nova é recusada, dizendo isso |
| `arquivo` | personagem | o arquivo de pintura, a partir da pasta da receita e sem sair dela |
| `anda.tempo` | personagem | os segundos de cada quadro de quem anda: maior que zero, até 10. Sem ele, 0,15 |
| `anda.passo` | personagem | os quadros em que o pé bate no chão, contados do 1: neles a animação dá o aviso `passo`. Sem ele, os pares; `[]`, nenhum |
| `parte = "opcao"` | partes | a opção de cada parte. A parte que não aparece não entra no personagem, como quem anda sem chapéu |
| `parte = "#rrggbb"` | cores | a cor para onde a parte vai. Sem a linha, ela sai como foi pintada |

Comentário pode vir em linha própria ou depois de um valor: o programa só lê a receita, nunca a regrava. Defeito de escrita é recusado com a linha;
o que a receita pede e o arquivo não tem, com o nome e a lista do que há:

```
linha 14, cores, roupa: é a cor para onde a parte vai, como "#6b3f1d": # e seis algarismos de 0 a f
partes, cabelo: a parte não tem a opção "trancas": ela tem curto, longo, moicano
partes, cabelo: se prende a cabeca, que a receita não traz: escolha uma opção de cabeca, ou tire esta parte
```

## O que sai

- **A folha:** um PNG com quatro linhas, na ordem `baixo`, `esquerda`, `direita`, `cima`, e um quadro por coluna. Cada quadro tem o tamanho da
  imagem do arquivo de pintura; fora das partes, é transparente.
- **As animações:** ao lado, no mesmo nome com `.quadros.toml`: `para-baixo`, `anda-baixo` e as das outras três direções. `para-` é o primeiro
  quadro da direção; `anda-` são todos, na ordem, com o tempo e o aviso `passo` da receita. É o arquivo que `load_frames` abre e o `FramePlayer`
  toca, sem mais nada.
- **Rodar duas vezes dá os mesmos bytes**, no PNG e no texto. Nada de data, de nome de máquina nem de ordem que mude.

No programa, a folha é montada direto na memória, sem passar por arquivo:

```cpp
#include "atelie/character.h"                                     // no CMake: atelie::core

Flaws flaws;
auto parts = load_parts("arte/boneco.ora", flaws);                // vazio se não deu: cada defeito em `say()`
auto recipe = load_recipe("arte/guarda.personagem.toml", flaws);
auto sheet = build_character(*parts, *recipe, flaws);             // vazio se a receita pede o que não há, ou se uma parte se solta
int image = on_gpu.add(sheet->image, Filter::Point);              // a folha, para as imagens 2D
player.sheet = &sheet->frames, player.play("anda-esquerda");      // e as animações, para quem toca

recipe->options["cabelo"] = "curto", recipe->colors["roupa"] = {200, 40, 40};   // trocar de roupa é montar outra folha
save_character(*sheet, "arte/guarda.png", flaws);                 // grava o PNG e o .quadros.toml ao lado
```

O exemplo inteiro é [exemplos/personagens](../exemplos/personagens/main.cpp): duas receitas, um arquivo, oito `FramePlayer`.

## A troca de cor

A parte é pintada numa cor de base, com as sombras e os brilhos dela. A receita diz para onde essa cor vai, e o claro e escuro fica:

1. O claro de um ponto é `(54 r + 183 g + 19 b + 128) / 256`, de 0 a 255, em número inteiro.
2. A **cor de base** é a cor mais usada nos pontos opacos da opção, em todos os quadros. No empate, a de menor número `r g b`.
3. O ponto com o claro da cor de base vira **exatamente** a cor da receita.
4. O ponto mais escuro vai da cor da receita para o preto, na proporção: cada canal é `cor × claro / base`.
5. O ponto mais claro vai dela para o branco: cada canal é `cor + (255 − cor) × (claro − base) / (255 − base)`.

Toda divisão é arredondada para o inteiro mais perto, com o meio para cima. A transparência do ponto não muda. O que se perde: o matiz. O olho
pintado de preto numa cabeça que muda de cor vira uma sombra da cor nova; o que não deve mudar de cor vai em outra parte, sem linha em `[cores]`.

A mistura de uma camada sobre a outra é a normal, com a transparência solta das cores, feita exata e arredondada só no fim. Com `a` sendo o alfa do
ponto de cima vezes a opacidade da camada, de 0 a 255:

```
resto = alfa de baixo × (255 − a)          todo = a × 255 + resto
cor   = (cor de cima × a × 255 + cor de baixo × resto) / todo
alfa  = todo / 255
```

## As partes não se soltam

Antes de montar, cada parte escolhida é conferida contra quem a segura, em todo quadro de toda direção. O quadro é recusado pelo primeiro destes
motivos, e a mensagem diz a parte, a opção, a direção e o quadro:

| Motivo | Quando | A mensagem |
|---|---|---|
| sai do quadro | um ponto da parte cai fora da imagem, e a borda o cortaria | `cabelo, moicano/cima/1: sai do quadro: a borda corta 8 pontos dela` |
| solta | nenhum ponto da parte é vizinho, por lado ou por canto, de um ponto de quem a segura | `cabeca, redonda/baixo/2: solta: nenhum ponto dela encosta em corpo (opção magro)` |
| deslocada | dentro do encaixe, a parte não aparece como no quadro 1 da direção | `roupa, colete/baixo/3: deslocada em relação a corpo: 2 pontos para a direita e 1 ponto para baixo` |
| o encaixe mudou | dentro do encaixe, é quem segura que não aparece como no quadro 1 | `cabeca, redonda/cima/3: o encaixe mudou: nele, corpo (opção magro) não está como no quadro 1; …` |

Ponto da parte é o de alfa, com a opacidade da camada, de 128 para cima; a cor não entra na conta. O deslocamento é dito em pontos quando é de até
três para cada lado; além disso, a mensagem diz só que a parte não aparece como no quadro 1. Quando as duas partes andaram juntas e a âncora ficou,
a mensagem é outra: `a âncora @corpo ficou para trás: as duas partes estão 1 ponto para baixo em relação a ela; mova a âncora junto`.

`personagem RECEITA` confere as opções da receita. `personagem --conferir ARQUIVO.ora` confere todas as opções de cada parte com todas as de quem a
segura: se passa, qualquer receita do arquivo passa. A parte sem âncora não é conferida como parte presa, e o `--conferir` a lista em
`sem âncora, não conferidas`. A que segura as outras, como o corpo, está sempre ali, e é conferida contra cada uma que se prende a ela; se aparecer
mais alguma, que não segura ninguém, ela só é conferida contra a borda: veja se não faltou a âncora dela.

Também são recusados, com o nome da camada ou da parte: a direção que falta, a opção com quadros a menos, a âncora vazia, fora do quadro ou que muda
de tamanho, e a parte presa a outra que não existe.

O que a conferência **não** vê: o desenho feio. A cabeça encostada no ombro, em vez do pescoço, passa se a âncora foi pintada ali.

## Os tetos e o tempo

| Teto | Quanto | Onde |
|---|---|---|
| lado do quadro | 256 pontos | `character_side` |
| quadros por direção | 16 | `character_frames` |
| partes num arquivo | 16 | `character_parts` |
| opções de uma parte | 32 | `character_options` |
| camadas num arquivo | 4096 | `painting_layers` |
| pontos de todas as camadas, somados | 8192 × 8192 | `painting_points` |
| PNG de todas as camadas, somados, fora do zip | 256 MB | `painting_bytes` |
| blocos do deflate em tudo o que se abre, somados | 1 048 576 | `painting_blocks` |

Com o teto de lado e de quadros, a maior folha tem 4096 × 1024 pontos. Passar de um teto é recusado com o motivo; não há aviso antes dele.

Medido em 01/01/2027, num Ryzen 7 5700G, num núcleo só, do arquivo no disco ao PNG pronto. É o melhor de três voltas, com arquivos de mentira em
que cada parte ocupa quase o quadro inteiro, o pior caso:

| Arquivo | Camadas | Abrir o `.ora` | Entender | Conferir e montar | Gravar o PNG | Tudo |
|---|---|---|---|---|---|---|
| pequeno: 4 partes de 3 opções, quadro de 32, 4 quadros | 180 | 1,6 ms | 0,2 ms | 1,6 ms | 0,5 ms | 4 ms |
| comum: 6 partes de 4 opções, quadro de 64, 8 quadros | 696 | 18 ms | 2 ms | 25 ms | 3 ms | 47 ms |
| grande: 8 partes de 8 opções, quadro de 96, 8 quadros | 1704 | 114 ms | 6 ms | 84 ms | 8 ms | 0,2 s |
| no teto do quadro: 16 partes de uma opção, quadro de 256, 16 quadros | 1488 | 453 ms | 172 ms | 2,5 s | 94 ms | 3,2 s |

Abrir cresce com o número de camadas do arquivo, mesmo as que a receita não usa: todas são lidas. Conferir e montar cresce com as partes
escolhidas, os quadros e a área do quadro. O teste `characters` recusa o arquivo pequeno que passe de meio segundo. Trocar de roupa no meio do jogo
cabe num quadro de tela com arquivo pequeno; com arquivo grande, monte as folhas ao carregar.

## Ler as camadas de um arquivo

Quem quiser as camadas para outra coisa tem `load_layers`, de [painting.h](../motor/include/atelie/painting.h): o nome com os grupos, o lugar, a
opacidade já multiplicada pela dos grupos, se aparece, a mistura e os pontos, da camada de baixo para a de cima.

```
build/motor/atelie_painting --camadas boneco.ora          # uma linha por camada
build/motor/atelie_painting --camadas boneco.ora pasta    # e grava cada uma em PNG
```

## Testes

| Teste | O que confere | Precisa de |
|---|---|---|
| `characters` | só com números: a mistura e a troca de cor, ponto a ponto, contra a conta feita à mão; a folha igual bit a bit em duas voltas; as 48 combinações do boneco sem parte solta, conferidas também por uma conta à parte, que conta os grupos de pontos de cada quadro; 43 arquivos estragados por regra e 48 receitas com defeito, recusados com o motivo | nada |
| `character_files` | o programa `personagem`: os mesmos bytes em duas voltas e os mesmos da folha montada na memória; receita e arquivo com defeito recusados, sem gravar nada | nada |
| `paintings` | as camadas do `.ora`: nomes com os grupos, lugar, opacidade e mistura; e a lista de camadas estragada ou feita para atacar, recusada | nada |
| `characters_photos` | dois personagens do mesmo arquivo andando nas quatro direções: em três instantes, cada ponto na foto é o do quadro da folha que o tempo pede; igual em duas voltas e na janela | placa de vídeo e `Xvfb` |
| `characters_photos-no-card` | o mesmo, na placa imitada pelo processador | `lavapipe` e `Xvfb` |

## O que ainda não faz

- **Camadas de `.kra` e de `.psd`:** só o `.ora` tem as camadas lidas. No Krita e no GIMP, salve ou exporte como OpenRaster. Nenhum arquivo gravado
  por eles foi conferido aqui: o de teste é feito por código, seguindo a especificação do formato.
- **Grupo deslocado:** o lugar dito num grupo do `.ora` não é somado ao das camadas dele. A especificação manda cada camada dizer o seu.
- **Opacidade de grupo:** é aplicada camada a camada, e não ao grupo já juntado. Onde duas camadas de um grupo meio transparente se cobrem, a de
  baixo aparece através da de cima, e no programa de pintura não.
- **Outras misturas** e máscaras: recusadas, ou ignoradas pelo programa de pintura ao gravar o `.ora`.
- **Junta que dobra:** dentro do encaixe as partes são rígidas. O braço que gira no ombro precisa de um encaixe pequeno, no ponto que não se mexe.
- **Mais animações:** só parado e andando. Atacar, pular e cair esperam uma convenção com o nome da animação.
- **Paleta:** a troca é de uma cor por parte. Trocar várias cores de uma vez, ou guardar o matiz dos detalhes, não há.
- **Editor na janela:** não há. É o arquivo de texto e o programa.
- **Celular:** nada disto foi conferido no Android.
