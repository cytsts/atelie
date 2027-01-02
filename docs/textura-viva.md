# Textura viva: pintar num programa e ver na cena

Deixe a cena aberta no Ateliê, pinte no Krita, no GIMP ou no PhotoCraft e salve. A imagem nova aparece em até um segundo, sem reabrir nada e sem
piscar: todo quadro mostra a antiga ou a nova.

```
build/modelos/modelos fase.cena.toml      # a cena, com o material que cada peça escolheu
build/atelie/atelie fase.cena.toml        # o editor
```

Não há o que ligar. São vigiadas as imagens de arquivo que a cena usa:

| A imagem é | `modelos` | editor |
|---|---|---|
| a de um [material](materiais.md) do projeto: cor, superfície, relevo ou brilho | atualiza | ainda não: a vista não desenha o material escolhido |
| a que fica ao lado de um `.gltf` ou `.glb` | atualiza | atualiza |
| a que está dentro do `.glb` | não | não |

O editor mostra o material que veio no modelo. A [foto do MCP](mcp.md#a-foto) mostra o escolhido e lê a imagem a cada pedido: sai com a última salva.

No material serve PNG, JPEG, `.kra`, `.ora` e `.psd`. Com `imagem.cor = "materiais/pedra.kra"`, basta o **Ctrl+S** do Krita. O GIMP salva em `.xcf`,
que o Ateliê não lê: nele, exporte por cima do PNG. Do arquivo de pintura vem a imagem [com todas as camadas juntas](../motor/LEIA-ME.md#arquivos-de-pintura).

## O que acontece ao salvar

1. O vigia olha a pasta, e não o arquivo: percebe quem grava por cima e quem grava ao lado e troca o nome.
2. Ele espera quem grava fechar o arquivo e mais um décimo de segundo de silêncio. Vários avisos de uma gravação viram um.
3. Outra thread lê e comprime a imagem. Se o arquivo mudar no meio da leitura, ela é jogada fora, e vale a próxima.
4. A imagem sobe inteira para a placa, e só então os materiais passam a usá-la, todos no mesmo quadro. A antiga é solta quando nenhum quadro a usa.

Arquivo cortado ou estragado não troca nada: a cena fica com a imagem antiga, e o nome e o motivo aparecem na vista até ele ser consertado.
Arquivo apagado também deixa a antiga, sem aviso. A imagem ao lado do modelo que já estava estragada, ou faltava, quando ele abriu aparece quando é consertada.

## Quanto demora

Medido em 01/01/2027, do momento em que o arquivo acaba de ser gravado até o primeiro quadro com a imagem nova, numa RTX 3070 com um Ryzen 7 5700G
preso a quatro threads. É um PNG de cor e recorte, na cena do teste `live_images`:

| Lado da imagem | Até aparecer | O maior trabalho num quadro, ao trocar |
|---|---|---|
| 1024 | 0,13 s | 0,7 ms |
| 2048 | 0,24 s | 4,9 ms |
| 4096 | 0,77 s | 14 ms |

Um décimo de segundo é a espera pelo fim da gravação. Acima de 4096 a imagem é reduzida a esse lado antes de subir, e só abrir o arquivo pode passar
de um segundo: a cena continua andando com a antiga enquanto isso. Arquivo de pintura com muitas camadas também demora mais, e não foi medido.

## Usar no seu programa

```cpp
#include "atelie/live_images.h"                            // ligue com atelie::live

LiveImages live;
live.update(models);                                       // a cada quadro, em `update`, antes de desenhar
for (const auto& [file, why] : live.broken) warn(file, why);
live.stop();                                               // ao fechar, antes de `models.close()`
```

`Models` sabe de que arquivo veio cada imagem por `Mesh::image_files`, que `load_mesh` e `dress` preenchem. Em malha feita por código, preencha você.
Só o vigia, sem placa de vídeo, é `FileWatch`, em [file_watch.h](../pontes/pintura/include/atelie/file_watch.h). O inotify, do Linux, está num arquivo só.

## O que ainda não faz

- **Material escolhido na vista do editor:** ela mostra o material que veio no modelo. Quando desenhar o escolhido, a imagem dele já chega viva.
- **Só a imagem é viva:** mudar o `.material.toml`, o modelo ou a cena pede abrir de novo. A imagem de dentro do `.glb` faz parte do modelo.
- **Pasta de rede ou partilhada com outro sistema:** o Linux não avisa o que outra máquina grava nela.
- **Atalho e pasta trocados:** apontar o próprio atalho (link) para outra imagem, ou renomear uma pasta acima da que tem a imagem, não gera aviso.
- **Imagem nova com outro tamanho:** serve, e assenta na peça pelo mesmo mapa (UV).
- **Krita, GIMP e PhotoCraft de verdade:** os testes gravam dos dois jeitos que os programas usam, mas nenhum dos três foi aberto.
