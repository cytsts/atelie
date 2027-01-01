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

Só `som/src/miniaudio.cpp` inclui o que está aqui, e o validador recusa quem fizer isso fora de `som/src/`. Para trocar de biblioteca, veja
[docs/som.md](../../docs/som.md#trocar-de-biblioteca).
