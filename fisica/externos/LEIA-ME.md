# Código de fora, na física

Guardado como veio. Não mude nada aqui: conserto vai para o projeto de origem, e a versão nova entra inteira.

| Pasta | O que é | Versão | De onde |
|---|---|---|---|
| `jolt/` | colisão, corpos e consultas | 5.7.0 | <https://github.com/jrouwe/JoltPhysics>, MIT |
| `box2d/` | o mesmo, em 2D | 3.2.0 | <https://github.com/erincatto/box2d>, MIT |

Do Jolt ficou de fora o cabelo que roda na placa de vídeo (`Compute/`, `Shaders/` e `Physics/Hair/`) e o que é só de Mac e do Visual Studio.

Do Box2D vieram `include/box2d/`, que aqui é `box2d/box2d/`, e `src/`, que aqui é `box2d/box2d/src/`: nesse lugar o validador vê quem os inclui. De
`src/` ficaram de fora os três arquivos que só servem para compilar e instalar do jeito dele (`CMakeLists.txt`, `box2d.pc.in` e `box2d.natvis`). É a
etiqueta `v3.2.0`, no commit `178495ba35695aefe9c321e569d2277f06db3b90`, e o `.tar.gz` dela tem SHA-256
`ffec747b27a2267016f8d0240d658c82d187fb2271fa0f69fcbe53fbc067180d`. A soma de cada arquivo está em `box2d/SHA256SUMS`, e se confere com
`cd fisica/externos/box2d && sha256sum -c SHA256SUMS`.

Só `fisica/src/` pode incluir o que está aqui, e o validador recusa quem fizer isso noutro lugar. Para trocar de biblioteca, veja
[docs/fisica.md](../../docs/fisica.md#trocar-de-biblioteca) e [docs/fisica-2d.md](../../docs/fisica-2d.md#trocar-de-biblioteca).
