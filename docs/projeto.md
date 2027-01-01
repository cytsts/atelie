# Projeto 2D e o jogador

Um comando cria um jogo que já roda: fundo, chão de azulejos, um personagem que anda e a câmera que o segue. Por enquanto, só no Linux.

![O projeto novo no começo do mapa e, depois de andar, na parede de pedra do fim: a câmera seguiu o personagem](imagens/projeto.jpg)

```
python3 ferramentas/novo.py "Meu jogo" --2d --em ~/jogos     # cria ~/jogos/meu-jogo
build/jogador/jogador ~/jogos/meu-jogo                       # e joga
```

**A** e **D**, ou as setas, andam, **F11** enche a tela e **Esc** sai. Mude a velocidade em `scripts/heroi.lua`, rode de novo e veja. Toda a arte do molde
é feita por código, e o projeto criado é seu, sem precisar dar crédito.

## A pasta

```
projeto.toml                 o nome, a primeira cena, a janela e quantos pontos valem um metro
cenas/inicio.cena.toml       as peças
mapas/inicio.mapa.toml       o chão de azulejos
scripts/heroi.lua            como o personagem anda
regras/andar.lua             a conta de andar, sem tela: o script a inclui
testes/andar.lua             os testes dela
arte/                        as imagens, e heroi.quadros.toml, com as animações
```

Todo caminho, em qualquer desses arquivos, conta a partir da pasta do projeto.

```toml
[projeto]
formato = 1
nome = "Meu jogo"
cena = "cenas/inicio.cena.toml"
pontos_por_metro = 16
janela = [1280, 720]
```

`janela` pode faltar: fica em 1280 × 720. Um módulo do jogo guarda aqui o que for dele, como `som.volume = 0.8`. Arquivo com defeito é recusado com a linha.

**O metro.** A cena 2D mede em pontos, e `pontos_por_metro` diz quantos valem um metro. No molde são 16, o lado de um azulejo, e o personagem, de 28
pontos, tem 1,75 m. O script pensa em metros com `pontos(4)`.

## O que a cena diz ao jogador

São campos como os outros do [arquivo de cena](formato-da-cena.md), e o script os muda com `mudar`.

| Campo | O que é |
|---|---|
| `imagem.arquivo` | a imagem da peça |
| `imagem.pedaco` | `[x, y, largura, altura]` na folha; sem ele, a imagem inteira |
| `imagem.tamanho` | `[largura, altura]` na cena; sem ele, o do pedaço |
| `imagem.apoio` | o ponto da imagem que fica no lugar da peça: `[0, 0]` é o canto de cima à esquerda, `[0.5, 1]` o meio do pé. Sem ele, o meio |
| `imagem.camada`, `imagem.ordem` | em que camada, e a ordem dentro dela: a maior fica na frente |
| `imagem.opacidade`, `imagem.visivel`, `imagem.espelhada` | de 0 a 1; `true` ou `false`; `true` ou `false` |
| `imagem.lisa` | `true` para arte alisada; sem ela, é pixel art |
| `imagem.repete` | `true` repete a imagem para os lados, na tela inteira: é como se faz um fundo |
| `quadros.arquivo`, `quadros.toca` | a [folha de quadros](animacao-em-quadros.md) e a animação que toca; sem `toca`, a primeira do arquivo. Vale no lugar de `imagem.arquivo` |
| `mapa.arquivo` | o [mapa de azulejos](mapa-de-azulejos.md). O lugar da peça é o canto do azulejo `[0, 0]` |
| `script.arquivo` | o [script](scripts.md) da peça. Em `[cena]`, o da cena inteira |
| `camada.ordem`, `camada.paralaxe`, `camada.opacidade`, `camada.visivel` | fazem da peça uma camada, e o número dela é o nome que vai em `imagem.camada`. As do mapa também são camadas |
| `camera.segue`, `camera.desvio` | o número da peça que a câmera segue, e quantos pontos a mais, `[x, y]` |
| `camera.altura` | quantos pontos da cena cabem na altura da tela; sem ela, 180. O zoom é sempre inteiro, para nada borrar |
| `camera.limite` | o número da peça com o mapa de que a câmera não sai. Num mapa menor que a tela, ela fica no meio |

Campo escrito errado nestas partes, arquivo que falta e valor fora do limite aparecem na tela e no terminal, e o jogo segue: uma imagem que falta vira um
quadrado rosa. Parte que o jogador não conhece, como `vida.maxima`, é do jogo, e fica quieta.

