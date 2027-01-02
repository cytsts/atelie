# Peças prontas

Uma peça pronta é uma cena que entra dentro de outra. Faça o poste uma vez, use em toda a rua. Mudou o poste, mudam todos.

```toml
[poste-1]
nome = "Poste da esquina"
cena.arquivo = "pecas/poste.cena.toml"
lugar.em = [0, 5, 0]

[poste-2]
nome = "Poste apagado"
cena.arquivo = "pecas/poste.cena.toml"
lugar.em = [12, 5, 0]

["poste-2/lampada"]
luz.forca = 0
```

O caminho conta a partir da pasta do projeto, e não sai dela.

Não há arquivo especial: qualquer cena serve de peça pronta, e uma pode ter outras dentro, até 32 uma dentro da outra. Há um exemplo com
[a rua](../testes/nucleo/rua.cena.toml) e [o poste](../testes/nucleo/poste.cena.toml).

## O que cada cópia tem de diferente

`["poste-2/lampada"]` fala da lâmpada que está **dentro** do segundo poste. O trecho guarda só a diferença: nome, nota ou campos. O resto vem da
original, também o que mudar nela depois.

- O número com barra vai entre aspas, porque o TOML pede.
- Peça dentro de peça dentro de peça: `["rua-1/poste-2/lampada"]`.
- Nome e nota da de dentro podem ser outros, mas não ficar vazios: vazio quer dizer igual ao da original.
- A de dentro não muda de pai, não sai e não ganha peça presa nela. Isso se faz na original.
- Se a original perder uma peça que uma cópia tinha mudado, a cena abre do mesmo jeito, e a ferramenta diz o que sobrou.

Da original entram as peças. O que é da cena inteira, como o céu, fica com quem recebe. Cena 2D só entra em 2D, e 3D em 3D.

## Por comando

```
usar arquivo="pecas/poste.cena.toml" em=[3, 0, 0]
mover peca="poste-2/lampada" em=[0.6, 0, 3]
mudar peca="poste-2/lampada" campo="luz.forca" valor=10
tirar peca="poste-2/lampada" campo="luz.forca"
```

São os [comandos](comandos.md) de sempre. Na peça de dentro, `tirar` volta ao valor da original, e o que fica igual ao dela some do arquivo. Copiar e
apagar o poste levam junto o que ele tem de diferente. Uma cena não entra nela mesma, nem por meio de outra.

## Conferir

```
build/nucleo/cena fases/rua.cena.toml
```

Rode na pasta do projeto. A ferramenta segue as cenas de dentro e diz o que falta:

```
fases/rua.cena.toml: poste-1, cena.arquivo: pecas/poste.cena.toml: não consegui ler ./pecas/poste.cena.toml, ou está vazio
```

## No código

```cpp
#include "atelie/library.h"

atelie::Library library("meu-jogo");                            // a pasta do projeto
atelie::Flaws flaws;
const auto street = atelie::Scene::load("meu-jogo/fases/rua.cena.toml", flaws);
const atelie::Scene all = library.whole(*street, "fases/rua.cena.toml", flaws);  // com as de dentro no lugar, para desenhar e medir
all.place("poste-2/lampada");                                   // onde ela está na cena
```

Cada original se lê e se monta uma vez só. Dez mil cópias de uma peça de dez partes levam 0,07 s neste computador, e a cena tem teto de um milhão de
peças ao todo. `library.put` põe no lugar da que está no disco a que você está editando.
