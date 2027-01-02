# Montar a cena: criar, escolher, mover e alinhar

Na janela do editor, a **Vista** mostra a cena em 3D. Nela você escolhe uma peça, move e gira pelas alças ou por número, e ela para na grade e gruda
nos pontos de encaixe das outras. O painel **Peças** lista a cena em árvore, e é por ele que se cria, duplica e apaga. Tudo o que muda a cena passa
pelos [comandos](comandos.md), e por isso [se desfaz](#desfazer-sem-perda): pode errar sem medo.

```
build/atelie/atelie fases/rua.cena.toml      # abre a cena; a pasta do projeto é a que tem o projeto.toml, subindo a partir dela
build/atelie/atelie                          # sem cena, abre uma de exemplo, com três paredes e um piso, que só se grava com Guardar cena como, no painel Arquivos
```

| Para | Faça |
|---|---|
| escolher uma peça | clique nela, na vista ou na linha dela em **Peças**; no vazio da vista, larga a escolha |
| criar uma peça | em **Peças**, clique no que quer criar e depois no chão, na vista |
| duplicar a escolhida | **Ctrl+D**, ou o botão **Duplicar** |
| apagar a escolhida | **Delete**, ou o botão **Apagar** |
| mover | arraste a seta do eixo: vermelha é x, verde é y, azul é z |
| girar | arraste o arco da mesma cor: ele gira em torno desse eixo |
| soltar da grade e dos encaixes | segure **Ctrl** enquanto arrasta |
| desistir no meio do arrasto, ou de criar | **Esc** |
| dizer o número | clique no número, em **Propriedades**, escreva e dê **Enter**; **Tab** passa ao seguinte |
| desfazer e refazer | **Ctrl+Z** e **Ctrl+Shift+Z** (ou **Ctrl+Y**) |
| gravar | **Ctrl+S** |
| [jogar](jogar.md) a cena ali mesmo, e parar | **F5** |
| girar a câmera | arraste fora das alças |
| andar com ela | **Shift** e arraste, ou **W A S D**, com **Q** e **E** para descer e subir |
| chegar perto ou longe | a roda do mouse |
| enquadrar | **F**: a peça escolhida, ou a cena toda |

A peça escolhida ganha um contorno, e **Propriedades** mostra o nome, o número fixo, o lugar e o giro dela. Um arrasto inteiro é um passo só do
desfazer, mesmo quando a peça mudou de lugar e de giro ao grudar. Peça com `malha.arquivo` aparece com o modelo e se escolhe pelo triângulo; com
`colisao.medida`, como uma caixa dessa medida; sem nenhum dos dois, como um cubo laranja de meio metro, só para haver onde clicar. Numa
[peça pronta](pecas-prontas.md), clicar em qualquer parte escolhe a peça inteira.

## Criar, duplicar e apagar

Em cima, o painel **Peças** mostra o que se pode criar:

| Linha | O que nasce |
|---|---|
| **Caixa** | uma caixa de 1 m, com `colisao.medida` |
| **Parede** | uma parede de 4 m por 3 m, com 25 cm, e um [ponto de encaixe](#pontos-de-encaixe) em cada ponta |
| **Vazia** | uma peça sem forma, que aparece como o cubo laranja |
| o nome de uma cena | essa cena, como [peça pronta](pecas-prontas.md) |

As cenas são as da pasta do projeto, até três pastas adentro, que podem entrar nesta: as do mesmo tipo, que se leem e que não a trariam para dentro dela
mesma. Entram até 32, em ordem de caminho; pasta que começa por ponto fica de fora.

Clique numa linha e depois no chão: a peça nasce onde o ponteiro aponta, já na grade, em pé no chão, escolhida e com as alças. Ela ganha sozinha um nome
que nenhuma outra tem: "Caixa", depois "Caixa 2", "Caixa 3". Apontando para o céu, ou para mais de um quilômetro dali, nada é criado, e o aviso diz por
quê. Outro clique na mesma linha, ou **Esc**, desiste.

**Ctrl+D** faz outra igual à escolhida, com tudo o que está nela, um passo da grade ao lado, e escolhe a nova. A cópia de "Caixa 2" é "Caixa 3".

**Delete** tira a escolhida com tudo o que está nela. Numa peça pronta, sai junto o que aquela cópia tinha de diferente. Nada fica apontando para o que
sumiu: quem estava dentro dela saiu com ela. O que está **dentro** de uma peça pronta não se apaga nem se duplica por aqui: isso se faz na original, e
o aviso diz.

Embaixo, a lista mostra as peças da cena em árvore, cada uma seguida das que estão nela, por ordem de nome, com o 2 antes do 10. A escolhida fica
marcada, e um clique numa linha escolhe. Uma peça pronta é uma linha só. Se a cena não cabe no painel, a linha da escolhida aparece sempre, e o título
diz quantas estão à mostra.

## Desfazer sem perda

Criar, duplicar, apagar, mover, girar e escrever um número são passos do mesmo desfazer. **Ctrl+Z** volta um, e **Ctrl+Shift+Z** refaz.
Com [fichas do jogo](fichas.md#na-janela) abertas, a fila é a mesma: um passo pode ser delas. Com a tabela em uso, as teclas da cena não valem, até um
clique na vista, nas peças ou nas propriedades. A câmera só anda e gira com a vista à frente.

- **Cada gesto é um passo só.** O arrasto inteiro, mesmo quando a peça mudou de lugar e de giro ao grudar; a peça que nasce com forma e pontos de
  encaixe; a que sai com tudo o que tinha dentro.
- **Nada se perde.** Desfeitos um a um, cem passos devolvem a cena como era, e o arquivo gravado sai igual ao do começo, byte a byte. Refeitos, sai
  igual ao do fim. A peça que volta traz o mesmo número fixo, o mesmo pai e as mesmas peças dentro.
- **A escolha acompanha.** Se o desfazer tira a peça escolhida, nada fica escolhido, e as alças somem. Isso vale no meio de um arrasto: ele é
  largado, e o resto dele não conta. Desfazer não larga a escolha de uma peça que continua na cena.
- **O que não mudou nada não é passo:** um clique na alça sem arrastar, o campo aberto e fechado sem escrever, o arrasto solto onde o comando recusa.
  Nesse último, a peça volta e o aviso diz por quê.
- Com um campo de número aberto, **Ctrl+S** grava a cena como está, e **Ctrl+Z** desfaz o último passo e fecha o campo, sem usar o que se escreveu.

**O teto é de dez mil passos**, o dos [comandos](comandos.md#desfazer). Além dele, o mais antigo sai a cada passo novo e não se desfaz mais; os dez mil
últimos continuam valendo. Os passos ficam na memória e se perdem ao fechar.

Cada passo guarda o antes e o depois das peças em que mexeu, e mais nada. Medido pelo teste `undo`, com os gestos de sempre numa cena pequena: cem
passos gastam perto de 160 KB, e dez mil, perto de 16 MB, ou 1,6 KB por passo. Um passo que apaga ou duplica uma peça com muita coisa dentro pesa
mais, porque guarda todas elas.

## A grade

O arrasto para de meio em meio metro, e o giro de 15 em 15 graus. O projeto diz outro passo na própria cena:

```toml
[cena]
formato = 1
tipo = "3d"
grade.passo = 0.25     # metros; 0 solta a grade
grade.giro = 90        # graus; 0 solta o giro
```

A grade é a do pai da peça: dentro de um grupo girado, ela gira junto. O número escrito à mão não passa pela grade.

## Pontos de encaixe

Uma peça diz, no arquivo dela, por onde se liga às outras. Cada ponto tem um nome, um lugar e para onde aponta, medidos a partir da peça:

```toml
[parede]
colisao.medida = [4, 0.2, 3]
encaixe.leste = [2, 0, 0, 1, 0, 0]     # x, y, z e a direção: na ponta de +x, apontando para fora
encaixe.oeste = [-2, 0, 0, -1, 0, 0]
```

Arrastada pela seta até menos de meio metro do ponto de outra peça, ela gruda: o ponto dela vai para cima do outro, e as direções ficam opostas, como
duas faces que se encostam. Se for preciso, a peça vira em torno do eixo de pé do pai. Os pontos aparecem na vista como losangos, e o que grudou
acende. Vale o par mais perto; os pontos da própria peça, e do que está dentro dela, não contam. Numa peça pronta, os pontos vêm da cena original.

O campo é mais um `parte.campo` da [cena](formato-da-cena.md#grade-e-pontos-de-encaixe): a versão do formato não mudou, e um Ateliê antigo guarda o
campo sem entender. Ponto mal escrito não derruba nada: ele não gruda, e o resto vale.

### Sem fresta

Depois de grudar, a conta é exata: os dois pontos ficam no mesmo lugar, **bit a bit**, e as faces no mesmo plano, sem fresta e sem uma entrar na
outra. Isso vale quando

- as peças estão giradas de 90 em 90 graus (o núcleo faz esse giro só trocando os eixos de lugar e de sinal, sem seno nem cosseno);
- a escala é 1;
- e os lugares têm poucas casas em binário, como os da grade: 0,5, 0,25, 6,125.

Fora disso, o número de 32 bits nem sempre tem o lugar exato. A peça vai para o mais perto que existe, e o editor diz: em **Propriedades**, "sobra
menos que um fio de cabelo"; no código, `Join::exact` vem falso. Medido em 400 lugares quaisquer, com casas decimais à vontade: 352 exatos, e nos
outros a sobra não passou do menor passo do maior número da conta (a 100 m da origem, 8 milésimos de milímetro).

## No código

A conta não conhece janela nem placa de vídeo, e não usa o módulo de física: o teste dela roda só com números.

| Arquivo | O que faz |
|---|---|
| [snap.h](../nucleo/include/atelie/snap.h), no núcleo | a grade da cena, os pontos de encaixe de uma peça, e `join`: o lugar e o giro que grudam uma na outra |
| [sight.h](../editor/include/atelie/sight.h) | a câmera, o raio por um ponto da vista, e a peça em que ele bate, pela caixa ou pela malha |
| [handles.h](../editor/include/atelie/handles.h) | onde ficam as setas e os arcos, qual está sob o ponteiro, e quanto ele a levou |
| [arrange.h](../editor/include/atelie/arrange.h) | junta tudo: entra onde o ponteiro está, sai a cena mudada por comandos. Também cria, duplica, apaga e dá a lista em árvore |
| [shapes.h](../editor/include/atelie/shapes.h) | o que uma cena mostra: uma caixa ou uma malha por peça, com cada modelo lido uma vez |
| [scene_view.h](../editor/include/atelie/scene_view.h) | desenha a cena na placa de vídeo, num pedaço da janela |

```cpp
Arrange arrange(scene, "meu-jogo", "fases/rua.cena.toml", read);   // `read` abre um modelo; sem ele, peça com malha vira caixa
arrange.tap(x, y, view);                                           // um clique
arrange.drag(held, from, at, view, shift, ctrl);                   // a cada quadro, como vem de `actions.drag`
arrange.set("giro", 2, "90");                                      // por número
arrange.create(0, x, y, view);                                     // a primeira de `offers()`, onde o ponteiro aponta no chão; devolve por que não deu
arrange.duplicate(), arrange.erase();                              // a escolhida
for (const Arrange::Row& row : arrange.rows()) { /* row.id e row.depth: a lista, em árvore */ }
arrange.undo();                                                    // `undoable()` e `redoable()` dizem quantos passos há

if (const auto j = join(whole, "parede-2")) { /* j->at e j->turn são o que escrever em lugar.em e lugar.giro */ }
```

A seta de cada eixo muda um número de `lugar.em`, e o arco um de `lugar.giro`: por isso as setas seguem os eixos do pai, e os arcos de x e de y
acompanham o giro que a peça já tem.

## Testes

| Teste | O que confere | Precisa de |
|---|---|---|
| `snap` | 700 encaixes de paredes de 4 m, em vários lugares e giros de 90 graus, com os quatro cantos das duas faces iguais bit a bit; cem paredes em fila; 400 lugares quaisquer; a grade; ponto mal escrito | nada |
| `arrange` | a câmera e o raio, a escolha pela caixa e pela malha, as alças, o arrasto na grade e até o ponto de encaixe, o número, o desfazer | nada |
| `undo` | criar no chão, duplicar, apagar, a lista, a escolha que acompanha; e cem passos sorteados com semente fixa, desfeitos e refeitos um a um, com o arquivo igual byte a byte | nada |
| `editor-assemble` | o mesmo por roteiro escrito, sem janela, e depois com o mouse e o teclado: clica, arrasta a seta, solta perto do ponto, confere a cena gravada e a foto | placa de vídeo e `Xvfb` |
| `editor-undo` | cem passos com o mouse e o teclado, cem vezes Ctrl+Z e o arquivo gravado igual ao do começo; refeitos, igual ao do fim; e a foto igual à de quem repete a gravação sem janela | placa de vídeo e `Xvfb` |

Os dois de janela usam uma tela virtual: nada aparece nem mexe na sua. Sem placa, rodam como `editor-assemble-no-card` e `editor-undo-no-card`;
este, com 34 passos em vez de cem, porque ali cada quadro demora muito mais.

## Falta

- [Trazer e revestir](materiais.md) pela janela. A vista desenha o modelo com o material que veio nele, e não com o que a peça escolheu; as caixas têm
  uma cor só.
- Na lista: arrastar uma peça para dentro de outra, mudar o nome, rolar com a roda do mouse e abrir ou fechar um galho. Hoje, mudar de pai e de nome é
  pelos comandos `prender` e `nomear`.
- A peça nova nasce sempre solta na cena, e não dentro da escolhida. Criar com medida escolhida, ou com modelo, também falta.
- O desfazer não devolve a escolha: a peça que volta não fica escolhida. A câmera e a arrumação dos painéis não são passos.
- Os passos se perdem ao fechar, e o teto conta passos, e não memória: um passo que apaga uma cena enorme guarda todas as peças dela.
- Cena 2D: a vista ainda não a mostra; o que já se pinta é o [mapa de azulejos](montar-2d.md), e o encaixe em 2D só existe na conta (`join`).
- Grudar inclinando a peça: hoje ela só vira em torno do eixo de pé. Um ponto que aponta para cima só gruda num que aponta para baixo.
- Mover no plano, ou livre na tela, e mudar a escala pela alça. Escolher várias peças.
- O número se escreve só com algarismos: não há conta nem unidade no campo. O que se escreve num campo não entra nas gravações de `--gravar`.
- A câmera não é guardada ao fechar.
- Fechar a janela com mudança sem gravar não avisa.
- Peça sem forma fica atrás das outras: não há como escolher o que está escondido.
- A vista não mostra sombra, nem as luzes e o céu que a cena pede: é uma luz fixa, para montar.
