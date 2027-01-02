# Montar em 2D: a cena e o mapa na janela

O painel **Mapa** da janela do editor abre um [mapa de azulejos](mapa-de-azulejos.md) e deixa pintar nele com o mouse: pincel, borracha e balde, a
camada em que se pinta, e a grade por cima. Tudo passa pelos mesmos [comandos](mapa-de-azulejos.md#comandos) que a ferramenta e os agentes usam, e se
desfaz. Por enquanto no Linux.

```
build/atelie/atelie fases/ilha.mapa.toml                       # abre o mapa
build/atelie/atelie fases/ilha.mapa.toml fases/rua.cena.toml   # o mapa e uma cena, cada um no seu painel
```

O mapa e a folha já têm de existir: `build/nucleo/mapa --novo` cria o mapa e diz qual é a folha, [assim](mapa-de-azulejos.md#comandos). A folha, em PNG
ou JPEG, fica a partir da pasta do projeto: a primeira que tem o `projeto.toml`, subindo a partir do mapa; sem nenhuma, a do próprio mapa. Se ela não
abre, ou se é um atalho para fora dessa pasta, o editor diz qual é, no terminal, e sai com erro.

| Para | Faça |
|---|---|
| pintar | clique, ou arraste com o botão apertado; do primeiro ao último lugar é um passo só |
| apagar | **X**, ou o botão **Apagar**, e o mesmo gesto |
| encher uma área | **B**, ou **Balde**, e clique nela |
| voltar ao pincel | **P**, ou **Pincel** |
| escolher o que se pinta | clique num terreno, que acerta a borda sozinho, ou num azulejo da folha |
| trocar de camada | clique nela, ou **Page Up** e **Page Down** |
| esconder ou mostrar uma camada | clique na bolinha, à direita do nome: cheia, aparece; vazada, está escondida |
| criar uma camada | **+ Camada nova**: nasce por cima das outras, já escolhida |
| ligar e desligar a grade | **G**, ou **Grade** |
| aproximar e afastar | a roda do mouse, no lugar em que o ponteiro está |
| arrastar a vista | **Shift** e arraste, ou **W A S D** e as setas |
| enquadrar o mapa todo | **F** |
| desistir no meio de um traço | **Esc** |
| desfazer e refazer | **Ctrl+Z** e **Ctrl+Shift+Z** (ou **Ctrl+Y**) |
| gravar | **Ctrl+S** |

Se outro programa mudou o arquivo depois que você o abriu, **Ctrl+S** recusa e o aviso diz: nada do que está lá se perde. Mude o nome do que está lá e
grave de novo, ou abra o mapa outra vez para partir dele.

A roda em cima da coluna da esquerda passa a lista que está sob o ponteiro. Em cima do mapa aparecem a camada, o lugar sob o ponteiro e o último aviso.

## A cena na vista

`build/atelie/atelie cenas/vila.cena.toml` abre a cena 2D na **Vista**, desenhada pelo mesmo código do jogador: imagens, camadas, ordem, mapas, e a
paralaxe e os quadros parados no começo. Scripts e eventos não rodam: o que eles criam só aparece no jogo. O retângulo fino é o que a câmera do
jogo mostra. Quem não tem imagem, como gatilho, som e script, aparece como uma marca com o nome.

| Para | Faça |
|---|---|
| escolher | clique: vale a peça que se vê por cima, e o transparente não conta. A que está tapada se escolhe no painel **Peças** |
| mover | arraste a escolhida; para na grade. **Ctrl** a solta dela |
| girar | arraste a bolinha, de 15 em 15 graus; **Ctrl** solta |
| duplicar, apagar | **Ctrl+D**, **Delete** |
| criar | no painel **Peças**, e clique na vista |
| andar | botão do meio, **Shift** e arraste, arraste fora da escolhida, ou **W A S D** e as setas |
| aproximar | a roda, no lugar do ponteiro |
| enquadrar | **F**: a escolhida; sem nenhuma, a cena toda. **C** volta à câmera do jogo |
| ver a grade, esconder as marcas | **G**, **M** |

A imagem, a folha de quadros ou o mapa que outro programa grava aparece na vista em meio segundo. A imagem que não abre, porque ainda está pela metade,
não tira da tela a de antes.

A grade é a `grade.passo` da cena, em pontos; sem ela, meio azulejo do mapa ou, sem mapa, um décimo de metro.

## O que o jogo entende

Os quatro botões do alto da coluna trocam o que se pinta. Os três últimos são o [mapa que o jogo entende](mapa-para-o-jogo.md); por cima do mapa aparece o
que já está dito, e cada clique ou arrasto é um passo.

| Página | Para | Faça |
|---|---|---|
| **Regras** | fechar um lado, machucar, pôr balcão, escada ou marca | escolha o botão e clique num lugar do mapa, num terreno ou num azulejo da folha. De novo, tira |
| | mudar o dano ou a palavra da marca | clique no campo, escreva e **Enter** |
| | tirar tudo de um azulejo | **Apagar**, e clique nele |
| **Regiões** | criar, e dizer quem aparece | **+ Região nova**, e os campos: os nomes se separam com vírgula |
| | pintar, apagar e encher | as mesmas ferramentas dos azulejos |
| **Mapas** | criar uma passagem | arraste no mapa, ou clique num lugar. Clicar numa que há a escolhe; com **Apagar**, a tira |
| | dizer aonde ela leva | **Chegada**, e clique no lugar. Se é em outro mapa, abra-o antes na árvore: depois do clique, a janela volta. Se a mão treme e o clique vira arrasto, vale onde apertou |
| | dizer para que lado se chega olhando | **Chega olhando**, até aparecer o lado |
| | dizer o tamanho do mapa | **Tamanho**, e arraste o retângulo |
| | fazer o mapa dar a volta | **Volta lados** e **Volta alto** |
| | abrir outro mapa do projeto | clique nele na árvore. Cada mapa guarda os passos dele, e se grava por si, com **Ctrl+S**. O que tem `*` mudou e não foi gravado. O que é atalho para fora da pasta do projeto não entra na árvore |
| | pôr este mapa dentro de outro | **Dentro de**, e clique no outro; nele mesmo, fica solto |
| **Azulejos** | dar profundidade a uma camada | **Fundo**: 0.75, 0.5, 0.25, 0 e de volta |

A regra posta num lugar do mapa vale para o azulejo, em todo lugar em que ele aparece; se ele é de um terreno, vale para o terreno inteiro. Para mudar só
um azulejo de um terreno, clique nele na folha. Por cima do mapa, a barra vermelha é o lado fechado, o número é o dano, **B** é balcão, **E** é escada e
`*` é marca. O que está errado na árvore dos mapas aparece numa linha, no alto da página **Mapas**. Camada de fundo se pinta onde ela aparece, com a grade
dela. No mapa que dá a volta, pinta-se em qualquer das vezes em que ele aparece.

## O que é um passo

- **O traço inteiro.** Enquanto o botão está apertado, o que se vê é uma prova: nada foi ao mapa. Solto, vira um lote de comandos e um passo. **Esc**,
  ou **Ctrl+Z** no meio, larga o traço, e o resto do arrasto não conta.
- **O ponteiro rápido não deixa buraco:** entre dois quadros, o traço anda lugar por lugar, só pelos lados, e um caminho ou muro sai ligado.
- **Trocar de camada e ligar a grade também são passos,** embora não vão para o arquivo: **Ctrl+Z** devolve a camada em que se pintava. Como todo
  passo novo, eles apagam o que havia para refazer: depois de desfazer, refaça antes de trocar de camada. Ferramenta, tinta,
  página e vista não são passos, nem o dano e a marca que se vai pôr.
- **O que não mudou nada não é passo,** como pintar grama onde já há grama.
- Desfeitos todos, o mapa é o do começo. O arquivo gravado volta igual, byte a byte, se já estava na forma em que o Ateliê o escreve, como os que a
  ferramenta `mapa` grava. O escrito à mão de outro jeito, com outra ordem ou outros espaços, sai arrumado já no primeiro **Ctrl+S**.

Em camada escondida não se pinta: o aviso diz. O balde não sai do retângulo do que já foi pintado, como no
[comando](mapa-de-azulejos.md#comandos).

## De quem são as teclas

Com a cena, as [fichas](fichas.md#na-janela) e o mapa abertos, as teclas, a roda, o desfazer e o gravar são do painel em que se clicou por último,
enquanto ele estiver à frente. **Ctrl+Z** no mapa nunca desfaz a cena nem uma ficha, e **Delete** nele não apaga peça. [Jogando](jogar.md), o mapa
fica apagado: não se pinta nem se grava até parar. A regra inteira, e como um painel novo entra nela, está em
[paineis.md](paineis.md#de-quem-são-as-teclas).

## No código

| Arquivo em `editor/` | O que faz |
|---|---|
| [flat_desk.h](../editor/include/atelie/flat_desk.h), [flat_view.h](../editor/include/atelie/flat_view.h) | a cena 2D na vista: as contas, e o desenho. As imagens são postas pelo [stage.h](../jogador/include/atelie/stage.h), o do jogador |
| [map_desk.h](../editor/include/atelie/map_desk.h) | as contas: o ponteiro vira lugar, o traço, os passos, a câmera, as linhas da grade e onde fica cada botão. Sem janela nem placa |
| [map_panel.h](../editor/include/atelie/map_panel.h) | o painel: lê o mapa e a folha, liga o mouse e as teclas, e desenha |

```cpp
MapDesk desk(map, 96);                                 // o mapa, e quantos azulejos a folha tem
desk.resize(800, 600);                                 // a tela, em pontos
desk.ink = {"grama"}, desk.tap({40, 40});              // um clique
desk.drag(held, from, at);                             // a cada quadro, como vem de `actions.drag`
desk.choose_layer("cima"), desk.undo();
```

Cada traço anda numa cópia do mapa, feita quando ele começa.

## Testes

| Teste | O que confere | Precisa de |
|---|---|---|
| `paint` | o traço num passo só, sem buraco e com a borda certa; largar, desfazer no meio, o balde, as camadas, a grade, o zoom, a coluna, e quem recebe as teclas | nada |
| `editor-paint` | com o mouse e o teclado: pinta, apaga, enche, troca, cria e esconde camada, grava e confere o arquivo lugar por lugar; desfaz tudo e ele volta igual; as teclas de um painel não mexem no outro; e a cor de cada azulejo na foto | placa de vídeo e `Xvfb` |
| `editor-world` | com o mouse e o teclado: dano, lado fechado, região com nomes escritos, passagem que chega em outro mapa, fundo e volta; o arquivo gravado, o desfazer até o começo, e a foto | placa de vídeo e `Xvfb` |
| `flat`, `editor-flat` | a cena 2D na vista: cada gesto, e o desfazer até o arquivo igual, byte a byte | nada; placa e `Xvfb` |
| `editor-flat-photos` | a vista contra a foto do jogador, ponto por ponto, em cinco demos | placa de vídeo |
| `editor-root` | a arte de subpasta, e o erro dito no terminal, sem caixa na tela | placa de vídeo e `Xvfb` |

O de janela usa uma tela virtual. Sem placa, roda como `editor-paint-no-card` e `editor-world-no-card`, na imitada pelo processador.

## Falta

- Mudar o lugar ou o nome de uma passagem, e apagar uma região: hoje a passagem se refaz, e a região se tira no arquivo.
- A árvore é lida ao abrir o editor: mapa criado depois, por fora, só aparece ao reabrir.
- Criar o mapa, escolher a folha e criar terreno pela janela: hoje é pela ferramenta `mapa`.
- Mudar o nome e a ordem de uma camada, e apagar uma.
- Pintar um retângulo arrastando, pegar com o mouse o azulejo que já está no mapa, copiar e colar um pedaço.
- Na vista: pôr uma imagem da pasta arrastando, mudar o tamanho com o mouse e escolher várias peças.
- O desfazer do mapa não tem teto, e os passos se perdem ao fechar.
- Numa gravação de `--gravar` repetida sem janela, não há ponteiro: a roda aproxima pelo meio, e não passa as listas da coluna.
- Não foi medido quanto demora começar um traço num mapa muito grande, por causa da cópia.
