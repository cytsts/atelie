# Código de fora, no núcleo

Guardado como veio. Não mude nada aqui: conserto vai para o projeto de origem, e a versão nova entra inteira.

| Pasta | O que é | Versão | De onde |
|---|---|---|---|
| `cgltf/` | lê modelos glTF e GLB | 1.15 | <https://github.com/jkuhlmann/cgltf>, MIT |
| `lua/` | a linguagem dos scripts; sem os dois programas de linha de comando e sem o que abre arquivo, roda programa e carrega biblioteca (`liolib.c`, `loslib.c`, `loadlib.c`, `ldblib.c` e `linit.c`) | 5.4.8 | <https://www.lua.org>, MIT |

Só `nucleo/src/lua.cpp` inclui o que está em `lua/`, e o validador recusa quem fizer isso fora de `nucleo/src/`. Para trocar de linguagem, veja
[docs/scripts.md](../../docs/scripts.md#outra-linguagem).

A soma de cada arquivo do Lua está em `lua/SHA256SUMS`, e se confere com `cd nucleo/externos/lua && sha256sum -c SHA256SUMS`. O `LICENSE` é o
texto que fecha o `lua.h`. Os arquivos vieram da cópia da versão 5.4.8 que o pacote `lua-src` 550.0.0, do crates.io, traz; **falta compará-los uma
vez com o `lua-5.4.8.tar.gz` de lua.org**.
