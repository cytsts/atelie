# Projeto 2D e o jogador

Um comando cria um jogo que já roda: fundo, chão de azulejos, um personagem que anda e a câmera que o segue. Por enquanto, só no Linux.

![O projeto novo no começo do mapa e, depois de andar, na parede de pedra do fim: a câmera seguiu o personagem](imagens/projeto.jpg)

```
python3 ferramentas/novo.py "Meu jogo" --2d --em ~/jogos     # cria ~/jogos/meu-jogo
build/jogador/jogador ~/jogos/meu-jogo                       # e joga
```

**A** e **D**, ou as setas, andam, **espaço** pula, **F11** enche a tela e **Esc** sai. Mude `personagem.velocidade` em `cenas/inicio.cena.toml`, rode de novo
e veja. Para um jogo já com menu, pausa, fim e partida guardada, troque `--2d` por `--demo mesa` ou `--demo acao`: [como nasce uma demo](demos.md#como-nasce-uma-demo). Toda a arte do molde é feita por código, e o projeto criado é seu, sem precisar dar crédito.

## A pasta

```
projeto.toml                 o nome, a primeira cena, a janela e quantos pontos valem um metro
cenas/inicio.cena.toml       as peças
mapas/inicio.mapa.toml       o chão de azulejos
scripts/heroi.lua            o que o personagem faz com cada tecla
regras/animacao.lua          que animação ele toca, sem tela: o script a inclui
testes/animacao.lua          os testes dela
arte/                        as imagens, e heroi.quadros.toml, com as animações
fichas/                      as fichas do jogo, se ele tem: o molde não traz
telas/                       se houver: menu, placar e as outras telas do jogo
idiomas/                     se houver: os textos, um arquivo por idioma
eventos/                     se houver: o que cada baú, porta e morador faz, sem script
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

`janela` pode faltar: fica em 1280 × 720. No celular, é ela que diz se a tela fica deitada ou em pé; com `celular.gira = true`, a tela acompanha o aparelho. Um módulo do jogo guarda aqui o que for dele: `som.volume = 0.8`, de 0 a 4, é o volume
de tudo ao abrir. Arquivo com defeito é recusado com a linha.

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
| `imagem.cor` | `[vermelho, verde, azul]`, de 0 a 1: multiplica a cor da imagem. Sem ela, é `[1, 1, 1]` |
| `imagem.opacidade`, `imagem.visivel`, `imagem.espelhada` | de 0 a 1; `true` ou `false`; `true` ou `false` |
| `imagem.lisa` | `true` para arte alisada; sem ela, é pixel art |
| `imagem.repete` | `true` repete a imagem para os lados, na tela inteira: é como se faz um fundo |
| `quadros.arquivo`, `quadros.toca` | a [folha de quadros](animacao-em-quadros.md) e a animação que toca; sem `toca`, a primeira do arquivo. Vale no lugar de `imagem.arquivo` |
| `mapa.arquivo` | o [mapa de azulejos](mapa-de-azulejos.md). O lugar da peça é o canto do azulejo `[0, 0]` |
| `corpo.tipo`, e os outros de `corpo` e `personagem` | a peça cai, bate, para ou anda: [fisica-na-cena.md](fisica-na-cena.md) |
| `script.arquivo` | o [script](scripts.md) da peça. Em `[cena]`, o da cena inteira |
| `camada.ordem`, `camada.paralaxe`, `camada.opacidade`, `camada.visivel` | fazem da peça uma camada, e o número dela é o nome que vai em `imagem.camada`. As do mapa também são camadas, com a ordem e a paralaxe dele. Se dois mapas têm uma de mesmo nome e números diferentes, cada um fica com a sua, e o nome vale para a do primeiro |
| `camera.segue`, `camera.desvio` | o número da peça que a câmera segue, e quantos pontos a mais, `[x, y]` |
| `camera.altura` | quantos pontos da cena cabem na altura da tela; sem ela, 180. O zoom é inteiro, para nada borrar |
| `camera.largura` | quantos têm de caber na largura: numa janela em pé, é ela que manda |
| `camera.livre` | `true` deixa o zoom ser qualquer um. É para arte alisada, com `imagem.lisa`; pixel art borra |
| `camera.limite` | o número da peça com o mapa de que a câmera não sai: o tamanho dito no mapa ou, sem ele, o que foi pintado. Num mapa menor que a tela, ela fica no meio; no sentido em que ele [dá a volta](mapa-para-o-jogo.md#o-mapa-que-dá-a-volta), não há limite |

Campo escrito errado nestas partes, arquivo que falta e valor fora do limite aparecem na tela e no terminal, e o jogo segue: uma imagem que falta vira um
quadrado rosa. Parte que o jogador não conhece, como `vida.maxima`, é do jogo, e fica quieta.

## O que o script ganha

Cada peça com `script.arquivo` tem um script só dela, que não vê as variáveis dos outros. Ele atende a estes eventos:

| Evento | Quando |
|---|---|
| `comeco(eu)` | uma vez; `eu` é o número da peça, para usar em `ler` e `mudar` |
| `passo(segundos)` | 60 vezes por segundo |
| `pausa()` | **Esc**, ou o **Start** do controle, com nenhuma tela por cima. Vai a todos os scripts; se nenhum tem essa função, o jogo fecha |
| `virou(largura, altura)` | a janela mudou de tamanho, como ao virar o telefone. Chega também com uma tela que prende, quando `passo` não vem. Ao nascer, olhe `janela()` |
| `toque(x, y)` | um toque ou um clique na imagem da peça, com o lugar em pontos da cena. De várias no mesmo lugar, só a da frente, entre as que têm script |
| `aviso(nome)` | a animação da peça chegou a um quadro marcado, como `"passo"` |

Além dos [comandos e perguntas](scripts.md#o-que-o-script-chama) de sempre:

| Função | O que devolve |
|---|---|
| `acao(nome)` | quanto a ação está apertada, de 0 a 1 |
| `apertou(nome)` | se ela começou neste passo |
| `dedo(numero)` | onde um dedo, ou o mouse apertado, está na cena, `{x, y}`, ou `nil` se ele não encosta. Sem número, o primeiro; com 2, o segundo |
| `soltou(numero)` | se esse dedo, ou o botão do mouse, soltou neste passo |
| `janela()` | `{largura, altura}` da janela, em pontos da tela: para arrumar a cena de outro jeito quando ela está em pé |
| `cursor()` | onde o mouse está na cena, também sem apertar; numa tela de dedo, o mesmo que `dedo()` |
| `pontos(metros)` | os pontos da cena que valem esses metros |
| `solido(x, y)` | se há ali um lugar do mapa fechado dos quatro lados, como o de terreno `solido` |
| `abrir(cena)` | nada; troca de cena no fim do passo |
| `fechar_jogo()` | nada; fecha o jogo no fim do passo, como o botão **Sair** de um menu |

E o que vem dos módulos e da pasta do projeto, sem configurar nada:

| Funções | De onde vêm | O que o jogador faz |
|---|---|---|
| [`incluir`, `ler_texto`](scripts.md#vários-arquivos) | da pasta do projeto | roda outro arquivo dela, ou dá o texto de um, como uma fase em `.txt` |
| [`sortear`, `embaralhar`, `semear`, `relogio`](sorteio-e-conta-longa.md) | a partida | outra semente a cada jogo que abre; a cena seguinte continua os sorteios e o relógio. Com o jogo à espera, o relógio para |
| [`guardar`, `recuperar`, `espacos`](salvar.md#do-script) | a partida | grava em `~/.local/share/atelie/NOME-DO-JOGO` |
| [`tocar`, `parar`, `tocando`, `musica`, `volume`](som.md#no-script) | o som | na troca de cena a música continua, e o resto se cala. `em` é em pontos da cena, como `lugar.em`, e quem ouve é a câmera |
| [`andar`, `pular`, `raio` e as outras](fisica-na-cena.md#o-que-o-script-ganha) | a física | anda depois dos scripts, e avisa com `encostou`, `largou`, `entrou` e `saiu` |
| [`deslizar`, `virar`, `escurecer`, `tremer` e os outros](movimentos-e-efeitos.md#as-funções) | os efeitos | andam com os passos do jogo; os avisos vão a todos os scripts da cena. Na troca de cena tudo para, e só o escuro fica, até o primeiro passo |
| [`ir`, `atravessar`, `onde`, `posso_ir`, `encontrar` e as outras](mapa-para-o-jogo.md#no-jogador) | o mapa da cena | responde pelo mapa de agora, e leva a pessoa a outro, com a tela escura; quem chega, os scripts ouvem em `chegou(quem, olha, mapa)` |
| [`ficha`, `fichas`](fichas.md) | a pasta `fichas`, se há uma | lê ao abrir. O que um script muda vale até o jogo fechar, também nas outras cenas, e não vai para o disco. Com defeito, o jogo não abre, e diz a linha |

Um jogo inteiro com quase tudo isso, para copiar, está em [exemplos/moedas](../exemplos/moedas/LEIA-ME.md); com mapas ligados, em [exemplos/mapas](../exemplos/mapas/LEIA-ME.md). E aqui, um exemplo curto, o script da cena. Falta só dizer qual é, em `[cena]`, com `script.arquivo = "scripts/cena.lua"`, e pôr os sons e as fichas na pasta:

```lua
local partida

function comeco()
  musica("sons/praia.ogg")                                   -- a cena seguinte pede a mesma, e ela nem recomeça
  partida = recuperar() or {moedas = 0, quem = "lia"}         -- a que ficou guardada, ou uma nova
end

function passo()
  if apertou("agir") then
    local achou = sortear(1, 6)
    partida.moedas = partida.moedas + achou
    tocar("sons/moeda.ogg")
    guardar(partida)
    dizer(ficha("heroi", partida.quem, "nome") .. " achou " .. achou .. ", e tem " .. partida.moedas)
  end
end
```

O teste [new.py](../testes/jogador/new.py) tira este script daqui e o roda num projeto novo.

As ações são `esquerda`, `direita`, `cima`, `baixo`, `pular` (espaço), `agir` (E ou Enter) e `voltar` (Backspace), e respondem também ao controle. Com o
dedo ou o mouse, arrastar e segurar anda para aquele lado, e um toque pula, e também chega à peça tocada. `agir` e `voltar` não têm gesto: num jogo de dedo, são botões na tela.

Sem script nenhum, a pasta `eventos/` faz baú, porta, conversa, missão e loja, e move o personagem: está em [eventos sem código](eventos.md). O script também lê e muda as
chaves, as variáveis e o grupo deles.

**Ações do projeto.** Precisa de outra, como duas pessoas no mesmo teclado? Diga-a no `projeto.toml`, com as teclas e os botões dela, e pergunte por ela como pelas
sete, com `acao` e `apertou`:

```toml
acoes.sobe_esquerda = ["K_W"]
acoes.sobe_direita = ["K_UPARROW", "GPAD_UP", "GPAD_LY+"]
```

O nome segue as regras de um campo: minúsculas sem acento, números e `_`. No eixo de uma alavanca, `+` ou `-` no fim diz o lado. Cabem 32. **Esc**, **F11** e **Start** não
entram, e as sete de sempre continuam com as teclas delas: **W** também é `cima`. A tela de Opções ainda não as troca.

Para [telas](telas.md#no-script), há `abrir_tela` e as outras; para [opções e textos](opcoes-e-idiomas.md), `abrir_opcoes`, `opcao`, `mudar_opcao` e `texto`. Uma tela ou um
botão avisa todos os scripts da cena com `acionou(nome, valor, tela)`. A pessoa troca a tecla de cada ação na tela de Opções.

`dedo` lê cada um pelo número, que não muda até ele soltar: o dedo parado num botão da tela não conta. O `nil` nem sempre é soltar: o dedo também some
quando a janela perde a vez ou uma tela por cima fica com ele. Quem age ao soltar pergunta `soltou`. Puxar e soltar, com `dedo`, está no
[minigolfe](../exemplos/fisica/minigolfe/scripts/bola.lua). Arrastar também vale como `esquerda` e `direita`, e um toque como `pular`: quem usa `dedo`
deixa essas ações de lado enquanto ele encosta.

A peça criada no meio do jogo, com `criar` ou `usar`, começa o script dela antes do primeiro aviso que receber, e anda a partir do passo seguinte. Se
não se escolhe o número, ele vem em sequência, como `bala-00001`, e o mesmo jogo dá sempre os mesmos. A peça apagada no meio do passo não recebe mais
nada. Jogando, nada se guarda para desfazer.

**Os limites.** Cabem mil peças com script: as outras ficam sem, com aviso. E tudo o que o jogo abre fica na pasta do projeto: caminho com `..`, ou por
um atalho que leva para fora, é recusado. Vale também para a peça pronta, de `cena.arquivo` ou de `usar`.

**O tempo.** Todo passo dura 1/60 de segundo, em qualquer tela: o mesmo jogo anda igual em toda máquina, e um teste repete a partida. Quem muda é quantos
passos cabem em cada quadro desenhado. Cabem até cinco: se a máquina não dá conta, o jogo anda mais devagar, e não trava.

## Sem janela

As regras se testam sem o jogador, com `build/nucleo/testar PASTA`: [testar o jogo](testar-o-jogo.md). Aqui é a cena inteira.

O que fazer vai na ordem. É assim que se testa um jogo:

```
build/jogador/jogador meu-jogo --sem-janela --tela 640x360 --foto antes.png --segura direita --passos 120 --solta direita --foto depois.png
build/jogador/jogador meu-jogo --sem-janela --segura pausa --passos 1 --solta pausa --passos 5 --foto pausa.png      # Esc
build/jogador/jogador meu-jogo --ensaio janela.png --segura direita --passos 120     # o mesmo, na janela: fotografa e fecha
```

`--gravar percurso.txt` guarda num texto tudo o que a pessoa fez, quadro a quadro, e `--sem-janela --repetir percurso.txt` joga de novo, igual, na tela do mesmo
tamanho. Repita com a mesma `--semente`, as mesmas opções e as mesmas partidas guardadas, ou numa `XDG_DATA_HOME` vazia. Sem janela, `--gravar` guarda o que `--passos` jogou.

`--semente 42` repete os sorteios; sem ela, cada vez que o jogo abre é outra. `--nivel celular`, `medio` ou `alto` escolhe a [qualidade](qualidade.md): a imagem do
jogo 2D é a mesma nos três, sem ampliar. Sem janela e no ensaio nada se ouve, e a [conta ao lado](sorteio-e-conta-longa.md#conta-longa) chega sempre no passo seguinte.

Sai com erro se o jogo teve algum defeito. Sem placa nem foto, um teste em C++ usa a classe `Game`, em
[game.h](../jogador/include/atelie/game.h), como em [testes/jogador/game.cpp](../testes/jogador/game.cpp).

Para entregar o jogo a outra pessoa: `python3 ferramentas/exportar.py build/jogador/jogador meu-jogo`. Veja [exportar](exportar.md).

## Ligar um módulo

O som, a partida, a [física 2D](../jogador/src/physics.cpp), os [efeitos](../jogador/src/game_effects.cpp), os [eventos](../jogador/src/game_events.cpp), as telas e as opções são módulos, e outro entra do mesmo jeito, sem mudar o jogador. Cada um é uma classe com as funções de que precisa, e uma linha em
[modules.cpp](../jogador/src/modules.cpp):

```cpp
struct Pause : Module {
    enum { Open = Game::FirstFree, Shut };         // cada módulo usa números só dele
    bool on = false;
    void input(Game&, GameFrame& frame) override {
        frame.actions.bind(Open, {K_ESCAPE, GPAD_START}), frame.actions.bind(Shut, {K_SPACE, GPAD_A});
        const bool was = on;
        if (frame.actions.pressed(Open)) on = true;
        else if (frame.actions.pressed(Shut)) on = false;
        frame.taken |= was || on, frame.held |= on;  // a tecla é da pausa, e o jogo espera. Com `|=`, fica o que uma tela acima já prendeu
    }
    void paint(Game&, Brush& brush, const GameView&) override { if (on) brush.text("Pausa", hex(0xFFFFFF), 960, 500, 60, Face::Body, Align::Center); }
};

list.push_back(std::make_unique<Pause>());         // em modules()
```

| Função | Quando | Para quê |
|---|---|---|
| `offer(game, lista)` | a cada cena, antes de `open` | as funções que os scripts ganham, com os limites conferidos |
| `open(game)` | a cena abriu, e nenhum script rodou | a física monta os corpos com `game.scene()` e `game.grounds()` |
| `input(game, quadro)` | a cada quadro, antes dos scripts, também com o jogo à espera | as telas leem o dedo, as teclas e o controle |
| `before(game, segundos)` | a cada passo, antes dos scripts | o relógio do jogo anda |
| `step(game, segundos)` | a cada passo, depois dos scripts e antes da câmera | a física anda, e move as peças com `game.editor()` |
| `holds()` | antes de cada passo | dizer que o jogo tem de esperar já, como a tela que um script acabou de abrir |
| `aim(game)` | ao mostrar, com `game.camera` no lugar e a lista ainda vazia | balançar a câmera |
| `draw(game, largura, altura)` | ao mostrar, com a cena toda em `game.sprites.list` | pôr mais imagens no fim dela, atrás do que se pinta. A imagem vem de `game.picture` |
| `paint(game, pincel, tela)` | a cada quadro, por cima da cena | as telas se desenham |
| `close(game)` | a cena vai sair, ou o jogo vai fechar | largar o que é da cena. Os scripts já saíram, e a cena ainda está lá |

**A ordem** é a da lista. Em `input` e `close`, a contrária: quem pinta por cima recebe a entrada antes, e o último a abrir fecha primeiro. O módulo vive de
uma cena para outra, e por isso a música não para e os sorteios continuam. Ele acaba depois do último `close`, com o motor ainda aberto: o que não pode passar disso vai no
destrutor.

**A entrada.** `input` recebe as [ações](../motor/LEIA-ME.md) já lidas, o tamanho da tela, o cursor e os segundos, e devolve duas respostas:

- `taken`: a entrada deste quadro é do módulo. O jogo não a vê, e Esc não pausa nem fecha. A tecla que ficou apertada só vale para o jogo depois de solta.
- `held`: o jogo espera. Não há entrada nem passo, e o resto continua: `input`, `paint` e o som. O que um aviso mudar na cena aparece logo, mas a
  peça nova só começa o script no próximo passo, e é nele que a animação avisa.

Use `|=` nas duas: uma tela acima já pode ter respondido.

Um botão só numa parte da tela não precisa de `taken`: a ação ligada a `Source::touch(area)` fica com o dedo que encostar ali, e os outros dedos são do jogo.
O mouse parado sobre ele ainda chega a `cursor()`: quem não quer esvazia `quadro.mouse`, como fazem as telas.

**Falar com o jogo.** `game.send("heroi", "bateu", {"parede"})` avisa o script de uma peça, e `game.tell("acionou", {"jogar"})` avisa todos. `game.scene().pieces.contains("heroi")` diz se a
peça ainda está na cena: a que um script apagou já não aparece no `step` do mesmo passo. `game.go("cenas/fim.cena.toml")` troca de cena no fim do passo,
e se pode chamar de qualquer lugar. `game.over = true` fecha o jogo. `game.trouble` avisa um defeito. `game.project.fields` tem o que é do módulo no
`projeto.toml`, `game.seed` é a semente da partida, `game.opened()` diz quantos projetos já se abriram, para o módulo largar o que era do anterior, e `game.inside(arquivo)` diz se um caminho fica na pasta do projeto: pergunte antes de abrir `game.path(arquivo)`.

Uma função que o módulo dá aos scripts também pode usar `send` e `tell`. Como há um script rodando, o aviso espera ele voltar, e chega na ordem dos pedidos.
Cabem dez mil desses num passo; os outros se perdem, com aviso: é o que acontece com dois scripts que se avisam sem parar. Já `open`, `close`, `update` e
`step` são recusados ali, com aviso; para trocar de cena, use `go`.

## Extensões

Funções prontas que se levam de um jogo a outro, sem mudar o Ateliê. Cada uma é uma pasta em `extensoes/`, e o `projeto.toml` diz quais o jogo usa, com a versão, se importa:
`extensoes.usa = ["contagem", "caminho 1.0"]`. Serve a mesma primeira parte da versão, ou uma mais nova dentro dela.

```
python3 ferramentas/extensao.py nova lua ~/jogos/meu-jogo placar      # cria extensoes/placar, com um teste
python3 ferramentas/extensao.py nova cpp ~/jogos/meu-jogo vento       # em C++; compile com o comando abaixo
python3 ferramentas/extensao.py compilar ~/jogos/meu-jogo/extensoes/vento --aceitar
build/nucleo/testar ~/jogos/meu-jogo/extensoes/placar                 # a de Lua, sozinha
```

O `extensao.toml` diz `nome`, `versao`, `arquivo` e, se for o caso, `oferece`, as funções que os scripts ganham sob o nome dela, `pede`, as outras extensões, e `atelie`, a versão mais
velha que serve. Dois exemplos para copiar: [contagem](../exemplos/extensoes/contagem/contagem.lua), em Lua, e [caminho](../exemplos/extensoes/caminho/caminho.cpp), em C++.

**Em Lua**, `function placar.somar(n)` é o que o script do jogo chama como `placar.somar(1)`. Ela usa tudo o que um script usa, e atende a `placar.abrir(antes)`, `placar.passo(segundos)` e
`placar.fechar()`. Nasce de novo a cada cena: o que `fechar` devolve chega em `abrir`. Entre ela e o jogo só passam números, textos, sim ou não, e tabelas deles. `incluir` e `ler_texto` contam da
pasta dela. Os tetos são os de um script, e o que ela gasta conta também para quem a chamou. `error` nela para quem chamou; passar de um teto para a extensão.

**Em C++**, ela é um ou mais [módulos](#ligar-um-módulo), como os do jogador, numa biblioteca que termina com `ATELIE_EXTENSION`. Só serve para o jogador com que foi compilada: a de outra versão, ou de
outro compilador, é recusada com o motivo, antes de rodar qualquer coisa dela. Abrir o projeto de novo usa a que já está carregada: o que se guarda no módulo nasce de novo, e o que é `static`, não.

**O sim.** Código nativo pode tudo o que você pode na máquina. Por isso a de um projeto que veio de fora só carrega depois de `extensao.py aceitar JOGO NOME`, que pergunta no terminal, e o
sim vale só para aquele arquivo: mudou um byte, pergunta de novo. `--aceitar`, ao compilar, é para a que é sua. No jogo exportado ela vai junto, e não pergunta nada.

A que falta, erra ou não serve fica de fora com um aviso, com o arquivo e a linha, e o jogo segue.

## O que ainda não faz

- **Trocar a tecla de uma ação do projeto.** Na tela de Opções só estão as sete.
- **Dois controles.** Só o primeiro é lido.
- **Script mandar evento a outro.** Por enquanto, um escreve num campo e o outro lê.
- **Recarregar sozinho.** Mudou um arquivo, abra o jogo de novo.
- **Deslizar entre passos.** Numa tela de mais de 60 quadros por segundo, o movimento continua em 60.
- **Girar a câmera.**
- **Cena 3D,** que é da tarefa 3.11, e **celular,** que está adiado.
