# Roteiro

<!-- Gerado por ferramentas/planejamento.py a partir de planejamento/marcos.toml. Não edite aqui. -->

10 marcos e 72 tarefas. Cada marco é uma versão publicada, com teste de regressão.

- **Quem:** "qualquer" é tarefa boa para quem chega, pessoa ou IA: um teste diz se está certa. "Manutenção" mexe em imagem, movimento ou na ligação entre as partes.
- **Tamanho:** P, até meio dia; M, um ou dois dias; G, mais que isso; dividir se der.
- **Foto aprovada:** comparada lado a lado com a anterior ou com a referência, e com nota 8 ou mais de quem não escreveu e usa outro modelo. A manutenção olha todas.
- **Tempo e memória medidos:** o teto se escreve na tarefa antes de começar, com a máquina usada, e se confere no fim.
- A versão `0.1` do marco sai como `0.1.0`; o terceiro número é dos consertos.
- O andamento fica nas tarefas do GitHub, não aqui.

## 0.1 — Fundação

**Entrega:** qualquer pessoa ou agente clona, compila, valida e pede uma mudança.

**Prova da versão:** um clone novo, em outra máquina ou conta, compila o exemplo e chega ao mesmo hash.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 1.1 | Repositório público com gitflow | ter onde cooperar | `main` e `develop` publicados; marcos e tarefas criados; envio direto aos dois ramos é recusado | — | manutenção | P |
| 1.2 | Cópia própria do The Forge | o motor não some nem muda sem a gente querer | só o que se usa entra, com licença, commit de origem e lista do que mudamos; compila em pasta limpa | 1.1 | manutenção | M |
| 1.3 | Motor no repositório | o exemplo abre com um comando | clone novo compila e os testes passam; nenhum caminho pessoal no código | 1.2 | manutenção | M |
| 1.4 | Validador compila e testa o motor | defeito no C++ não passa | teste quebrado de propósito reprova; duas validações juntas não se atropelam; há teto de memória | 1.3 | manutenção | M |
| 1.5 | Comparador de fotos e tempos | ver na hora se uma mudança estragou a imagem | foto contra ela mesma dá zero; um ponto trocado aparece; tempos com a variação de três voltas | 1.1 | qualquer | M |
| 1.6 | Cenas de prova livres | testar igual em qualquer máquina | duas cenas pequenas, uma de fora e uma de dentro, só com arte de licença aberta e com crédito | 1.3 | qualquer | M |
| 1.7 | Painel de ajustes | mexer em luz e ver tempos sem recompilar | uma tecla abre e fecha; fechado, não muda a foto nem o tempo; acento do teclado brasileiro funciona | 1.3 | manutenção | M |
| 1.8 | Mapa do código para IA | um agente acha o lugar certo lendo pouco | `mapa.json` é gerado; o validador reprova mapa velho | 1.3 | qualquer | P |
| 1.9 | Validação isolada em Docker | validar mudança de estranho com menos risco | roda sem rede e sem senha; código que tenta gravar fora ou gastar memória demais é parado, e cada caso tem teste; mesmo hash da validação direta | 1.4 | qualquer | M |
| 1.10 | Compilar e testar em Docker | contribuir sem configurar a máquina | um comando compila e testa o motor no Linux, com o mesmo hash de fora da imagem; a nossa cópia do The Forge aceita placa imitada pelo processador, e a foto sai sem placa de vídeo | 1.4 | qualquer | M |
| 1.11 | Certificado assinado | outro dev confia no que passou sem rodar de novo | ramo sem a `develop` mais nova, certificado mexido, assinatura de fora da lista e soma com pedido não certificado são recusados, cada caso com teste; `confiar` segue a corrente até o começo | 1.1 | manutenção | M |
| 1.12 | GitHub só junta com certificado | pedido sem certificado não entra por descuido | pedido sem certificado, ou com a base velha, não junta; a conferência usa a versão da base, não a do pedido, e leva menos de um minuto na máquina gratuita | 1.11 | manutenção | P |
| 1.13 | Certificado com compilação e fotos | o que é certificado abre e tem a mesma imagem de antes | certificado diz a placa de vídeo usada e a diferença de cada foto; diferença acima do limite escrito reprova | 1.4, 1.5, 1.6, 1.11 | manutenção | M |

