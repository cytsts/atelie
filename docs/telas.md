# Telas do jogo

Menu, opções, placar e pausa. A tela é um arquivo de texto, ou é montada pelo script, e atende igual ao dedo, ao mouse, ao teclado e ao controle.
Ela se ajeita em janela de qualquer tamanho, e nada fica sob o recorte da câmera nem nas bordas de gesto.

```
build/telas/telas                                              # o exemplo: começo, opções, placar e pausa
build/telas/telas --tela 450x900 --recorte 0,60,0,30           # em pé, com um recorte de 60 pontos em cima e 30 embaixo
```

## O arquivo

Cada tela é um `NOME.tela.toml`. Uma coisa por trecho, na ordem em que aparecem, e a caixa antes do que está nela.

```toml
# O menu do começo.
[tela]
formato = 1
comeca = "jogar"

[menu]
tipo = "caixa"
largura = 620

[nome]
tipo = "texto"
em = "menu"
texto = "Ilha dos Limões"
tamanho = "titulo"

[jogar]
tipo = "botao"
em = "menu"
texto = "Jogar"

[som]
tipo = "deslizante"
em = "menu"
texto = "Som"
valor = 70
passo = 5
```

O trecho `[tela]` é obrigatório, e diz como ela se porta:

| Campo | O que é | Sem ele |
|---|---|---|
| `formato` | a versão do formato: `1` | é recusado |
| `fundo` | quanto escurece o que está atrás, de 0 a 1 | `0.6` |
| `prende` | fica com todo toque e toda tecla. `false` no placar: só os botões dele recebem, e o jogo segue por baixo | `true` |
| `comeca` | quem começa com o foco | o primeiro |
| `volta` | quem o **Esc** e o **B** acionam | fecham a tela, se houver outra por baixo |

Os outros trechos têm um `tipo` e, em `em`, a caixa em que ficam:

| Tipo | O que é |
|---|---|
| `caixa` | guarda os outros, um embaixo do outro ou, com `linha = true`, lado a lado. A que não está dentro de outra tem uma `ancora`, e **rola** se não couber |
| `texto` | um ou mais parágrafos; quebra sozinho na largura, e `\n` muda de linha |
| `botao` | um texto e, se quiser, uma figura |
| `lista` | linhas que rolam, e uma delas é a escolhida |
| `abas` | guarda uma `aba` para cada parte; só a da frente aparece |
| `aba` | guarda o que aparece quando ela está à frente |
| `imagem` | uma figura, sem mudar de proporção. Não atende a toque |
| `botao-figura` | uma figura inteira que se aciona, com texto por cima se quiser. Sem figura, é um quadro liso |
| `grade` | casas do mesmo tamanho, em linhas e colunas. Só guarda `imagem` e `botao-figura` |
| `fileira` | os mesmos dois, lado a lado, como cartas na mão. Os que não cabem se cobrem |
| `deslizante` | um número entre dois limites |
| `ligar` | sim ou não |

