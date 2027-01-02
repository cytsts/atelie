# Painéis da janela do editor

A janela do editor é dividida em painéis. Cada um tem uma aba com o nome, e você os arruma como quiser: a arrumação é guardada e volta igual ao
reabrir. A **Vista** mostra a cena em 3D, as **Propriedades** os números da peça escolhida, e as **Peças** a lista da cena, com o que se pode criar:
veja [montar.md](montar.md). Atrás da Vista, o **Mapa** é onde se pinta um mapa de azulejos, em [montar-2d.md](montar-2d.md), e as **Fichas** têm a
tabela das [fichas do jogo](fichas.md#na-janela). Em **Eventos** se montam os [eventos e as conversas](eventos.md#na-janela). Em **Arquivos** se [abre e se arruma o projeto](#os-arquivos). A **Conversa** ainda está vazia.

```
build/atelie/atelie                          # a arrumação fica em ~/.config/atelie
build/atelie/atelie meu-jogo                 # a pasta de um jogo: a cena em que ele começa, as fichas e os eventos
build/atelie/atelie --arrumacao minha-pasta  # ou na pasta que você disser
build/atelie/atelie --fichas minhas-fichas   # e as fichas do jogo dessa pasta na aba Fichas
```

| Para | Faça |
|---|---|
| mudar o tamanho | arraste a divisória entre dois painéis |
| levar um painel para outro lugar | arraste a aba dele; a área que acende é onde ele vai cair |
| pôr ao lado de outro | solte perto da borda desse outro: ele dá metade do lugar |
| pôr na borda da janela | solte junto da borda dela: o painel fica com um quarto da janela, de ponta a ponta |
| juntar como abas | solte no meio de outro painel, ou na faixa das abas dele |
| trazer uma aba para a frente | clique nela |
| desistir no meio do arrasto | **Esc**: o painel fica onde estava, e a aba que estava à frente volta para a frente |

Nenhum painel fica menor que 160 × 120, fora a faixa das abas, na unidade do pincel (uma janela de 16 por 9 tem 1920 × 1080 delas): a divisória
para ali, e um painel não cai onde não cabem dois. **F11** põe a janela em tela cheia.

O **teclado** é de um painel por vez, o último em que se clicou: veja [de quem são as teclas](#de-quem-são-as-teclas).

## Os arquivos

O painel **Arquivos** mostra a pasta do projeto, e o que outro programa criar ou tirar dela aparece em um segundo. Um clique abre uma pasta; num
arquivo, abre a cena, o mapa, as fichas ou o evento no painel dele, e um script ou outro texto no seu editor de texto. O que não abre diz por quê,
ali mesmo. **Setas** e **Enter** fazem o mesmo; **F2** muda o nome, e **Del** manda para a lixeira.

| Botão | O que faz |
|---|---|
| **Criar** | cena, mapa, evento, script, texto ou pasta, dentro da pasta escolhida |
| **Mudar o nome** | diz quem cita o arquivo, e troca neles se você quiser: só o caminho inteiro, entre aspas. O resto ele aponta, e você confere |
| **Lixeira** | manda para a do sistema, de onde se traz de volta; nada se apaga. Em outro disco, é a lixeira daquele disco |
| **Novo projeto** | pergunta o nome, o molde (2D simples, demo de mesa ou de ação) e onde criar a pasta, e abre o jogo. Pasta que já existe é recusada |
| **Abrir projeto** e **Guardar cena como** | pela janela de arquivos do sistema; onde ela não existe, escreve-se o caminho. Desistir não muda nada |
| **Editor de texto** | o comando do seu, como `code -g {arquivo}:{linha}`; vazio, é o programa do sistema. Fica em `editor-de-texto.txt`, ao lado de `paineis.txt` |

Trocar de cena ou de projeto, ou fechar a janela, com algo por gravar pergunta antes: gravar, descartar ou ficar. Nada sai da pasta do projeto:
atalho para fora e caminho com `..` são recusados. No código, `EditorWindow::open_file` abre qualquer arquivo do projeto, e na linha pedida.

## O arquivo

A arrumação fica em `paineis.txt`, na pasta dita. É texto, e pode ser escrito à mão:

```
atelie-paineis 1
lado 0.18
  abas 0 pecas
  pilha 0.74
    lado 0.77
      abas 0 vista mapa fichas eventos
      abas 0 propriedades
    abas 0 arquivos conversa
```

- A primeira linha diz o formato e a versão dele.
- Depois vem um nó por linha, o pai antes dos dois filhos. O recuo é só para quem lê.
- `lado 0.18` divide em esquerda e direita, e `pilha 0.74` em cima e embaixo. O número é a parte que fica com o primeiro filho.
- `abas 0 arquivos conversa` é um lugar com dois painéis. O número diz qual está à frente, contando do zero.

O arquivo é gravado a cada mudança, inteiro e de uma vez: se o programa cair no meio, fica o de antes.

**Arquivo estragado não derruba o editor.** Se a primeira linha é de outra versão, se uma linha não se entende, se falta ou sobra nó, se o mesmo
painel aparece duas vezes ou se o arquivo passa de 64 KB, vale a arrumação padrão, e a sua volta a ser gravada na primeira mudança. Painel que o
programa não tem mais é tirado, e painel novo, que o arquivo não conhecia, entra como aba junto de quem
divide o lugar com ele na arrumação padrão: o **Mapa**, as **Fichas** e os **Eventos**, com a **Vista**. Sem nenhum desses, no primeiro lugar.

## De quem são as teclas

Cada tecla vai para um painel só. Eles formam cinco mesas:

| Mesa | Painéis | Ctrl+Z e Ctrl+Y | Ctrl+S | Esc | Ao perder a vez |
|---|---|---|---|---|---|
| a cena | **Vista**, **Peças** e **Propriedades** | a fila da cena e das fichas | grava a cena | larga o arrasto, o campo e a peça que se ia pôr | o mesmo que **Esc** |
| as fichas | **Fichas** | a mesma fila | grava a cena: as fichas já vão para o disco a cada mudança | fecha a célula sem mudar a ficha | manda o que estava na célula |
| os eventos | **Eventos** | a mesma fila | grava a cena: os eventos já vão para o disco a cada mudança | fecha o campo, ou desiste do comando pela metade | usa o que estava no campo |
| o mapa | **Mapa** | a fila do mapa que está à frente | grava esse mapa | larga o traço, o campo aberto e a chegada que se ia apontar | o mesmo |
| os arquivos | **Arquivos** | nada: o que foi para a lixeira volta por ela | grava a cena | nada | nada |

As teclas e a roda do mouse são da mesa do último painel em que se clicou, enquanto ele estiver à frente. Se outra aba o cobriu, são da primeira mesa
com o painel principal à frente. Clicar num painel sem teclas não muda nada. **F5** e **F11** valem sempre; com uma aba sendo arrastada, o **Esc** é
dela. [Jogando](jogar.md), nenhuma mesa recebe teclas.

Quem decide é [focus.h](../editor/include/atelie/focus.h), e só `EditorWindow::turn` pergunta. Um painel novo com teclas acrescenta uma entrada em
`EditorWindow::list_desks`, com o que fazer em cada coluna da tabela e a cada quadro. As letras do quadro já vêm lidas, com o acento: quem tem campo de
escrever usa essas, e não lê de novo.

## No código

A conta e o desenho são separados, e nenhum dos dois precisa de placa de vídeo:

| Arquivo em `editor/` | O que faz |
|---|---|
| [dock.h](../editor/include/atelie/dock.h) | a árvore, o encaixe, o arrasto, o tamanho mínimo e o arquivo. Não conhece janela |
| [dock_view.h](../editor/include/atelie/dock_view.h) | desenha a arrumação com o [pincel](../motor/LEIA-ME.md) e pede a você o miolo de cada painel |
| [editor_window.h](../editor/include/atelie/editor_window.h) | a janela: liga o mouse à arrumação pelas ações do motor, e guarda quando muda |
| [map_panel.h](../editor/include/atelie/map_panel.h) | o miolo do painel do mapa: [montar-2d.md](montar-2d.md#no-código) |
| [card_table.h](../editor/include/atelie/card_table.h) | o miolo do painel das fichas: a tabela, a célula aberta e o desenho. Também não conhece janela |
| [event_panel.h](../editor/include/atelie/event_panel.h) | o miolo do painel dos eventos: a lista, as páginas, os campos e a conversa. Também não conhece janela |

Para pôr um painel novo, acrescente o nome dele em `EditorWindow`, em [editor_window.cpp](../editor/src/editor_window.cpp), e desenhe o miolo em
`paint_panel`. O nome que vai para o arquivo não tem espaço nem acento; o título da aba pode ter. O miolo de um painel pode ficar sem fundo, para
mostrar o que a placa de vídeo já desenhou ali: são os nomes do último parâmetro de `draw_dock`, e é assim que a
vista mostra a cena, e o mapa, os azulejos.

Quem quiser os painéis em outro programa usa só as duas primeiras:

```cpp
Dock dock({{"mapa", "Mapa"}, {"notas", "Notas"}}, "atelie-paineis 1\nlado 0.7\nabas 0 mapa\nabas 0 notas\n");
dock.load(folder);                                            // se não houver arquivo que se entenda, fica a padrão
dock.place({0, 0, brush.width, brush.height});                // a cada quadro
if (dock.drag(held, from_x, from_y, x, y)) dock.save(folder); // o arrasto, como vem de `actions.drag`
draw_dock(brush, dock, [&](const std::string& panel, Rect body) { /* o miolo */ });
```

## Testes

| Teste | O que confere | Precisa de |
|---|---|---|
| `dock` | encaixe nos quatro lados e como aba, divisória e mínimo, arrasto, arquivo que volta igual, mais de vinte arquivos estragados, e o que o pincel recebe | nada |
| `editor` | com o mouse: puxa a divisória, arrasta um painel, fecha, reabre e confere o lugar e a foto; arquivo estragado dá a padrão | placa de vídeo e `Xvfb` |
| `editor-desks` | as três mesas em seguida: escreve numa ficha, pinta o mapa, move uma peça, desfaz, grava e joga, e só muda a mesa em uso | placa de vídeo e `Xvfb` |

Os dois de janela usam uma tela virtual: nada aparece nem mexe na sua. Sem placa, rodam como `editor-no-card` e `editor-desks-no-card`, na imitada pelo processador. Os testes da
tabela das fichas, `card_table` e `editor_cards`, estão em [fichas.md](fichas.md#testes).

## Falta

- Fechar um painel, abrir de novo e soltar um painel numa janela só dele.
- Guardar o tamanho e o lugar da janela.
- Letra de tamanho fixo: hoje ela acompanha o tamanho da janela, como tudo o que o pincel desenha.
- O cursor não muda em cima da divisória, e não há como mover painel só com o teclado.