## 0.2 — Cena

**Entrega:** uma cena com luz e sombra, gravada em texto, que se muda por comandos.

**Prova da versão:** as duas cenas de prova abrem, mudam por comandos e voltam iguais, com fotos comparadas.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 2.1 | Entidades e cena em texto | a cena vai para o git e uma IA consegue lê-la | gravar, ler e gravar de novo dá o mesmo arquivo; mudar uma peça muda só as linhas dela | 1.3 | qualquer | M |
| 2.2 | Comandos com desfazer | botão, script e agente fazem as mesmas coisas | cem comandos desfeitos devolvem a cena idêntica; parâmetro fora do limite é recusado com o motivo | 2.1 | manutenção | M |
| 2.3 | Resumo para IA | entender a cena sem abrir arquivo binário | todo modelo e cena ganha resumo gerado; resumo velho é apontado; perguntas de contagem e medida se respondem só com ele | 2.1 | qualquer | M |
| 2.4 | Malhas, materiais e cópias | muitas peças sem pesar | mil cópias com versões de longe; tempo e memória medidos | 1.6 | manutenção | G |
| 2.5 | Sol, sombra, céu e nuvens | luz de fora convincente | as cenas de prova usam a mesma luz, com fotos aprovadas | 2.4 | manutenção | G |
| 2.6 | Cantos, junção de quadros, clarão e exposição | imagem estável e com profundidade | cada efeito liga e desliga, com foto e tempo | 2.5 | manutenção | M |

## 0.3 — Ponte com o Blender

**Entrega:** mudar uma medida e ver a peça, feita pelo Blender, mudar na cena.

**Prova da versão:** uma parede com porta é gerada, ajustada por controles, conferida e posta na cena, sem sair do Ateliê.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 3.1 | Contrato de ferramenta | toda ferramenta se explica sozinha | nome, medidas com limite e padrão, em arquivo lido por programa; ferramenta sem limite é recusada | 1.1 | qualquer | M |
| 3.2 | Blender ao lado, sem janela | usar tudo o que o Blender sabe fazer | roda script, sobrevive a erro no script, volta sozinho se cair e fecha junto com o Ateliê | 3.1 | manutenção | M |
| 3.3 | Peça direto na memória | ver a mudança na hora | formato documentado; peça de 12 mil triângulos aparece na cena em até 50 ms | 3.2, 2.4 | manutenção | M |
| 3.4 | Controles da peça | ajustar sem escrever código | os controles nascem do contrato, sem código por peça | 3.3, 1.7 | manutenção | M |
| 3.5 | Conferência de peça | peça ruim não entra na cena | furo, face virada, UV, normal, encaixe na grade e resultado igual com a mesma seed; uma peça estragada por regra é recusada | 3.1 | qualquer | M |
| 3.6 | Primeiras ferramentas no catálogo | começar com peças úteis | parede, piso, escada, telhado, terreno, pedra e árvore geram com o padrão e passam na conferência | 3.5 | qualquer | G |
| 3.7 | Criador de ferramentas | fazer a sua sem começar do zero | um comando cria gerador, contrato e teste, e passa sem edição | 3.5 | qualquer | M |
| 3.8 | Catálogo com foto | achar a peça olhando | uma página com foto, medidas, licença e situação de cada peça; foto só se refaz quando a peça muda | 3.6 | qualquer | M |
| 3.9 | Saída para o motor | peça pronta para jogo | versões de longe, texturas comprimidas e caixa de colisão, com foto comparada à do Blender | 3.5 | manutenção | M |
| 3.10 | Ida e volta com a janela do Blender | modelar à mão quando o script não basta | salvar no Blender atualiza a cena e guarda posição e material | 3.2 | manutenção | M |

## 0.4 — MCP e agentes

**Entrega:** um agente de IA trabalha na cena, e tudo o que ele faz se desfaz.

