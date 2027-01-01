# Montar em 2D: pintar o mapa na janela

O painel **Mapa** da janela do editor abre um [mapa de azulejos](mapa-de-azulejos.md) e deixa pintar nele com o mouse: pincel, borracha e balde, a
camada em que se pinta, e a grade por cima. Tudo passa pelos mesmos [comandos](mapa-de-azulejos.md#comandos) que a ferramenta e os agentes usam, e se
desfaz. Por enquanto no Linux.

```
build/atelie/atelie fases/ilha.mapa.toml                       # abre o mapa; a pasta dele vale como a do projeto
build/atelie/atelie fases/ilha.mapa.toml fases/rua.cena.toml   # o mapa e uma cena, cada um no seu painel
```

O mapa e a folha já têm de existir: `build/nucleo/mapa --novo` cria o mapa e diz qual é a folha, [assim](mapa-de-azulejos.md#comandos). A folha, em PNG
ou JPEG, fica a partir da pasta do mapa. Se ela não abre, ou se é um atalho para fora dessa
pasta, o editor diz qual é e não abre.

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

## O que é um passo

- **O traço inteiro.** Enquanto o botão está apertado, o que se vê é uma prova: nada foi ao mapa. Solto, vira um lote de comandos e um passo. **Esc**,
  ou **Ctrl+Z** no meio, larga o traço, e o resto do arrasto não conta.
- **O ponteiro rápido não deixa buraco:** entre dois quadros, o traço anda lugar por lugar, só pelos lados, e um caminho ou muro sai ligado.
- **Trocar de camada e ligar a grade também são passos,** embora não vão para o arquivo: **Ctrl+Z** devolve a camada em que se pintava. Como todo
  passo novo, eles apagam o que havia para refazer: depois de desfazer, refaça antes de trocar de camada. Ferramenta, tinta e vista não são passos.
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

O de janela usa uma tela virtual. Sem placa, roda como `editor-paint-no-card`, na imitada pelo processador.

## Falta

- Criar o mapa, escolher a folha e criar terreno pela janela: hoje é pela ferramenta `mapa`.
- Mudar o nome e a ordem de uma camada, e apagar uma.
- Pintar um retângulo arrastando, pegar com o mouse o azulejo que já está no mapa, copiar e colar um pedaço.
- Pôr imagens soltas e peças de uma cena 2D: o painel mostra só o mapa.
- O desfazer do mapa não tem teto, e os passos se perdem ao fechar. Fechar com mudança sem gravar não avisa.
- Numa gravação de `--gravar` repetida sem janela, não há ponteiro: a roda aproxima pelo meio, e não passa as listas da coluna.
- Não foi medido quanto demora começar um traço num mapa muito grande, por causa da cópia.