| Campo | Em que tipo | O que é | Sem ele |
|---|---|---|---|
| `texto` | `texto`, `botao`, `aba`, `deslizante`, `ligar`, `imagem`, `botao-figura` | o que está escrito; na figura, por cima dela e do tamanho dela | vazio |
| `itens` | `lista` | as linhas, como `["Praia", "Gruta"]` | nenhuma |
| `escolhido` | `lista` | a linha escolhida, contada do **um**, como no Lua; zero é nenhuma | `0` |
| `linhas` | `lista` | quantas linhas aparecem de uma vez | `6` |
| `escolhida` | `abas` | a aba à frente, pelo nome | a primeira |
| `valor` | `deslizante` | onde o controle está | o menor |
| `de` | `deslizante` | o menor valor | `0` |
| `ate` | `deslizante` | o maior valor | `100` |
| `passo` | `deslizante` | de quanto em quanto anda | `1` |
| `ligado` | `ligar` | se está ligado | `false` |
| `escolhido` | `imagem`, `botao-figura` | tem a marca de escolhido: a beira verde | `false` |
| `destaque` | `imagem`, `botao-figura` | tem a marca de destaque, azul, como a casa aonde a peça pode ir | `false` |
| `figura` | `imagem`, `botao`, `botao-figura` | o arquivo, a partir da pasta do projeto, como `"arte/pecas.png"`; ou o número, na pasta do pincel | nenhuma |
| `recorte` | `imagem`, `botao`, `botao-figura` | o pedaço da figura: `[x, y, largura, altura]`, em pontos dela | ela inteira |
| `casa` | o que está na `grade` | em que casa fica, contada do um, da esquerda para a direita e de cima para baixo | a próxima |
| `linhas` | `grade` | quantas linhas de casas, até 50 | `3` |
| `colunas` | `grade` | quantas colunas, até 50 | `3` |
| `proporcao` | `grade` | a largura da casa dividida pela altura: `1` é quadrada | `1` |
| `vao` | `grade` | o espaço entre as casas | `0` |
| `largura` | `caixa`, `grade`, `imagem`, `botao-figura` | em unidades do pincel: 1920 é a largura de uma janela de 16 por 9. A da grade é a maior | `720`, `720`, `240` e `240` |
| `altura` | `imagem`, `botao-figura` | nas mesmas unidades. Na grade, largura e altura só dizem a proporção; sem elas, a figura ocupa a casa | `240` |
| `ancora` | `caixa` de fora | `centro`, `cima`, `baixo`, `esquerda`, `direita`, `cima-esquerda`, `cima-direita`, `baixo-esquerda` ou `baixo-direita`. Uma caixa em cada lugar | `centro` |
| `linha` | `caixa` | o que está nela vai lado a lado | `false` |
| `moldura` | `caixa` | tem fundo e margem | `true` |
| `tamanho` | `texto` | `corpo`, `titulo` ou `pequeno` | `corpo` |
| `lado` | `texto` | `esquerda`, `centro` ou `direita` | `esquerda` |
| `visivel` | todos | aparece, e ocupa lugar | `true` |
| `ativo` | os que se acionam | pode ser usado | `true` |

Arquivo com defeito é recusado inteiro, e cada defeito vem com a linha: `linha 31, fases: não há antes disto uma caixa chamada outra`.

## No jogo

```cpp
#include "atelie/screen_keys.h"
#include "atelie/screen_script.h"
#include "atelie/screen_view.h"

Screens screens;
ScreenKeys keys{actions};                                   // `actions` é a do programa
for (const std::string& wrong : screens.load("telas")) return fail(wrong);  // ao abrir: a pasta inteira
screens.open("inicio");

// em update()
if (!screens.grabs()) { /* o jogo anda, e lê as teclas dele */ }
const Area a = safe_area();                                 // é a plataforma que diz
brush.begin(width(), height());
screens.space = screen_space(brush, {a.x, a.y, a.width, a.height}, actions.mm);
const auto events = screens.update(keys.read(screens, dt, Vec2{Mouse::x(), Mouse::y()}));
send(*script, events);                                      // ou percorra: e.control é o nome, e.value o valor

// em draw(), depois de brush.begin e do que fica atrás
draw_screens(brush, screens);
```

No CMake: `target_link_libraries(jogo PRIVATE atelie::script)`, ou `atelie::core` sem o script. O jogo pergunta `grabs()` **antes** de as telas andarem:
assim a batida de Esc que fecha a pausa não a abre de novo.

As cores e os tamanhos de todas as telas estão em `screens.theme`, num lugar só: [screens.h](../nucleo/include/atelie/screens.h).

## No script

```lua
function comeco()
  criar_tela("pausa")
  abrir_tela("pausa")
  por_na_tela{nome = "quadro", tipo = "caixa", largura = 560}
  por_na_tela{nome = "seguir", tipo = "botao", em = "quadro", texto = "Continuar"}
end

function acionou(nome, valor, tela)
  if nome == "seguir" then fechar_tela() end
end
```

`acionou` recebe o **nome** do que foi acionado, o valor e a tela. O botão manda `true`; a lista, o número da linha; as abas, o nome da aba; o
`deslizante` e o `ligar`, o valor novo, a cada mudança.