**Prova da versão:** dois agentes de fabricantes diferentes montam a mesma sala por MCP, e as duas são desfeitas até a cena vazia.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 4.1 | MCP do Ateliê | qualquer agente usa o editor | todo comando aparece no MCP sem código a mais; criar, mover e desfazer funcionam por ele | 2.2 | qualquer | M |
| 4.2 | Ver e medir por MCP | o agente confere o que fez | foto da cena por câmera, medidas e resumo, com teto de tamanho na resposta | 4.1, 2.3 | qualquer | M |
| 4.3 | Permissões | agente errado não estraga o trabalho | ler é livre; script livre, apagar em massa e sair da pasta pedem o sim; cada recusa tem teste | 4.1 | manutenção | M |
| 4.4 | Conversa com agentes no editor | falar com a IA sem trocar de janela | dois agentes diferentes abrem por ACP e já recebem o MCP; dá para parar no meio | 4.3, 1.7 | manutenção | M |
| 4.5 | Programas ao lado por MCP | o agente usa Blender e PhotoCraft pela mesma porta | os comandos deles aparecem com o nome do programa; programa fechado dá erro claro | 4.3 | qualquer | M |
| 4.6 | Receitas de modelagem | o agente modela por etapas, não de uma vez | três receitas, da medida à foto, feitas do começo ao fim por dois modelos diferentes | 4.2, 3.5 | qualquer | M |
| 4.7 | Servidor certifica sozinho | certificar sem ocupar a máquina de ninguém | pedido novo é validado e certificado sem ninguém mandar; sem revisão de outro modelo não junta; a chave nunca entra na imagem | 1.9, 1.12 | manutenção | G |

## 0.5 — Editor

**Entrega:** montar uma cena inteira pela janela.

**Prova da versão:** uma pessoa que nunca usou o Ateliê monta uma sala seguindo só o guia.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 5.1 | Janela com painéis | trabalhar do seu jeito | painéis se encaixam e voltam no lugar ao reabrir | 1.7, 2.1 | manutenção | M |
| 5.2 | Escolher, mover e alinhar | montar peças que encaixam | mover, girar e alinhar na grade; dois módulos encostados não deixam fresta | 5.1 | manutenção | M |
| 5.3 | Criar, apagar e desfazer | errar sem medo | cem passos na janela desfeitos sem perda | 5.2 | manutenção | M |
| 5.4 | Materiais e entrada de glTF | trazer modelo de fora | um glTF entra, ganha material e aparece; arquivo estragado dá erro claro | 5.1 | manutenção | M |
| 5.5 | Ler arquivos de pintura | usar a textura sem exportar | `.kra`, `.ora`, `.psd` e `.png` abrem sem o programa instalado; arquivo estragado não derruba nada | 1.1 | qualquer | M |
| 5.6 | Textura viva | pintar no Krita, GIMP ou PhotoCraft e ver na cena | salvar atualiza a cena em até um segundo, sem piscar | 5.4, 5.5 | qualquer | M |
| 5.7 | Script em Lua | dar comportamento às peças | um script cria peça e reage a evento; erro nele aponta a linha e não derruba a cena | 2.2 | qualquer | M |
| 5.8 | Jogar no lugar | testar sem exportar | jogar, parar e voltar à cena de antes, idêntica | 5.3, 5.7 | manutenção | M |

## 0.6 — Imagem

**Entrega:** interiores, noites e metais convincentes, também em placa média.

**Prova da versão:** fotos lado a lado com a versão anterior e tempo por efeito, em três qualidades.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 6.1 | Movimento de cada ponto | base para FSR e reflexos | tudo o que se mexe diz de onde veio; prova com folha, água e pano | 2.6 | manutenção | M |
| 6.2 | FSR 3.1 no Linux | mais quadros por segundo | quatro modos de qualidade, com ganho medido | 6.1 | manutenção | G |
| 6.3 | SMAA para placa fraca | borda lisa e barata | liga e desliga, sem rastro em movimento | 2.6 | qualquer | M |
| 6.4 | Muitas luzes com sombra | cena de noite | cem luzes numa cena, com tempo medido | 2.5 | manutenção | G |
| 6.5 | Luz rebatida | interior claro sem luz falsa | uma sala clareia pela porta aberta | 6.4 | manutenção | G |
| 6.6 | Reflexos na tela | água, metal e pedra molhada | refletem a cena, com foto aprovada | 6.1 | manutenção | M |
| 6.7 | Sombras melhores | peça assentada no chão | sombra de contato e beira macia, escolhidas por foto | 2.5 | manutenção | M |
| 6.8 | Não desenhar o que está tapado | cenas maiores | a conta passa para a placa; nada pisca ao virar a câmera | 2.4 | manutenção | G |

