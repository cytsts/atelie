# Painéis da janela do editor

A janela do editor é dividida em painéis. Cada um tem uma aba com o nome, e você os arruma como quiser: a arrumação é guardada e volta igual ao
reabrir. A **Vista** mostra a cena em 3D, as **Propriedades** os números da peça escolhida, e as **Peças** a lista da cena, com o que se pode criar:
veja [montar.md](montar.md). O **Mapa**, na aba ao lado da vista, é onde se pinta um mapa de azulejos: veja
[montar-2d.md](montar-2d.md). Os outros ainda estão vazios; cada tarefa do marco 0.4 enche o seu.

```
build/atelie/atelie                          # a arrumação fica em ~/.config/atelie
build/atelie/atelie --arrumacao minha-pasta  # ou na pasta que você disser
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

## O arquivo

A arrumação fica em `paineis.txt`, na pasta dita. É texto, e pode ser escrito à mão:

```
atelie-paineis 1
lado 0.18
  abas 0 pecas
  pilha 0.74
    lado 0.77
      abas 0 vista mapa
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
programa não tem mais é tirado, e painel novo, que o arquivo não conhecia, entra como aba do primeiro lugar.

## De quem são as teclas

Mais de um painel tem atalhos e desfazer próprios, e cada tecla vai para um só. Os painéis formam mesas: **Vista**, **Peças** e **Propriedades** são
a da cena, e **Mapa** é outra. As teclas, a roda do mouse, **Ctrl+Z** e **Ctrl+S** são da mesa do último painel em que se clicou, enquanto ele
estiver à frente. Se outra aba o cobriu, são da primeira mesa com o painel principal à frente. Clicar num painel sem teclas não muda nada. **Esc** e
**F11** valem sempre.

Quem decide é [focus.h](../editor/include/atelie/focus.h), e só `EditorWindow::shortcuts` chama. Um painel novo com teclas acrescenta uma entrada em
`EditorWindow::list_desks`, com o que fazer ao desfazer, refazer, gravar, perder a vez e a cada quadro.

## No código

A conta e o desenho são separados, e nenhum dos dois precisa de placa de vídeo:

| Arquivo em `editor/` | O que faz |
|---|---|
| [dock.h](../editor/include/atelie/dock.h) | a árvore, o encaixe, o arrasto, o tamanho mínimo e o arquivo. Não conhece janela |
| [dock_view.h](../editor/include/atelie/dock_view.h) | desenha a arrumação com o [pincel](../motor/LEIA-ME.md) e pede a você o miolo de cada painel |
| [editor_window.h](../editor/include/atelie/editor_window.h) | a janela: liga o mouse à arrumação pelas ações do motor, e guarda quando muda |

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

O `editor` usa uma tela virtual: nada aparece nem mexe na sua. Sem placa, roda como `editor-no-card`, na imitada pelo processador.

## Falta

- Fechar um painel, abrir de novo e soltar um painel numa janela só dele.
- Guardar o tamanho e o lugar da janela.
- Letra de tamanho fixo: hoje ela acompanha o tamanho da janela, como tudo o que o pincel desenha.
- O cursor não muda em cima da divisória, e não há como mover painel só com o teclado.
