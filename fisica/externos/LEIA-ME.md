# Código de fora, na física

Guardado como veio. Não mude nada aqui: conserto vai para o projeto de origem, e a versão nova entra inteira.

| Pasta | O que é | Versão | De onde |
|---|---|---|---|
| `jolt/` | colisão, corpos e consultas | 5.7.0 | <https://github.com/jrouwe/JoltPhysics>, MIT |

Do Jolt ficou de fora o cabelo que roda na placa de vídeo (`Compute/`, `Shaders/` e `Physics/Hair/`) e o que é só de Mac e do Visual Studio.

Só `fisica/src/` pode incluir o que está aqui, e o validador recusa quem fizer isso noutro lugar. Para trocar de biblioteca, veja
[docs/fisica.md](../../docs/fisica.md#trocar-de-biblioteca).
