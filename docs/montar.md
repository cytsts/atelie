# Montar a cena: escolher, mover e alinhar

Na janela do editor, a **Vista** mostra a cena em 3D. Nela você escolhe uma peça, move e gira pelas alças ou por número, e ela para na grade e gruda
nos pontos de encaixe das outras. Tudo o que muda a cena passa pelos [comandos](comandos.md), e por isso se desfaz.

```
build/atelie/atelie fases/rua.cena.toml      # abre a cena; a pasta dela vale como a do projeto
build/atelie/atelie                          # sem cena, abre uma de exemplo, com três paredes e um piso, que não se grava
```

| Para | Faça |
|---|---|
| escolher uma peça | clique nela; no vazio, larga a escolha |
| mover | arraste a seta do eixo: vermelha é x, verde é y, azul é z |
| girar | arraste o arco da mesma cor: ele gira em torno desse eixo |
| soltar da grade e dos encaixes | segure **Ctrl** enquanto arrasta |
| desistir no meio do arrasto | **Esc** |
| dizer o número | clique no número, em **Propriedades**, escreva e dê **Enter**; **Tab** passa ao seguinte |
| desfazer e refazer | **Ctrl+Z** e **Ctrl+Shift+Z** (ou **Ctrl+Y**) |
| gravar | **Ctrl+S** |
| girar a câmera | arraste fora das alças |
| andar com ela | **Shift** e arraste, ou **W A S D**, com **Q** e **E** para descer e subir |
| chegar perto ou longe | a roda do mouse |
| enquadrar | **F**: a peça escolhida, ou a cena toda |

A peça escolhida ganha um contorno, e **Propriedades** mostra o nome, o número fixo, o lugar e o giro dela. Um arrasto inteiro é um passo só do
desfazer, mesmo quando a peça mudou de lugar e de giro ao grudar. Peça com `malha.arquivo` aparece com o modelo e se escolhe pelo triângulo; com
`colisao.medida`, como uma caixa dessa medida; sem nenhum dos dois, como um cubo laranja de meio metro, só para haver onde clicar. Numa
[peça pronta](pecas-prontas.md), clicar em qualquer parte escolhe a peça inteira.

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
| [arrange.h](../editor/include/atelie/arrange.h) | junta tudo: entra onde o ponteiro está, sai a cena mudada por comandos |
| [scene_view.h](../editor/include/atelie/scene_view.h) | desenha a cena na placa de vídeo, num pedaço da janela |

```cpp
Arrange arrange(scene, "meu-jogo", "fases/rua.cena.toml", read);   // `read` abre um modelo; sem ele, peça com malha vira caixa
arrange.tap(x, y, view);                                           // um clique
arrange.drag(held, from, at, view, shift, ctrl);                   // a cada quadro, como vem de `actions.drag`
arrange.set("giro", 2, "90");                                      // por número
arrange.undo();

if (const auto j = join(whole, "parede-2")) { /* j->at e j->turn são o que escrever em lugar.em e lugar.giro */ }
```

A seta de cada eixo muda um número de `lugar.em`, e o arco um de `lugar.giro`: por isso as setas seguem os eixos do pai, e os arcos de x e de y
acompanham o giro que a peça já tem.

## Testes

| Teste | O que confere | Precisa de |
|---|---|---|
| `snap` | 700 encaixes de paredes de 4 m, em vários lugares e giros de 90 graus, com os quatro cantos das duas faces iguais bit a bit; cem paredes em fila; 400 lugares quaisquer; a grade; ponto mal escrito | nada |
| `arrange` | a câmera e o raio, a escolha pela caixa e pela malha, as alças, o arrasto na grade e até o ponto de encaixe, o número, o desfazer | nada |
| `editor-assemble` | o mesmo por roteiro escrito, sem janela, e depois com o mouse e o teclado: clica, arrasta a seta, solta perto do ponto, confere a cena gravada e a foto | placa de vídeo e `Xvfb` |

O `editor-assemble` usa uma tela virtual: nada aparece nem mexe na sua. Sem placa, roda como `editor-assemble-no-card`.

## Falta

- Criar e apagar peça pela janela é da tarefa 4.3, e material é da 4.5: as caixas têm uma cor só.
- Cena 2D: a vista ainda não a mostra, e o encaixe em 2D só existe na conta (`join`).
- Grudar inclinando a peça: hoje ela só vira em torno do eixo de pé. Um ponto que aponta para cima só gruda num que aponta para baixo.
- Mover no plano, ou livre na tela, e mudar a escala pela alça. Escolher várias peças.
- O número se escreve só com algarismos: não há conta nem unidade no campo. O que se escreve num campo não entra nas gravações de `--gravar`.
- A câmera não é guardada ao fechar, e a peça escolhida não aparece no painel **Peças**, que ainda está vazio.
- Fechar a janela com mudança sem gravar não avisa.
- Peça sem forma fica atrás das outras: não há como escolher o que está escondido.
- A vista não mostra sombra, nem as luzes e o céu que a cena pede: é uma luz fixa, para montar.