| Função | Argumentos | O que faz |
|---|---|---|
| `abrir_tela` | `tela` | abre por cima das outras |
| `fechar_tela` | (`tela`) | fecha, e devolve se estava aberta; sem ela, a de cima |
| `tela_aberta` | | devolve o nome da que está por cima, ou `nil` |
| `criar_tela` | `tela` | faz uma vazia; a que tinha este nome é trocada |
| `por_na_tela` | `nome`, `tipo`, (`em`), (os campos), (`tela`), (`posicao`) | põe mais uma coisa: no fim, ou no lugar dito, contado do um entre as que estão na mesma caixa |
| `mover_na_tela` | `nome`, `posicao`, (`tela`) | muda o lugar dela entre as da mesma caixa, com o que está dentro |
| `mudar_na_tela` | `nome`, `campo`, `valor`, (`tela`) | muda um campo. Com o nome `tela`, muda `fundo`, `prende`, `comeca` ou `volta` |
| `ler_da_tela` | `nome`, `campo`, (`tela`) | devolve o valor, ou `nil` |
| `tirar_da_tela` | `nome`, (`tela`) | tira, com o que está dentro |

Sem `tela`, vale a de cima. Isto não passa pelos comandos da cena: não há desfazer, e não vai para o arquivo.

## Como se usa

| Para | Teclado | Controle | Mouse e dedo |
|---|---|---|---|
| andar entre as coisas | setas ou **W** **A** **S** **D** | direcional ou alavanca | passar por cima, com o mouse |
| acionar | **Enter** ou **Espaço** | **A** | tocar e soltar em cima |
| voltar | **Esc** | **B** | |
| trocar de aba | **Q**, **E** ou **Tab**; com o foco nelas, as setas | **L1** e **R1** | tocar na aba |
| mudar o número | setas para os lados | o mesmo | arrastar, ou tocar no lugar |
| rolar | o foco leva junto; sem foco para onde ir, as setas rolam | o mesmo | arrastar, ou a roda |

Direção segurada se repete depois de 0,4 segundo. Sair de cima antes de soltar desiste. Tecla e dedo que já estavam apertados quando a tela abriu não a
acionam.

## Em qualquer janela

- **Área segura.** `Program::safe_area()` diz a parte sem recorte nem borda de gesto, e as caixas ficam dentro dela. No Linux é a janela inteira;
  `--recorte ESQUERDA,CIMA,DIREITA,BAIXO` tira pontos de cada lado, para ver como fica. Só o escuro do fundo vai até a borda.
- **Dedo.** O que se toca nunca tem menos de 9 mm de altura, pela medida que a tela informa. Na janela pequena tudo cresce junto, também a letra.
- **Não coube.** A caixa estreita, o que está lado a lado passa a ficar um embaixo do outro, e o que ainda sobra rola. As caixas de cima e de baixo
  nunca passam por cima das do meio.

## Quanto custa

Um quadro da tela de opções, com abas, lista e botões, leva 28 µs de processador, da leitura da entrada à lista do que desenhar, num computador de mesa.
Na placa de vídeo, as três telas do exemplo levam de 0,05 a 0,07 ms em 1920 por 1080. `atelie_screens_test` mostra o primeiro número ao rodar, e
`build/telas/telas --sem-janela --provas PASTA` grava o segundo em `tempos.txt`.

## Testes

| Teste | O que confere | Precisa de |
|---|---|---|
| `screens` | o arquivo e os defeitos com a linha; cinco telas em onze janelas: nada fora da área segura, nada por cima de nada, alvo de 9 mm e tudo ao alcance das setas; a mesma volta por dedo, teclado, controle e alavanca aciona o mesmo; rolar, desistir, placar por cima do jogo; o script | nada |
| `screens_drawn` | as fotos em três tamanhos: o recorte fica limpo, cada coisa é desenhada onde a conta diz, e o que rola não vaza da caixa | placa de vídeo |
| `screens_window` | na janela: o mouse e o teclado acionam, e a foto é a mesma de sem janela | placa de vídeo e `Xvfb` |

`screens_drawn` e `screens_window` rodam também com `-no-card`, na placa imitada pelo processador.

## Falta

- Escrever com o teclado: não há campo de texto, nem teclado na tela.
- O Android ainda não diz a área segura dele. Quando a janela do celular entrar, é só devolvê-la em `Program::safe_area()`.
- Lista que continua andando depois de o dedo soltar.
- Um dedo por vez em cada tela. Direcional desenhado na tela se faz com `Source::touch`, das [ações](../motor/LEIA-ME.md).
- O controle foi testado com batidas simuladas, e não com um aparelho.