## 0.7 — Mundo

**Entrega:** personagem que anda, colide e se mexe num mundo com física.

**Prova da versão:** um personagem atravessa um percurso com escada, água e queda, igual em cem repetições.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 7.1 | Física com Jolt | colisão confiável | caixas, terreno, raios e consultas, com testes sem placa | 1.3 | qualquer | M |
| 7.2 | Cena vira colisão | não modelar duas vezes | terreno e construções entram sozinhos, com tempo medido | 7.1, 2.1 | qualquer | M |
| 7.3 | Personagem | andar bem | andar, escada, nado e queda no percurso de prova | 7.2 | manutenção | M |
| 7.4 | Achar caminho | bichos e pessoas que não travam | o caminho desvia de uma parede recém-posta | 7.2 | qualquer | M |
| 7.5 | Partículas com colisão | fogo, poeira e folha | batem no chão, também fora da tela para as que importam | 2.6 | manutenção | M |
| 7.6 | Animação | movimento natural | mistura de movimentos e pé que assenta no chão | 2.4 | manutenção | G |
| 7.7 | Pano e corpo mole | roupa e queda | o pano não atravessa o corpo; o corpo cai conforme o terreno | 7.3, 7.6 | manutenção | M |

## 0.8 — Jogo

**Entrega:** fazer um jogo pequeno e completo.

**Prova da versão:** um jogo curto é jogado do menu ao fim, salvo no meio e revisto.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 8.1 | Som | ouvir o mundo | tocar, repetir sem emenda, misturar, som 3D e música longa, com teste em arquivo | 1.3 | qualquer | M |
| 8.2 | Telas do jogo | menu e placar | botão, lista, texto e aba por mouse, teclado e controle | 1.3 | manutenção | G |
| 8.3 | Opções e idiomas | jogar do seu jeito e na sua língua | vídeo, som, teclas e idioma, aplicados sem reabrir | 8.2 | manutenção | M |
| 8.4 | Salvar | não perder a partida | versão, conversão do formato antigo, cópia de segurança e arquivo estragado | 2.1 | qualquer | M |
| 8.5 | Rever a partida | estudar e mostrar | voltar, avançar e trocar de câmera; a repetição acaba no mesmo estado | 8.4, 7.3 | manutenção | G |
| 8.6 | Exportar o jogo | entregar a outra pessoa | um pacote abre em máquina sem o Ateliê, com os créditos das licenças dentro | 8.3 | qualquer | M |

## 0.9 — Imagem avançada

**Entrega:** cabelo e raios, para quem tem placa que aguenta.

**Prova da versão:** tudo liga e desliga; desligado, o tempo é igual ao da versão anterior.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 9.1 | Cabelo | personagem de perto | dois jeitos comparados no mesmo personagem; o melhor fica | 6.1, 7.6 | manutenção | G |
| 9.2 | Sombra por raio | sombra exata | tempo e memória medidos | 6.8 | manutenção | G |
| 9.3 | Reflexo por raio | reflexo do que está fora da tela | melhor que o de tela nas mesmas fotos | 9.2, 6.6 | manutenção | G |

## 1.0 — Primeira versão estável

**Entrega:** confiar o seu projeto ao Ateliê.

**Prova da versão:** todas as provas anteriores passam, e projetos feitos na 0.5 abrem sem perda.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 10.1 | Formatos firmes | projeto de hoje abre amanhã | cena, contrato e MCP com versão; mudança que quebra exige conversor testado | 8.4, 4.1 | manutenção | M |
| 10.2 | Guia completo | aprender sozinho | do zero a um jogo pequeno, em português e inglês, com cada passo testado | 8.6 | qualquer | M |
| 10.3 | Pacotes para instalar | usar sem compilar | pacote para Linux que abre em duas distribuições limpas | 8.6 | qualquer | M |
| 10.4 | Acessibilidade do editor | mais gente consegue usar | tudo por teclado, letra que aumenta, cores com contraste medido e nada dito só pela cor | 5.8 | qualquer | M |