## O que o script ganha

Cada peça com `script.arquivo` tem um script só dela, que não vê as variáveis dos outros. Ele atende a três eventos:

| Evento | Quando |
|---|---|
| `comeco(eu)` | uma vez; `eu` é o número da peça, para usar em `ler` e `mudar` |
| `passo(segundos)` | 60 vezes por segundo |
| `aviso(nome)` | a animação da peça chegou a um quadro marcado, como `"passo"` |

Além dos [comandos e perguntas](scripts.md#o-que-o-script-chama) de sempre:

| Função | O que devolve |
|---|---|
| `acao(nome)` | quanto a ação está apertada, de 0 a 1 |
| `apertou(nome)` | se ela começou neste passo |
| `pontos(metros)` | os pontos da cena que valem esses metros |
| `solido(x, y)` | se há ali um azulejo de terreno `solido` |
| `abrir(cena)` | nada; troca de cena no fim do passo |

Há também [`incluir`](scripts.md#vários-arquivos), para dividir o script em arquivos, [`sortear` e os outros](sorteio-e-conta-longa.md), com outra semente a cada jogo que abre, e
[`guardar` e `recuperar`](salvar.md#do-script), para a partida inteira.

As ações são `esquerda`, `direita`, `cima`, `baixo`, `pular` (espaço), `agir` (E ou Enter) e `voltar` (Backspace), e respondem também ao controle e ao dedo.

A peça criada no meio do jogo, com `criar` ou `usar`, ganha o script dela no passo seguinte. Jogando, nada se guarda para desfazer.

**O tempo.** Todo passo dura 1/60 de segundo, em qualquer tela: o mesmo jogo anda igual em toda máquina, e um teste repete a partida. Quem muda é quantos
passos cabem em cada quadro desenhado.

## Sem janela

As regras se testam sem o jogador, com `build/nucleo/testar PASTA`: [testar o jogo](testar-o-jogo.md). Aqui é a cena inteira.

O que fazer vai na ordem. É assim que se testa um jogo:

```
build/jogador/jogador meu-jogo --sem-janela --tela 640x360 --foto antes.png --segura direita --passos 120 --solta direita --foto depois.png
build/jogador/jogador meu-jogo --ensaio janela.png --segura direita --passos 120     # o mesmo, na janela: fotografa e fecha
```

Se o jogo sorteia, dê `--semente 7`, para as voltas saírem iguais. Sai com erro se o jogo teve algum defeito. Sem placa nem foto, um teste em C++ usa a classe `Game`, em
[game.h](../jogador/include/atelie/game.h), como em [testes/jogador/game.cpp](../testes/jogador/game.cpp).

## Ligar um módulo

Som, telas e física 2D entram sem mudar o jogador. Cada um é uma classe com até quatro funções, e uma linha em
[modules.cpp](../jogador/src/modules.cpp):

```cpp
struct Dice : Module {
    void offer(Game&, std::vector<ScriptFunction>& list) override {   // as funções que os scripts ganham, com os limites conferidos
        list.push_back({"dado", "Joga um dado.", {{"lados", "quantos lados", Rule::Whole, 2, 100}}, "o número que saiu",
            [this](const Arguments& with) { return ScriptReply{Value(roll(*with.at("lados").as<double>())), ""}; }});
    }
    void open(Game& game) override;                // a cena abriu, e nenhum script rodou: a física monta os corpos com game.scene() e game.grounds()
    void step(Game& game, float seconds) override; // depois dos scripts e antes da câmera: a física anda, e move as peças com game.editor()
    void paint(Game& game, Brush& brush) override; // por cima da cena: as telas
};

list.push_back(std::make_unique<Dice>());          // em modules()
```

Um módulo fala com a peça por `game.send("heroi", "bateu", {"parede"})`, lê o que é dele em `game.project.fields` e avisa um defeito com `game.trouble`.

## O que ainda não faz

- **Mudar as teclas.** As sete ações e as origens delas são fixas.
- **Script mandar evento a outro.** Por enquanto, um escreve num campo e o outro lê.
- **Recarregar sozinho.** Mudou um arquivo, abra o jogo de novo.
- **Deslizar entre passos.** Numa tela de mais de 60 quadros por segundo, o movimento continua em 60.
- **Girar e balançar a câmera.**
- **Cena 3D,** que é da tarefa 3.11, e **celular,** que está adiado.
