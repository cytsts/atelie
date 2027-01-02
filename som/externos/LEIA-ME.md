# Código de fora, no som

Guardado como veio. Não mude nada aqui: conserto vai para o projeto de origem, e a versão nova entra inteira.

| Pasta | O que é | Versão | De onde |
|---|---|---|---|
| `miniaudio/` | fala com a placa de som, mistura e lê WAV, FLAC e MP3 | 0.11.25, commit `9634bedb5b5a` | <https://github.com/mackron/miniaudio>, domínio público ou MIT-0 |
| `stb_vorbis/` | lê Ogg Vorbis | 1.22, commit `28d546d5eb77` | <https://github.com/nothings/stb>, MIT ou domínio público |

SHA-256 de cada arquivo:

| Arquivo | Soma |
|---|---|
| `miniaudio/miniaudio.h` | `ac7af4de748b7e26b777f37e01cee313a308a7296a3eb080e2906b320cc55c89` |
| `stb_vorbis/stb_vorbis.c` | `4c7cb2ff1f7011e9d67950446b7eb9ca044f2e464d76bfbb0b84dd2e23e65636` |

## O que um Ogg mal-intencionado pode fazer

O `stb_vorbis` acredita nos números do arquivo na hora de reservar memória. Como nada aqui se muda, `som/src/ogg.cpp` lê o cabeçalho antes dele e
recusa o que não fecha. As anotações (nome, autor, capa) não interessam ao som e não chegam a ele: `miniaudio.cpp` entrega o mesmo arquivo com um
pacote de anotações vazio no lugar. As linhas são do `stb_vorbis.c` desta versão:

| Linha | O que o arquivo diria | O que aconteceria | O que fazemos |
|---|---|---|---|
| 3652 a 3676 | nome e anotações maiores que o arquivo, ou em número que dá a volta num `int` | escrita fora da memória, ou 2 GB reservados | as anotações não chegam a ele |
| 3669 e 4213 | nada de errado: bastam anotações em mais de uma página, com outras duas depois | o miniaudio tenta abrir só com os primeiros 4 mil bytes, o tamanho seguinte sai negativo, e soltam-se endereços que nunca foram preenchidos | as anotações não chegam a ele |
| 3730 a 3912 | livro com `dimensions` vezes `entries` grande demais | escrita e leitura fora da memória | recusamos mais de 30 dimensões, 65 536 entradas, ou 1 048 576 valores somando os livros |
| 1756 | livro sem nenhuma entrada usada | leitura em endereço nulo, ao tocar | recusamos livro vazio |
| 1891 | pedaço de `residue` tipo 2 que não é múltiplo do livro | leitura pouco além do fim do livro, ao tocar | recusamos o que não é múltiplo |
| 4108 | 16 `submaps`, onde cabem 15 | escrita de um byte fora da lista | recusamos mais de 15 |

O miniaudio abre o Ogg com 4 mil bytes, depois 8 mil, e assim por diante, e o stb_vorbis só confere se o terceiro pacote chegou inteiro. Com as
anotações vazias, os dois primeiros cabem sempre nos 4 mil. Conferimos à parte, com o AddressSanitizer, que todo começo cortado do que entregamos abre ou
pede mais. O cabeçalho do arquivo tem de acabar nos primeiros 16 MB.

**O que sobra:** só o cabeçalho é conferido. Os pacotes de som vão direto para a biblioteca, e ali procuramos contas de memória lendo o código, sem
achar outra. Também tocamos 3 mil cópias do `la.ogg` com bytes trocados ao acaso, com o AddressSanitizer, sem erro; é pouco perto do que um ataque de
verdade tenta. Um arquivo que passe aqui e mude no disco enquanto toca também não é conferido de novo. Por
isso, use Ogg só de origem conhecida. Ao trazer versão nova, confira esta tabela outra vez.

## Um erro do miniaudio que contornamos

Quando `ma_resource_manager_register_file` não consegue abrir o arquivo, a versão 0.11.25 lê um nó que acabou de soltar (linha 70926). Por isso
`miniaudio.cpp` abre o arquivo uma vez antes de o registrar. Ao trazer versão nova, veja se ainda precisa.

Só `som/src/miniaudio.cpp` inclui o que está aqui, e o validador recusa quem fizer isso fora de `som/src/`. Para trocar de biblioteca, veja
[docs/som.md](../../docs/som.md#trocar-de-biblioteca).
