# Jogar

## Um jogo 2D, noutra janela

**F5**, ou **Jogar**, abre o [jogador](projeto.md) noutra janela, com teclado, mouse, controle e som, na cena aberta; **Shift+F5**, ou **Do começo**, na primeira
do projeto. Ele joga o que está no editor, também o que ainda não foi gravado, e nada se grava por isso. O editor segue livre: se o jogo fecha, trava ou cai,
a cena está como antes. **F5** de novo, ou **Parar**, o encerra. As partidas e as opções desse jogo ficam à parte, em `~/.local/share/atelie-editor`: as de quem joga não mudam.

**Registro** mostra na hora o que os scripts disseram com `dizer`, os avisos e os erros. Escreva para procurar, e **Esc** limpa; **Ditos**, **Avisos** e
**Erros** escondem e mostram cada tipo. Um clique na linha abre o arquivo no lugar. Ficam as últimas 200 mil linhas.

**Testes** roda os [testes do projeto](testar-o-jogo.md), todos ou só o escolhido, como estão gravados no disco, e mostra qual está certo, caído ou rodando. **Parar** os
encerra no meio. Os de `testes/longos/` só rodam no terminal.

**Depurar** para o jogo no meio de um script: [como usar](scripts.md#depurar).

Outro programa pode fazer o mesmo: `jogador PASTA --registro` escreve cada aviso numa linha, com `registro`, o tipo (`disse`, `aviso` ou `erro`), o arquivo,
a linha e o texto, separados por tabulação. Há também `--cena CENA`, `--mudo` e `--guardar-em PASTA`.

## Uma cena 3D, no lugar

**F5** joga a cena que está aberta, na própria vista, sem exportar nem gravar antes. **F5** de novo para, e a cena volta a ser a
de antes, idêntica: o que roda é uma cópia, e parar a joga fora.

| Para | Faça |
|---|---|
| jogar e parar | **F5**, ou o botão **Jogar**, no canto da vista, que vira **Parar** |
| começar da câmera | **Shift+F5**, ou o botão **Jogar daqui** |
| girar a câmera do jogo, andar com ela e aproximar | como ao [montar](montar.md): arrastar, **W A S D**, **Q**, **E** e a roda |

Durante o jogo a vista ganha uma moldura, e **Peças**, **Propriedades**, **Mapa** e **Fichas** ficam apagados. Nada se edita nem se grava: o aviso, na própria vista, manda parar antes.
Ao parar, a peça escolhida, a câmera e a fila de desfazer estão onde estavam, e o arquivo gravado sai igual ao de antes, byte a byte. Um arrasto que estava no
meio é largado ao começar; o que se escrevia numa ficha vale antes de o jogo começar, e se não serve ele não começa.

**F5** e **Parar** funcionam com qualquer painel à frente: com outra aba no lugar da vista, o botão continua no mesmo canto. As teclas do jogo não chegam à
tabela das fichas, ao mapa nem aos atalhos. 

## O que roda

Os [scripts](scripts.md) e a [física](fisica.md), sessenta passos por segundo. Quem diz o que cada peça faz é a cena:

```toml
[cena]
formato = 1
tipo = "3d"
jogo.heroi = "ana"
script.arquivo = "scripts/regras.lua"

[ana]
nome = "Ana"
lugar.em = [0, 0, 0.875]
colisao.medida = [0.5, 0.5, 1.75]
script.arquivo = "scripts/ana.lua"

[barril]
nome = "Barril"
lugar.em = [3, 0, 4]
colisao.medida = [0.75, 0.75, 1]
corpo.solto = true
corpo.massa = 30
```

| Campo | Onde | O que é |
|---|---|---|
| `script.arquivo` | em `[cena]` ou numa peça | o script dela, pelo caminho a partir da pasta do projeto. Cada peça tem o seu, separado, mesmo com o mesmo arquivo |
| `jogo.heroi` | em `[cena]` | o número da peça que começa no lugar pedido, e que a câmera acompanha. Ela tem de estar solta na cena |
| `corpo.solto` | numa peça | `true`: ela cai e é empurrada. Precisa de `colisao.medida` e de estar solta na cena |
| `corpo.massa` | na mesma | em quilos. Sem ela, pesa como água do mesmo tamanho |

São campos como os outros, e a versão do [formato](formato-da-cena.md) não mudou por eles.

A cópia sabe o que o editor sabe:

- **Os outros arquivos do projeto.** `incluir` e `ler_texto` leem da [pasta dele](scripts.md#vários-arquivos), como no jogador.
- **As fichas.** O script as lê e as muda pelos comandos de sempre, e ao parar as do editor e os arquivos delas estão como antes.
- **Os comandos e os campos que o jogo ensinou ao editor**, com os limites deles, e as cenas que o editor já tem abertas.
- **As recusas.** O que não pode no editor não pode no jogo. E, jogando, comando nenhum põe arquivo na pasta do projeto, como faz o `trazer`.

Só se joga pela janela, ou por código: o [servidor MCP](mcp.md) não tem ferramenta nem comando que comece um jogo.

O `comeco` do script recebe o número da peça que o traz, ou `"cena"`:

```lua
local eu

function comeco(peca)
  eu = peca
  mudar(eu, "vida.resto", ler("cena", "heroi.vida") or 3)
end

function passo(segundos)
  local em = ler(eu, "lugar.em")
  mover(eu, {em[1] + segundos, em[2], em[3]})
end
```

A peça que um script cria, se tiver `script.arquivo`, também começa; a que ele apaga leva o script junto, e já não recebe nem o passo que está correndo.
Trocar `script.arquivo` no meio do jogo começa o script novo, do zero, antes do passo seguinte; tirar o campo para o que havia.

Os recados de `dizer` aparecem embaixo, na vista: os cinco últimos. O que para alguém é o que a [cena vira em colisão](fisica.md#a-cena-vira-colisão),
e acompanha a peça que o script leva.

## De onde começa

Sem dizer nada, da cena aberta, como ela está, até com o que ainda não se gravou. Para outro começo, abra o editor com ele:

```
build/atelie/atelie fases/rua.cena.toml --comeco-em 4,-6,0.875
build/atelie/atelie fases/rua.cena.toml --comeco-cena torre.cena.toml --comeco-estado partidas/espaco-1.partida.toml
build/atelie/atelie fases/rua.cena.toml --comeco-em camera --comeco-estado heroi.vida=1 --comeco-estado 'heroi.itens=["chave"]'
```

| Opção | O que é |
|---|---|
| `--comeco-cena` | outra cena do projeto, pelo caminho a partir da pasta dele. A que está aberta continua sendo a que se edita |
| `--comeco-em` | o lugar, em metros, como `4,-6,0.875`, ou `camera`. **Jogar daqui** vale mais que ele |
| `--comeco-estado` | uma [partida guardada](salvar.md), que acaba em `.partida.toml`, ou um valor, como `heroi.vida=1`. Pode vir várias vezes, e o último vale mais |

- **O estado** vai para `[cena]` da cópia, campo por campo: o script o lê com `ler("cena", "heroi.vida")`, já no `comeco`.
- **`lugar.em` e `lugar.giro`** do estado são do herói. O lugar pedido vale mais que o da partida.
- **O lugar** põe ali a peça de `jogo.heroi`, e fica em `jogo.em` de `[cena]` para o script ler. Numa cena sem herói, só isso.
- As partidas são lidas a cada vez que se joga: mudou o arquivo, a próxima já usa.

O lugar da câmera é o do olho dela, e não o ponto para onde ela olha: de longe, o herói começa no alto, e só cai se for `corpo.solto`.

## Quando um script erra

O jogo para, a cena volta, e a vista diz o arquivo, a linha e o motivo, até o próximo clique. O editor continua aberto, e nada se perde:

```
O jogo parou. ana.lua, linha 9: mover: peca: não há peça porta
```

O mesmo vale para o laço sem fim, pelos [tetos do script](scripts.md#o-que-o-script-não-faz), e para o `comeco` que sempre põe outro script para começar:
depois de 100 voltas seguidas, o jogo para e diz qual. O teto vale também para a corrente que acabaria sozinha: cem peças, cada
uma criada pelo `comeco` da anterior, não cabem num passo só. Crie as outras no `passo`. Erro já no `comeco`, cena que não há, partida estragada ou lugar
impossível: o jogo nem começa, e diz por quê. O que só não entrou na física, como uma peça solta sem medida, não para o jogo: aparece no alto da vista.

## No código

[play.h](../editor/include/atelie/play.h) tem a sessão de jogo, sem janela nem placa de vídeo. No CMake, `atelie::play`.

```cpp
PlayFrom from;
from.at = Vec3{4, -6, 0};
std::string why = add_state(from.state, "heroi.vida=1");
auto play = Play::start(arrange.commands(), "meu-jogo", "fases/rua.cena.toml", from, why, read);  // nulo se não deu, com o motivo
if (play && !play->update(seconds)) show(play->error());    // a cada quadro; falso: um script errou
play->send("porta", {true});                                // um evento do jogo, a todos os scripts
play->shown();                                              // a cópia, para desenhar com `targets_of`, de shapes.h
play.reset();                                               // parar
```

O `Editor` entra por referência que não deixa mudar, e a cena, as fichas e a biblioteca dele são copiadas. Há também `start` só com uma cena, sem fichas. A cópia não guarda passos de desfazer, que num jogo só encheriam a memória. Os passos são
sempre iguais, e a peça que um script cria sem dizer o número ganha o próximo de uma conta, como `vela-00001`, e não um sorteado: o mesmo começo dá o mesmo
jogo. A exceção é a conta ao lado, de `pensar`: o passo em que o resultado dela chega depende da máquina. Num quadro cabem até cinco; se a máquina não dá conta, o jogo anda mais devagar.

## Testes

| Teste | O que confere | Precisa de |
|---|---|---|
| `play` | a cópia anda por script e por física e a cena fica igual byte a byte, com o desfazer e a escolha; as fichas, os comandos do jogo e as recusas do editor; outra cena, lugar, valores e partida guardada; erro no começo e no meio; cena 2D | nada |
| `editor-play` | na janela: F5, os botões, o que se tenta editar durante o jogo, com as fichas à frente e a vista atrás, o arquivo gravado igual depois, o começo pedido, o script que erra, e a foto igual à da repetição sem janela | placa de vídeo e `Xvfb` |

## Falta

- **Teclado, controle e toque não chegam aos scripts:** hoje o jogo anda sozinho, e a tecla mexe a câmera.
- Som e telas do jogo.
- Câmera do jogo: é a do editor, que só acompanha o herói.
- O começo só se escolhe pela câmera ou pelas opções de quem abre o editor: não há campo para ele na janela.
- Pausar, andar um passo e guardar o que mudou durante o jogo.
- Corpo solto é sempre uma caixa. O elevador levado por script muda de lugar de uma vez: não empurra nem carrega quem está nele.
- Cena 2D joga só com os scripts, e a vista ainda não a mostra.
- O script não pergunta nada à física, como "o que há na frente?", nem fica sabendo de uma batida.
- Criar ou apagar uma peça parada com colisão no meio do jogo, ou mudar a forma ou o tamanho de uma, refaz os corpos de todas as paradas. Só mover ou
  girar não refaz, nem criar uma solta. Ninguém mediu isso numa cena grande: para muitos tiros ou moedas, prefira esconder longe e
  trazer de volta a criar e apagar.
- Apagar uma peça e criar outra com o mesmo `numero` e o mesmo script, no mesmo passo, não recomeça o script: ele segue com o que já guardava.
