# Roteiro

<!-- Gerado por ferramentas/planejamento.py a partir de planejamento/marcos.toml. Não edite aqui. -->

14 marcos e 157 tarefas. Cada marco é uma versão publicada, com teste de regressão.

- **Quem:** "qualquer" é tarefa boa para quem chega, pessoa ou IA: um teste diz se está certa. "Manutenção" mexe em imagem, movimento ou na ligação entre as partes.
- **Tamanho:** P, até meio dia; M, um ou dois dias; G, mais que isso; dividir se der.
- **Foto aprovada:** comparada lado a lado com a anterior ou com a referência, e com nota 8 ou mais de quem não escreveu e usa outro modelo. A manutenção olha todas.
- **Tempo e memória medidos:** o teto se escreve na tarefa antes de começar, com a máquina usada, e se confere no fim.
- A versão `0.1` do marco sai como `0.1.0`; o terceiro número é dos consertos, ou de um marco curto entre dois grandes.
- Depois da `0.9` vem a `0.10`, e assim por diante. A `1.0.0` não tem data nem marco: sai quando quem criou o projeto disser.
- O andamento fica nas tarefas do GitHub, não aqui.

## 0.1 — Fundação

**Entrega:** qualquer pessoa ou agente clona, compila, valida e pede uma mudança.

**Prova da versão:** um clone novo, em outra máquina ou conta, compila o exemplo e chega ao mesmo hash.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 1.1 | Repositório público com gitflow | ter onde cooperar | `main` e `develop` publicados; marcos e tarefas criados; envio direto aos dois ramos é recusado | — | manutenção | P |
| 1.2 | Cópia própria do The Forge | o motor não some nem muda sem a gente querer | só o que se usa entra, para Linux e Android, com licença, commit de origem e lista do que mudamos; compila em pasta limpa | 1.1 | manutenção | M |
| 1.3 | Motor no repositório | o exemplo abre com um comando | clone novo compila e os testes passam; nenhum caminho pessoal no código | 1.2 | manutenção | M |
| 1.4 | Validador compila e testa o motor | defeito no C++ não passa | teste quebrado de propósito reprova; duas validações juntas não se atropelam; há teto de memória | 1.3 | manutenção | M |
| 1.5 | Comparador de fotos e tempos | ver na hora se uma mudança estragou a imagem | foto contra ela mesma dá zero; um ponto trocado aparece; tempos com a variação de três voltas | 1.1 | qualquer | M |
| 1.6 | Cenas de prova livres | testar igual em qualquer máquina | duas cenas pequenas, uma de fora e uma de dentro, só com arte de licença aberta e com crédito | 1.3 | qualquer | M |
| 1.7 | Painel de ajustes | mexer em luz e ver tempos sem recompilar | uma tecla abre e fecha; fechado, não muda a foto nem o tempo; acento do teclado brasileiro funciona | 1.3, 1.5 | manutenção | M |
| 1.8 | Mapa do código para IA | um agente acha o lugar certo lendo pouco | `mapa.json` é gerado; o validador reprova mapa velho | 1.3 | qualquer | P |
| 1.9 | Validação isolada em Docker | validar mudança de estranho com menos risco | roda sem rede e sem senha; código que tenta gravar fora ou gastar memória demais é parado, e cada caso tem teste; mesmo hash da validação direta | 1.4 | qualquer | M |
| 1.10 | Compilar e testar em Docker | contribuir sem configurar a máquina | um comando compila e testa o motor no Linux, com o mesmo hash de fora da imagem; a nossa cópia do The Forge aceita placa imitada pelo processador, e a foto sai sem placa de vídeo | 1.4 | qualquer | M |
| 1.11 | Certificado assinado | outro dev confia no que passou sem rodar de novo | ramo sem a `develop` mais nova, certificado mexido, assinatura de fora da lista e soma com pedido não certificado são recusados, cada caso com teste; `confiar` segue a corrente até o começo | 1.1 | manutenção | M |
| 1.12 | GitHub só junta com certificado | pedido sem certificado não entra por descuido | pedido sem certificado, ou com a base velha, não junta; a conferência usa a versão da base, não a do pedido, e leva menos de um minuto na máquina gratuita | 1.11 | manutenção | P |
| 1.13 | Certificado com compilação e fotos | o que é certificado abre e tem a mesma imagem de antes | certificado diz a placa de vídeo usada e a diferença de cada foto; diferença acima do limite escrito reprova | 1.4, 1.5, 1.6, 1.11 | manutenção | M |
| 1.14 | Plano para Linux desktop e Android | o jogo nasce servindo aos dois | plataformas, cenas e versão final escritas; o roteiro na ordem nova, conferido pelo programa | 1.1 | qualquer | P |

## 0.2 — Linux e Android

**Entrega:** a mesma cena abre no Linux desktop e num celular, e vira pacote com um comando.

**Prova da versão:** o exemplo sai em pacote para Linux e em APK, abre nos dois, e as fotos são comparadas.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 2.1 | Compilar para Android | jogo no celular sem sair do Linux | um comando gera o APK do exemplo, em arm64 e com páginas de 16 KB, e ele abre num Android 10 ou mais novo; aparelho sem Vulkan 1.1 recebe aviso claro | 1.3 | manutenção | G |
| 2.2 | Pausar e voltar | atender uma ligação sem perder a partida | sair, voltar, girar, dobrar e bloquear a tela, cem vezes, sem quebrar nem perder o estado | 2.1 | manutenção | M |
| 2.3 | Entrada única | jogar por toque, controle, mouse ou teclado | a mesma ação responde a toque, mouse, teclado e controle; tocar, arrastar e deslizar com um ou dois dedos; uma gravação de toques se repete em teste, sem aparelho | 1.3 | qualquer | M |
| 2.4 | Níveis de qualidade | cada efeito sabe onde cabe | níveis celular, médio e alto; efeito sem nível é recusado; o jogo escolhe ao abrir e a pessoa pode trocar; cada nível tem teto de quadros, e a cena pode ser desenhada menor, com os botões na resolução cheia | 2.1 | manutenção | M |
| 2.5 | Texturas por plataforma | menos memória e carga rápida | ASTC no Android e BC7 no Linux saem da mesma imagem; foto comparada e tamanho medido | 1.5, 2.1 | qualquer | M |
| 2.6 | Medir no celular | saber se o jogo esquenta ou trava | um comando instala, joga um percurso de dez minutos e traz quadros por segundo, memória e temperatura; acima do teto escrito, reprova; as dez mil imagens em camadas da 3.5 cabem no teto de tempo no celular; a animação em quadros da 3.7 dura o mesmo no celular; o que as tarefas 3.8, 5.2, 5.5, 5.9, 5.11, 5.13, 5.21, 5.26, 5.27, 5.12 e 5.25 provaram só no Linux é repetido no celular, com o mesmo fim das partidas gravadas, e o som para na ligação e volta | 2.1 | qualquer | M |
| 2.7 | Exportar com um comando | entregar a outra pessoa | um pacote abre num Linux desktop sem o Ateliê, em janela e em tela cheia, e um APK instala num celular, os dois com os créditos das licenças dentro | 2.1, 2.5 | qualquer | M |

## 0.3 — Cena em 2D e 3D

**Entrega:** um projeto novo, em 2D ou 3D, abre com uma cena pronta para mexer.

**Prova da versão:** um projeto 2D e um 3D nascem de um comando, mudam por comandos, voltam iguais e abrem no Linux e no celular.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 3.1 | Entidades e cena em texto | a cena vai para o git e uma IA consegue lê-la | o mesmo formato serve a 2D e 3D; gravar, ler e gravar de novo dá o mesmo arquivo; mudar uma peça muda só as linhas dela | 1.3 | qualquer | M |
| 3.2 | Comandos com desfazer | botão, script e agente fazem as mesmas coisas | cem comandos desfeitos devolvem a cena idêntica; parâmetro fora do limite é recusado com o motivo | 3.1 | manutenção | M |
| 3.3 | Peça pronta | mudar uma vez e valer em todas | uma cena entra dentro de outra; mudar a original muda todas, e cada cópia guarda só o que tem de diferente | 3.2 | qualquer | M |
| 3.4 | Resumo para IA | entender a cena sem abrir arquivo binário | todo modelo e cena ganha resumo gerado; resumo velho é apontado; perguntas de contagem e medida se respondem só com ele | 3.1 | qualquer | M |
| 3.5 | Imagens, camadas e câmera 2D | a base de um jogo 2D | dez mil imagens em camadas dentro do teto de tempo no Linux; nada borra nem treme ao mover a câmera | 3.1 | manutenção | M |
| 3.6 | Mapa de azulejos | fazer uma fase rápido | pintar, preencher e acertar a borda sozinho; mudar um azulejo muda só as linhas dele no arquivo | 3.2, 3.5 | qualquer | M |
| 3.7 | Animação em quadros | personagem 2D que se mexe | uma folha de quadros vira animação com nome, tempo e aviso no quadro marcado; dura o mesmo com qualquer número de quadros por segundo | 3.5 | qualquer | P |
| 3.8 | Projeto novo em 2D | começar criando, não configurando | um comando cria o projeto; a cena abre com fundo, chão de azulejos, personagem que anda e câmera que o segue, e roda sem edição; o projeto diz quantos pontos valem um metro | 2.3, 3.3, 3.6, 3.7 | qualquer | M |
| 3.9 | Malhas, materiais e cópias | muitas peças sem pesar | mil cópias com versões de longe; tempo e memória medidos | 1.5, 1.6, 3.1 | manutenção | G |

## 0.4 — Montar

**Entrega:** montar uma cena 2D ou 3D inteira, pela janela ou pedindo a um agente.

**Prova da versão:** uma pessoa que nunca usou o Ateliê monta uma fase 2D e uma sala 3D só com o guia; dois agentes de fabricantes diferentes montam as mesmas por MCP, e tudo se desfaz.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 4.1 | Janela com painéis | trabalhar do seu jeito | painéis se encaixam e voltam no lugar ao reabrir | 1.7, 3.1 | manutenção | M |
| 4.2 | Escolher, mover e alinhar | montar peças que encaixam | mover, girar e alinhar na grade e nos pontos de encaixe; dois módulos encostados não deixam fresta | 4.1 | manutenção | M |
| 4.3 | Criar, apagar e desfazer | errar sem medo | cem passos na janela desfeitos sem perda | 4.2 | manutenção | M |
| 4.4 | Montar em 2D na janela | desenhar a fase olhando | pintar azulejos, trocar de camada e ver a grade, tudo com desfazer | 3.6, 4.3 | manutenção | M |
| 4.5 | Materiais e entrada de glTF | trazer modelo de fora | um glTF entra, ganha material e aparece; arquivo estragado dá erro claro | 3.9, 4.1 | manutenção | M |
| 4.6 | Ver como no celular | descobrir cedo o que não cabe | a janela mostra o formato de tela e o nível escolhidos; um botão põe a cena no celular ligado pelo cabo em até dez segundos; o que passa do teto do celular vira aviso na hora de pôr | 2.4, 2.6, 2.7, 4.1 | manutenção | M |
| 4.7 | MCP do Ateliê | qualquer agente usa o editor | todo comando aparece no MCP sem código a mais; criar, mover e desfazer funcionam por ele | 3.2 | qualquer | M |
| 4.8 | Ver e medir por MCP | o agente confere o que fez | foto da cena por câmera, medidas e resumo, com teto de tamanho na resposta | 3.4, 4.7 | qualquer | M |
| 4.9 | Permissões | agente errado não estraga o trabalho | ler é livre; rodar código livre, apagar em massa e sair da pasta pedem o sim; cada recusa tem teste | 4.7 | manutenção | M |

## 0.5 — Primeiros jogos

**Entrega:** onze demos em 2D, completas e documentadas em português, e um editor em que se monta, se programa, se testa, se depura e se exporta um jogo 2D, no Linux desktop, instalado por .deb ou .rpm. No Android, com a versão final assinada, elas começam a sair na 0.6.

**Prova da versão:** as onze são jogadas do menu ao fim no Linux, salvas no meio, com as partidas gravadas repetidas; e, num Linux limpo, com o pacote instalado, um jogo 2D vai do projeto novo ao pacote sem sair da janela, fora o texto do script. As tarefas 5.28, 5.29 e 5.30 e o que falta no celular ficam para o Android, depois da 6.33.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 5.1 | Script em Lua | dar comportamento às peças | um script cria peça e reage a evento; erro nele aponta a linha e não derruba a cena; as funções do motor ficam numa lista só, que servirá a outra linguagem | 3.2 | qualquer | M |
| 5.2 | Sorteio, relógio e conta longa | a mesma partida se repete, e pensar muito não trava a tela | a mesma semente dá a mesma sequência em toda rodada; uma conta de três segundos roda ao lado sem perder quadro; script não alcança arquivo nem rede sozinho; a máquina que joga pensa por número de contas, e não por tempo | 2.6, 5.1 | qualquer | M |
| 5.3 | Testar o jogo sem tela | saber que a regra está certa sem jogar tudo de novo | um comando roda os testes das regras e repete partidas gravadas, sem placa de vídeo; uma regra errada de propósito reprova | 2.3, 5.2 | qualquer | M |
| 5.4 | Jogar no lugar | testar sem exportar | jogar, parar e voltar à cena de antes, idêntica; começa de qualquer cena e posição, com o estado que se pedir | 4.3, 5.1 | manutenção | M |
| 5.5 | Som | ouvir o mundo | tocar, repetir sem emenda, som 3D e música longa, com teste em arquivo; música, ambiente, vinheta e efeito têm volume separado | 1.3, 2.2 | qualquer | M |
| 5.6 | Telas do jogo | menu e placar | botão, lista, texto e aba por toque, mouse, teclado e controle; nada fica sob o recorte da câmera nem nas bordas de gesto; a tela se ajeita em janela de qualquer tamanho | 2.2, 2.3 | manutenção | G |
| 5.7 | Opções e idiomas | jogar do seu jeito e na sua língua | vídeo, som, teclas e idioma, aplicados sem reabrir | 2.4, 5.5, 5.6 | manutenção | M |
| 5.8 | Salvar | não perder a partida | vários espaços e salvamento automático; versão, conversão do formato antigo, cópia de segurança e arquivo estragado | 3.1 | qualquer | M |
| 5.9 | Movimentos e efeitos em 2D | a peça desliza, a carta vira, a tela treme | deslizar, virar, escurecer, tremer, mudar o tom, chuva, poeira e animação de golpe por cima da cena, chamados do script; cada um desliga nas opções; tempo medido | 2.6, 3.5, 3.7, 5.1, 5.7 | qualquer | M |
| 5.10 | Arte e som de começo | começar um jogo sem parar para desenhar | pelo menos: azulejos com borda, personagem que anda nas quatro direções, peças de tabuleiro, baralho, pedras de dominó, letras com acento e vinte sons; cada arquivo com autor, origem e licença aberta, e arquivo sem isso é recusado | 1.6, 3.6, 3.7 | qualquer | G |
| 5.11 | Molde das demos | toda demo nasce completa e documentada | um comando cria a pasta com menu, opções, salvar, testes e README em português, e ela roda sem edição; o molde traz a conferência que vale para todas: do menu ao fim, com salvar e voltar, e a mesma partida gravada terminando igual em toda rodada; demo que não passa nela, ou sem README, é recusada | 2.7, 3.8, 5.3, 5.7, 5.8 | qualquer | M |
| 5.12 | Demo: jogo da velha | provar o caminho inteiro com o jogo mais simples | contra a máquina ou outra pessoa, com placar; a máquina difícil não perde em nenhuma partida possível; joga-se por toque, mouse, teclado e controle; menu, opções, salvar e exportar funcionam | 5.11 | qualquer | P |
| 5.13 | Demo: pong | provar o tempo real | dois no mesmo aparelho, com dois dedos ao mesmo tempo e cada um na sua raquete, ou contra a máquina; a mesma gravação dá o mesmo placar em toda rodada; atraso do som medido | 5.5, 5.12 | qualquer | P |
| 5.14 | Demo: 2048 | provar gesto e peça que desliza | deslizar com o dedo e com as setas; o recorde sobrevive a fechar; em mil partidas sorteadas, a soma das peças na mesa é sempre a das que foram sorteadas; desfazer devolve mesa, pontos e sorteio de antes; a mesma semente dá a mesma partida nos dois | 5.9, 5.12 | qualquer | P |
| 5.15 | Demo: Empurra-caixas | provar fase em arquivo de texto | vinte fases nossas, em arquivo de texto; a solução gravada de cada uma termina com todas as caixas no lugar; desfazer até o começo devolve a fase inicial | 5.10, 5.12 | qualquer | M |
| 5.16 | Demo: damas | provar regra com obrigação | regra brasileira, com a fonte citada e um teste por regra; a contagem de sequências de lances até a profundidade 8 bate com a de outro programa; três níveis, e cada um vence o de baixo; números em docs/demos.md | 5.12 | qualquer | M |
| 5.17 | Demo: xadrez | provar conta pesada sem travar | a contagem de sequências de lances bate com a publicada em seis posições conhecidas; cada regra, o mate e cada tipo de empate com teste próprio; FEN e PGN lidos e gravados de volta iguais; três níveis nossos, e cada um vence o de baixo; a máquina pensa sem a tela perder quadro; números em docs/demos.md | 5.16 | qualquer | G |
| 5.18 | Demo: dominó | provar informação escondida | quatro jogadores, sozinho ou em dupla; em mil partidas cada pedra aparece uma vez só e os pontos batem com as mãos; trocar as pedras que a máquina não vê não muda a jogada dela; números em docs/demos.md | 5.9, 5.10, 5.12 | qualquer | M |
| 5.19 | Demo: truco | provar blefe e regra que varia | truco paulista em dupla, com pedido, aumento e mão de onze; o truco mineiro sai de outro arquivo de regra, sem mudar o código; trocar as cartas que a máquina não vê não muda a decisão dela; em mil partidas, de 5% a 30% dos pedidos dela são blefe; números em docs/demos.md | 5.18 | qualquer | M |
| 5.20 | Demo: pôquer | provar aposta e conta de mão | Texas hold'em com fichas sem valor; a contagem das 2.598.960 mãos bate nas dez categorias; a melhor de sete cartas e o pote dividido com teste; as fichas da mesa somam sempre o mesmo; trocar as cartas que a máquina não vê não muda a decisão dela; sem compra, anúncio nem prêmio; números em docs/demos.md | 5.19 | qualquer | M |
| 5.21 | Física 2D com Box2D | pular, cair e empurrar | caixas, rampas, plataformas e raios, com testes sem placa; o mesmo percurso termina igual em toda rodada; o jogo e a cena só veem a nossa interface, e um teste reprova quem incluir o Box2D fora do módulo dele | 2.1, 3.1 | qualquer | M |
| 5.22 | Fichas do jogo | heróis, itens e inimigos numa tabela, não no código | a tabela se edita na janela, em texto e por MCP; campo errado é recusado com o motivo; duas mil fichas de cada tipo, com heróis, itens, habilidades e inimigos juntos, abrem dentro do teto | 4.1, 4.7 | qualquer | M |
| 5.23 | Mapa que o jogo entende | parede barra, lava machuca, porta leva a outro mapa | passagem por lado; terreno que machuca, balcão e escada; regiões com encontros; fundo com profundidade; mapa que dá a volta; árvore de mapas e passagem de um para outro; tudo pintado na janela e com desfazer | 4.4, 5.1 | qualquer | M |
| 5.24 | Eventos sem código | fazer um baú, uma porta e uma missão sem programar | páginas com condição, os cinco gatilhos, rota de movimento, chaves, variáveis e evento que outros chamam; comandos prontos para dar, tirar, comprar e vender item, abrir tela, tocar som, mudar de mapa e começar batalha; o mesmo evento se escreve pela janela, em texto e por MCP, e se testa sozinho; dá para procurar evento e mudar chave durante o teste; seis mil chaves, seis mil variáveis e um evento de 25 páginas funcionam | 5.4, 5.5, 5.6, 5.22, 5.23 | manutenção | G |
| 5.25 | Conversas | personagem fala, e a pessoa escolhe | texto com rosto, escolha e número, em mais de um idioma; o texto cabe na tela ou é apontado | 5.6, 5.7, 5.24 | qualquer | M |
| 5.26 | Demo: minimetroidvania | provar física, câmera e mundo ligado | três habilidades que abrem caminho, mapa, um chefe e pontos de salvar; carregar um ponto devolve lugar, habilidades e portas abertas; um percurso gravado do começo ao fim termina igual | 5.4, 5.5, 5.9, 5.10, 5.12, 5.21, 5.23 | manutenção | G |
| 5.27 | Demo: RPG pequeno | provar que se monta um RPG quase sem código | vila, masmorra, conversa com escolha, itens, equipamento, loja, batalha por turno e fim; script só na pasta da batalha, que se testa sozinha; um percurso gravado do começo ao fim termina igual; um mapa de 256 por 256 roda dentro do teto | 5.5, 5.9, 5.10, 5.12, 5.22, 5.25 | manutenção | G |
| 5.28 | Certificado da versão final | provar de quem é e que ninguém mexeu | o certificado fica ao lado do pacote e traz o hash dele, o de cada arquivo de dentro, commit, certificado do commit, versões do Ateliê e das ferramentas, e licenças, com duas assinaturas, Ed25519 e ML-DSA-87; um byte trocado, um arquivo a mais ou a menos, uma assinatura a menos ou chave errada são recusados; chave que a pessoa não conhece é dita como desconhecida, nunca como certa; a troca vale para a chave anunciada e só para ela; gerar duas vezes dá o mesmo pacote, antes de assinar; a versão do Ateliê que traz isto já sai assim; a conferência roda sem o Ateliê instalado; na Play, vale para o pacote enviado | 1.11, 2.7 | manutenção | M |
| 5.29 | Assinar e conferir para a loja | publicar sem recusa e atualizar sem susto | um comando gera o pacote da loja (AAB) e confere versão-alvo, 16 KB, 64 bits e permissões antes de enviar; a assinatura pós-quântica é conferida num Android 17; o ensaio de chave perdida foi feito | 5.28 | manutenção | M |
| 5.30 | Proteção básica | não entregar o jogo aberto | sem nomes nem mensagens de depuração, scripts compilados; o mapa de erros fica fora do pacote; licenças à vista; tamanho e tempo medidos | 5.1, 5.28 | qualquer | M |
| 5.31 | Requisitos da Seriema fechados | saber o que falta para a linguagem servir ao projeto | cada requisito aponta quem o pediu, demo ou ferramenta do Ateliê, e o teste que o prova por inteiro; nada da Seriema entra no código | 5.13, 5.14, 5.15, 5.17, 5.20, 5.26, 5.27 | manutenção | P |
| 5.32 | Ver e mexer na cena 2D | pôr gente, porta e baú em cima do mapa, olhando | a vista mostra a cena 2D como o jogador a desenha, com imagens, camadas e azulejos; escolher, arrastar, girar, duplicar e apagar uma peça, com grade e desfazer; as dez cenas do RPG e as dos tabuleiros abrem iguais à foto do jogador | 3.5, 4.2, 4.4 | manutenção | G |
| 5.33 | Painel de arquivos | achar e abrir tudo do projeto sem sair da janela | a janela abre pela pasta do projeto, a que tem o projeto.toml, e um mapa ou uma cena de subpasta acha a arte certa; um clique abre a cena, o mapa, as fichas ou o evento, e um script abre no editor de texto escolhido; criar, mudar o nome e mandar para a lixeira; o que não abre diz o motivo na janela | 4.1, 5.22, 5.23, 5.24 | qualquer | M |
| 5.34 | Jogar na janela do jogo | jogar de verdade enquanto se monta | F5 guarda numa cópia o que ainda não foi gravado e abre o jogador noutra janela, em 2D, com teclado, mouse, controle e som, na cena aberta ou na primeira; fechar ou travar o jogo não mexe no editor nem na cena | 5.4, 5.33 | manutenção | M |
| 5.35 | Registro na janela | saber o que o jogo disse e onde errou | o que o script diz, os avisos do motor e os erros aparecem no painel na hora, com procura e filtro; um clique abre o arquivo na linha; cem mil linhas não travam a janela | 5.34 | qualquer | M |
| 5.36 | Testes na janela | ver logo se a mudança quebrou o jogo | um botão roda todos os testes do projeto, ou um só; cada um aparece certo, caído ou em andamento, com o motivo e a linha; dá para parar no meio, e a janela continua livre | 5.3, 5.35 | qualquer | M |
| 5.37 | Depurador dos scripts | ver o script por dentro enquanto ele roda | ponto de parada, com condição; parar, seguir, entrar, passar por cima e sair de uma função; ver a pilha, as variáveis e os campos da peça, e mudar um valor; parar sozinho no erro; tudo na janela e, pelo protocolo aberto DAP, num editor de fora; sem depurador ligado, o jogo não fica mais lento | 5.1, 5.35 | manutenção | G |
| 5.38 | Extensão em Lua | dividir funções entre jogos sem recompilar | uma pasta em extensoes/, com nome, versão e o que ela pede, dá funções novas aos scripts e ouve os avisos do jogo; duas juntas não se atropelam; a que falta ou erra diz qual é, e a linha; há um exemplo, um molde por comando e testes dela sozinha | 5.1, 5.3 | manutenção | M |
| 5.39 | Extensão em C++ | chegar aonde o script não chega, sem mudar o motor | um comando cria e compila a extensão fora do repositório do Ateliê; ela dá funções ao script, anda a cada passo, desenha e lê entrada pelas mesmas funções dos módulos; a feita para outra versão do motor é recusada com o motivo; a de um projeto de fora só carrega depois do sim; vai junto no pacote do jogo; há um exemplo e um guia | 5.38, 2.7, 4.9 | manutenção | G |
| 5.40 | Exportar pela janela | entregar o jogo sem abrir o terminal | um botão gera o pacote para Linux do projeto aberto, mostra o andamento e o que falta, como arte sem crédito, e abre a pasta no fim; o pacote sai igual, byte a byte, ao do comando | 2.7, 5.35 | qualquer | P |
| 5.41 | Pacote .deb do Ateliê | instalar com um clique no Debian, no Ubuntu e no Mint | instala num Ubuntu 24.04 limpo, aparece no menu, e dele se cria um projeto, se joga, se testa e se exporta, sem o código do Ateliê; nada se grava na pasta do sistema; desinstalar tira tudo e não toca nos projetos; licenças dentro | 2.7, 4.3 | manutenção | M |
| 5.42 | Pacote .rpm do Ateliê | instalar com um clique no Fedora e nos da família Red Hat | o mesmo que o .deb, num Fedora limpo; os dois saem da mesma lista de arquivos | 5.41 | qualquer | P |
| 5.43 | CI gera os pacotes | ter o pacote pronto em toda versão, sem depender da máquina de ninguém | a cada etiqueta de versão, e por um botão, o GitHub compila e deixa o .deb e o .rpm para baixar, com a soma de cada um; por enquanto ele só empacota, e quem testa é o validador; nenhuma senha no arquivo, e as ações presas pelo resumo | 5.41, 5.42 | manutenção | P |
| 5.44 | Jogos em .deb e .rpm | quem recebe o jogo instala com um clique | o exportar, no comando e na janela, gera .tar.gz, .deb ou .rpm do mesmo projeto; o jogo instalado abre pelo menu, com nome e ícone, e guarda partida e opções na pasta da pessoa; as onze demos saem nos três, e uma abre num Ubuntu e num Fedora limpos; dois jogos instalados não se atropelam | 2.7, 5.40, 5.42 | manutenção | M |
| 5.45 | Abrir e guardar pela janela do sistema | a pessoa escolhe a pasta como em qualquer programa | abrir projeto, guardar como e exportar usam a janela de arquivos do próprio sistema, com a nativefiledialog-extended (Zlib) inteira em editor/externos e o crédito dela; cancelar não muda nada; sem essa janela no sistema, digita-se o caminho; nos testes, nenhuma janela abre | 5.33 | qualquer | P |

## 0.6 — Dominó no celular e em rede

**Entrega:** o dominó e a coleção de mesa jogam bem no celular, saem em APK com um comando, e duas pessoas jogam juntas no mesmo Wi-Fi ou por convite, sem servidor nosso.

**Prova da versão:** uma partida inteira de dominó, no x1 e em dupla, no Linux e no Android; outra em rede entre os dois, com queda e volta; os testes de ataque passam.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 6.1 | Contrato de ferramenta | toda ferramenta se explica sozinha | nome, medidas com limite e padrão, em arquivo lido por programa; ferramenta sem limite é recusada | 1.1 | qualquer | M |
| 6.2 | Blender ao lado, sem janela | usar tudo o que o Blender sabe fazer | roda script, sobrevive a erro no script, volta sozinho se cair e fecha junto com o Ateliê | 6.1 | manutenção | M |
| 6.3 | Peça direto na memória | ver a mudança na hora | formato documentado; peça de 12 mil triângulos aparece na cena em até 50 ms | 3.9, 6.2 | manutenção | M |
| 6.5 | Conferência de peça | peça ruim não entra na cena | furo, face virada, UV, normal, encaixe na grade e resultado igual com a mesma seed; uma peça estragada por regra é recusada | 6.2 | qualquer | M |
| 6.12 | Ler arquivos de pintura | usar a textura sem exportar | `.kra`, `.ora`, `.psd` e `.png` abrem sem o programa instalado; arquivo estragado não derruba nada | 1.1 | qualquer | M |
| 6.13 | Textura viva | pintar no Krita, GIMP ou PhotoCraft e ver na cena | salvar atualiza a cena em até um segundo, sem piscar | 4.5, 6.12 | qualquer | M |
| 6.17 | Personagem 2D por partes | muitos personagens sem desenhar cada um | as camadas de um arquivo de pintura viram partes que se trocam e mudam de cor; sai a folha de quadros nas quatro direções, e as partes não se soltam em nenhum quadro | 3.7, 6.12 | qualquer | M |
| 6.32 | Coleção de mesa | quatro jogos de mesa num jogo só, sem copiar nenhum | um script junta jogo da velha, damas, xadrez e dominó numa pasta só, lidos das demos sem mudar nada nelas; cada um, aberto pela estante, termina o percurso dele com a mesma partida guardada e a mesma tela da demo sozinha; a estante mostra a partida no meio, nos dois idiomas; a coleção se exporta | 5.12, 5.16, 5.17, 5.18 | qualquer | P |
| 6.33 | Jogo de mesa no Android | jogar no celular o que já se joga no Linux | o exportador gera o APK da coleção de mesa e do dominó; num emulador e num celular com Android 10 ou mais novo, os dois são jogados com o dedo do menu ao fim, com som, em pé e deitado, e voltam à partida depois de sair; no emulador com Android 8 e 9, abrem ou dizem com clareza o que falta; a versão assinada para a loja continua nas tarefas 5.28 a 5.30 | 2.1, 2.2, 6.32 | manutenção | G |
| 6.34 | Conexão entre aparelhos | dois aparelhos trocam mensagens no mesmo Wi-Fi | o motor abre e encerra conexão por ENet, atrás de uma interface nossa, no Linux e no Android; o script só alcança a rede num jogo que a declara, e só para a partida; toda mensagem tem tamanho máximo, formato conferido e limite por segundo; mensagem cortada, trocada ou repetida é recusada sem derrubar o jogo, e cada caso tem teste; atraso e perda de pacote são simulados em teste, numa máquina só | 2.1 | manutenção | G |
| 6.35 | Sala no mesmo Wi-Fi | chamar quem está perto para jogar | um jogador cria a sala e os outros a veem na lista, ou entram por código quando a lista não a mostra; só entra quem está na rede local; versão diferente é recusada com aviso claro; quem criou vê quem entrou, tira alguém e começa; o nome digitado é limitado e conferido; as telas servem para toque, teclado e controle, em pé e deitado, e para qualquer jogo de mesa; um Linux e um Android entram na mesma sala | 6.33, 6.34 | manutenção | M |
| 6.36 | Dominó em rede | jogar dominó com os amigos, cada um no seu aparelho | o aparelho que criou a sala embaralha, confere cada jogada e manda a cada um só a visão dele, e um teste prova que a mão dos outros nunca sai; x1 e dupla, com a máquina nos lugares vazios; jogada fora da vez ou inválida é recusada; cem partidas em teste terminam iguais em todos os aparelhos, com atraso e perda simulados | 6.35 | qualquer | M |
| 6.37 | Queda e volta na partida em rede | perder o Wi-Fi sem perder a partida | quem cai tem um tempo para voltar ao mesmo lugar, e a máquina joga por ele enquanto isso; só volta ao lugar quem era dono dele; se cai quem criou a sala, os outros recebem aviso, e a partida fica guardada no aparelho dele para continuar; pausar o aplicativo no celular segue a mesma regra; cada caso tem teste, e a partida é jogada até o fim entre dois aparelhos de verdade | 2.2, 6.36 | manutenção | M |
| 6.38 | Segurança da partida em rede | jogar com outra pessoa sem abrir o aparelho a ela | a conversa é cifrada com uma biblioteca conhecida, sem cifra inventada aqui; cada ataque tem teste que falha sem a defesa: escutar, alterar, repetir, fingir ser outro, entrar sem convite, tomar o lugar de quem caiu, encher de mensagens, usar o jogo para inundar um terceiro, mandar mensagem cortada ou enorme, pôr comando ou marca no nome, jogar fora da vez e pedir a mão alheia; o sorteio nasce de um número de cada jogador e se confere no fim da partida; uma rodada de mensagens aleatórias com conferência de memória não acha falha | 6.34 | manutenção | G |
| 6.39 | Convite pela internet | jogar com um amigo de longe, sem servidor nosso | quem cria a sala gera um código, o amigo devolve outro, e os dois aparelhos se ligam direto; o endereço vem de serviço STUN público, com mais de um na lista, e a resposta que não casa com a pergunta é recusada; o código vale uma vez e por pouco tempo, leva a chave, e o jogo avisa que ele mostra o endereço de internet; a espera não perde a porta; quando a rede não deixa, o aviso diz o que tentar; testes simulam roteador que deixa e que não deixa, sem sair da máquina | 6.37, 6.38 | manutenção | G |
| 6.40 | Pronto para amigos e lojas | ligar depois a lista de amigos do Google, da Steam e de outras, sem refazer a partida | quem é o jogador, a lista de amigos, a presença e o convite ficam atrás de uma interface, separada da conexão; o jogo funciona sem loja nenhuma; um serviço de mentira, em teste, chama um amigo e a partida começa; um jogador do Android e um do Linux, de serviços diferentes, jogam juntos; nenhum código fechado de loja entra no repositório, e ele se liga como extensão | 6.35 | manutenção | M |

## 0.6.1 — Jogo 2D no navegador

**Entrega:** mandar um link, e a pessoa joga na hora, sem instalar.

**Prova da versão:** o dominó e a coleção de mesa saem para a web com um comando e jogam uma partida inteira no navegador do computador e do celular; as fotos são comparadas com as do Linux.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 11.1 | Dominó abre no navegador | a prova de que o motor 2D chega à web | o motor 2D compila para WebAssembly sem mudar o jogo; o desenho 2D ganha uma segunda versão, em WebGL 2, atrás da mesma interface, e as fotos batem com as do Vulkan dentro da margem; toque, mouse e teclado respondem, e o som começa no primeiro toque; navegador sem WebGL 2 recebe aviso claro; o Linux e o Android seguem iguais | 6.33 | manutenção | G |
| 11.2 | Partida guardada e tela do celular na web | fechar a aba não perde o jogo | a partida volta ao reabrir a página; deitado e em pé, o menu e a mesa cabem na tela; aba escondida para o jogo e o som; navegador que não guarda dados avisa antes de a partida começar | 11.1 | manutenção | M |
| 11.3 | Exportar para a web | qualquer jogo 2D vira página com um comando | o exportador gera uma pasta que abre em servidor comum de arquivos, sem nada de fora; leva os créditos e diz o tamanho a baixar; jogo com parte que a web não tem é recusado com o motivo; um teste abre a página sem janela e joga | 11.1 | manutenção | M |
| 11.4 | Coleção de mesa no navegador | todos os jogos de mesa num link só | cada jogo da coleção abre, joga uma partida inteira e volta ao menu no navegador do computador e do celular | 11.2, 11.3 | qualquer | M |
| 11.5 | Partida em rede pelo navegador | quem está no link joga com quem tem o aplicativo | a conexão usa WebRTC, atrás da mesma interface da rede; navegador e aplicativo jogam a mesma partida; os testes de ataque da 6.38 passam também por esse caminho; o convite segue sem servidor nosso, e o aviso diz quando a rede não deixa | 6.39, 11.2 | manutenção | G |

## 0.7 — Mundo 3D

**Entrega:** personagem que anda, colide e se mexe num mundo com física.

**Prova da versão:** um personagem atravessa um percurso com escada, água e queda, igual em cem repetições, no Linux e no celular.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 7.1 | Física com Jolt | colisão confiável | caixas, terreno, raios e consultas, com testes sem placa; o jogo e a cena só veem a nossa interface, e um teste reprova quem incluir o Jolt fora do módulo dele | 1.3 | qualquer | M |
| 7.2 | Cena vira colisão | não modelar duas vezes | terreno e construções entram sozinhos, com tempo medido | 1.5, 3.1, 7.1 | qualquer | M |
| 7.3 | Personagem | andar bem | andar, escada, nado e queda no percurso de prova | 2.1, 2.3, 7.2 | manutenção | M |
| 7.4 | Achar caminho | bichos e pessoas que não travam | o caminho desvia de uma parede recém-posta | 7.2 | qualquer | M |
| 7.5 | Animação | movimento natural | mistura de movimentos e pé que assenta no chão | 3.9 | manutenção | G |
| 7.6 | Pano e corpo mole | roupa e queda | o pano não atravessa o corpo; o corpo cai conforme o terreno | 7.3, 7.5 | manutenção | M |
| 7.7 | Rever a partida | estudar e mostrar | voltar, avançar e trocar de câmera; a repetição acaba no mesmo estado | 5.8, 7.3 | manutenção | G |
| 7.8 | Sol, sombra, céu e nuvens | luz de fora convincente | as cenas de prova usam a mesma luz, com fotos aprovadas nos três níveis de qualidade | 2.4, 3.9 | manutenção | G |
| 7.9 | Projeto novo em 3D | começar criando, não configurando | um comando cria o projeto; a cena abre com chão, sol, céu, câmera e uma pessoa de 1,75 m, e roda nos dois sem edição; uma imagem 2D dentro da cena 3D e uma peça 3D dentro de uma cena 2D aparecem certas nos dois | 2.3, 3.3, 3.8, 7.8 | qualquer | M |
| 7.10 | Cena por pedido | descrever e receber uma base | "sala de 4 por 5 com porta" e "fase com três plataformas" saem com as medidas certas por dois modelos diferentes, e um desfazer tira tudo | 3.8, 7.9, 4.8, 4.9 | qualquer | M |

## 0.8 — Mundo 2D

**Entrega:** mundos em 2D com luz, partículas, mapas de fora, terreno por semente e muita gente andando sem se atropelar.

**Prova da versão:** uma cena 2D com mapa do Tiled, noite com tocha, fumaça e uma tropa que desvia dos obstáculos roda igual em duas máquinas.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 12.1 | Mapas do Tiled e do LDtk | quem já tem mapas traz todos, sem refazer | `.tmx`, `.tmj` e `.ldtk` viram o nosso mapa, com camadas, folhas, azulejo virado, colisão e objetos, e o nosso mapa sai em `.tmj`; ida e volta não perde o que os dois têm, e o que não couber é dito pelo nome; arquivo estragado não derruba nada; lê-se o formato publicado de cada um, com o crédito, sem trazer o código deles | 5.22 | qualquer | M |
| 12.2 | Ruído nosso, igual em toda máquina | a mesma semente dá o mesmo mundo para todo mundo | ruído suave, em camadas, cristas, células e deformação, só com contas inteiras, para o jogo, os scripts e os mapas; cada uso com a sua sub-semente, e mudar um não muda o outro; um mapa de prova sai igual, byte a byte, com GCC e com Clang, com e sem otimização; tempo medido | 5.2 | qualquer | M |
| 12.3 | FastNoise2 para criar texturas | textura e enfeite variados, sem custo no jogo | o FastNoise2 (MIT), com o crédito, gera imagens e texturas quando se cria o projeto, pelo editor de grafos; o resultado é gravado em arquivo; o jogo pronto não leva a biblioteca, e um teste reprova quem a incluir no jogador | 12.2 | qualquer | M |
| 12.4 | RVO2 posto à prova | só entra o que se provou | uma cópia do RVO2 (Apache-2.0) num repositório à parte, com o crédito, ganha testes: ninguém atravessa ninguém, todos chegam, a mesma entrada dá o mesmo resultado, lugar apertado, cruzamento e muita gente, com o tempo medido; um teste de mutação mostra quantos erros postos de propósito eles pegam; as correções vão oferecidas ao projeto de origem; no fim, uma conta curta diz se ele serve, e uma pessoa decide | — | qualquer | M |
| 12.5 | Luz e sombra em 2D | noite, tocha e lanterna mudam o clima do jogo | a cena 2D tem luz ambiente e luzes com cor, alcance e força, criadas e arrastadas no editor e mudadas por script; a peça pode ter mapa de relevo, e a luz o respeita; paredes do mapa e peças marcadas fazem sombra; cena sem luz sai igual a antes, ponto a ponto; trinta e duas luzes, oito delas com sombra, a 60 quadros por segundo no nível baixo | 3.5, 3.6 | qualquer | G |
| 12.6 | Partículas em 2D | fogo, fumaça, faísca e folha ao vento sem desenhar cada quadro | um emissor posto na cena, com taxa, vida, velocidade, gravidade, cor e tamanho ao longo da vida, ajustado no editor com o resultado na hora e ligado por script ou evento; seis modelos prontos: fogo, fumaça, faísca, folha, neve e explosão; as partículas não mudam as regras do jogo nem a partida gravada; dez mil a 60 quadros por segundo no nível baixo | 5.9 | qualquer | M |
| 12.7 | Caminho que desvia em 2D | inimigo e aldeão chegam aonde devem sem prender na parede | script e evento pedem o caminho até um ponto ou uma peça, e a peça o segue; vale em mapa de azulejos, de quatro e de oito direções, com terreno que custa mais; porta que abre ou fecha refaz o caminho; sem caminho, o jogo recebe a resposta e não trava; o editor mostra por onde se passa; só com contas inteiras, e a mesma partida se repete igual; cem pedidos num mapa de 256 por 256 com o tempo medido | 3.6 | qualquer | M |
| 12.8 | Muitas unidades sem se atropelar | um grupo anda junto e cada um desvia do outro | se o RVO2 passou, ele entra atrás de uma interface nossa, com o crédito; senão, entra o nosso; duzentas unidades num mapa 2D seguem o caminho, desviam umas das outras e das paredes, e chegam, a 60 quadros por segundo; a mesma partida se repete igual | 12.4, 12.7 | qualquer | M |

## 0.9 — Editor e agentes

**Entrega:** escrever o código, montar as telas e pedir ajuda a um agente sem sair da janela.

**Prova da versão:** um jogo pequeno é programado e ganha suas telas sem sair da janela; um agente repete o trabalho só pelo MCP.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 14.1 | Servidor certifica sozinho | certificar sem ocupar a máquina de ninguém | pedido novo é validado e certificado sem ninguém mandar; sem revisão de outro modelo não junta; a chave nunca entra na imagem | 1.9, 1.12 | manutenção | G |
| 14.2 | Programas ao lado por MCP | o agente usa Blender e PhotoCraft pela mesma porta | os comandos deles aparecem com o nome do programa; programa fechado dá erro claro | 4.9 | qualquer | M |
| 14.3 | Editor de código na janela | mexer no script sem sair do Ateliê | um script abre numa aba com cores de Lua e de C++, números de linha, procurar e trocar, desfazer e completar os nomes do Ateliê; erro e ponto de parada do depurador aparecem na linha; usa o ImGuiColorTextEdit (MIT), inteiro em editor/externos e com o crédito, sobre o Dear ImGui; a versão 1.90, que vem com o The Forge, é antiga para ele: primeiro se decide entre atualizá-la e usar uma versão anterior do editor; dedo, teclado e letra do tema continuam valendo; mudança de fora não se perde | 5.33, 5.37 | qualquer | G |
| 14.4 | Tela que segue o estado | quem faz a tela diz como ela é, e não como mudá-la | em Lua, um componente é uma função que devolve a tela a partir dos valores, e funções se combinam; mudou o valor, só o que depende dele é refeito; o foco, a rolagem e o texto em edição continuam onde estavam; é feito sobre as telas de hoje, e as que estão em arquivo seguem valendo; mil linhas mudando cabem no tempo de um quadro | 5.6 | qualquer | G |
| 14.5 | Componentes de tela prontos | HUD, painel e jogo só de telas sem começar do zero | tabela que ordena e filtra, gráfico de linha e de barras, barra de progresso, abas, janela que se move e se recolhe, dica, aviso que some, campo de texto e arrastar de um lugar a outro; variantes e quatro temas trocados num lugar só; um componente feito com os outros se guarda em arquivo e serve em outro projeto; tudo por dedo, mouse, teclado e controle; um exemplo pequeno de gerenciamento, só de telas, usa todos | 14.4 | qualquer | G |
| 14.6 | SVG nas telas | ícone e enfeite nítidos em qualquer tamanho | o ThorVG (MIT), da 1.2.0 em diante e com o crédito, transforma o SVG do projeto em imagem quando o jogo é montado, num programa à parte, com teto de tempo e de memória; o jogo pronto leva só as imagens, nos tamanhos pedidos, e nunca abre SVG; texto, caixas e botões continuam nas nossas telas; arquivo estragado, ou que aponte para fora do projeto, é recusado com o motivo; Lottie fica para depois, pelas falhas de segurança que teve em 2026 | 5.6 | qualquer | M |
| 14.7 | MCP que alcança o editor inteiro | o agente faz e confere um jogo 2D sem pedir que alguém clique | o servidor trabalha na cena aberta na janela, e um desfazer da pessoa tira o que o agente fez; a foto mostra também a cena 2D e as telas; há ferramentas para pintar o mapa, abrir o jogo e ler o registro, rodar os testes e exportar; o que pede sim de uma pessoa é perguntado na janela, sem fechar o servidor; dois agentes de fabricantes diferentes montam, testam e exportam uma fase pequena só pelo MCP | 4.9 | qualquer | G |
| 14.8 | Conversa com agentes no editor | falar com a IA sem trocar de janela | um painel de conversa abre, por ACP, o agente que a pessoa já tem instalado; dois agentes de fabricantes diferentes abrem e já recebem o MCP; o que o agente muda aparece na cena na hora, e um desfazer tira; o que pede sim aparece como pergunta no painel; dá para parar no meio; o editor não guarda senha nem chave de agente nenhum | 1.7, 14.7 | manutenção | G |

## 0.10 — Peças com o Blender

**Entrega:** peças com medida certa, criadas, ajustadas e achadas no Ateliê, com o Blender por trás.

**Prova da versão:** uma peça vai da ferramenta ao jogo, com medida, foto e colisão conferidas, e volta do Blender sem perder posição nem material.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 13.1 | Controles da peça | ajustar sem escrever código | os controles nascem do contrato, sem código por peça | 1.7, 6.3 | manutenção | M |
| 13.2 | Primeiras ferramentas no catálogo | começar com peças úteis | parede, piso, escada, telhado, terreno, pedra e árvore geram com o padrão e passam na conferência | 6.5 | qualquer | G |
| 13.3 | Criador de ferramentas | fazer a sua sem começar do zero | um comando cria gerador, contrato e teste, e passa sem edição | 6.5 | qualquer | M |
| 13.4 | Catálogo com foto | achar a peça olhando | uma página com foto, medidas, licença e situação de cada peça; foto só se refaz quando a peça muda | 13.2 | qualquer | M |
| 13.5 | Peça pronta para jogo | peça pronta para jogo | versões de longe, texturas de cada plataforma e caixa de colisão, com foto comparada à do Blender | 2.5, 3.9, 6.5 | manutenção | M |
| 13.6 | Ida e volta com a janela do Blender | modelar à mão quando o script não basta | salvar no Blender atualiza a cena e guarda posição e material | 6.3 | manutenção | M |
| 13.7 | Luz calculada pelo Blender | luz bonita no celular, sem custo na hora | a sala de prova com luz já calculada roda no celular dentro do teto; foto aprovada ao lado da do Linux | 2.6, 7.8, 6.3 | manutenção | G |
| 13.8 | Receitas de modelagem | o agente modela por etapas, não de uma vez | três receitas, da medida à foto, feitas do começo ao fim por dois modelos diferentes | 4.8, 6.5 | qualquer | M |

## 0.11 — Imagem 3D

**Entrega:** interiores, noites e metais convincentes no computador, e leveza no celular.

**Prova da versão:** fotos lado a lado com a versão anterior e tempo por efeito, nos três níveis de qualidade.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 8.1 | Não desenhar o que está tapado | cenas maiores | a conta passa para a placa; nada pisca ao virar a câmera | 3.9 | manutenção | G |
| 8.2 | Cantos, junção de quadros, clarão e exposição | imagem estável e com profundidade | cada efeito liga e desliga, com foto e tempo | 7.8 | manutenção | M |
| 8.3 | Movimento de cada ponto | base para FSR e reflexos | tudo o que se mexe diz de onde veio; prova com folha, água e pano | 8.2 | manutenção | M |
| 8.4 | FSR 3.1 no Linux | mais quadros por segundo | quatro modos de qualidade, com ganho medido | 8.3 | manutenção | G |
| 8.5 | SMAA para placa fraca | borda lisa e barata | liga e desliga, sem rastro em movimento | 8.2 | qualquer | M |
| 8.6 | Muitas luzes com sombra | cena de noite | cem luzes numa cena, com tempo medido | 7.8 | manutenção | G |
| 8.7 | Luz rebatida | interior claro sem luz falsa | uma sala clareia pela porta aberta | 8.6 | manutenção | G |
| 8.8 | Reflexos na tela | água, metal e pedra molhada | refletem a cena, com foto aprovada | 8.3 | manutenção | M |
| 8.9 | Sombras melhores | peça assentada no chão | sombra de contato e beira macia, escolhidas por foto | 7.8 | manutenção | M |
| 8.10 | Partículas com colisão | fogo, poeira e folha | batem no chão, também fora da tela para as que importam | 8.2 | manutenção | M |

## 0.12 — Imagem avançada

**Entrega:** cabelo e raios, para o computador que aguenta.

**Prova da versão:** tudo liga e desliga; desligado, o tempo é igual ao da versão anterior.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 10.1 | Cabelo | personagem de perto | dois jeitos comparados no mesmo personagem; o melhor fica | 7.5, 8.3 | manutenção | G |
| 10.2 | Sombra por raio | sombra exata | tempo e memória medidos | 8.1 | manutenção | G |
| 10.3 | Reflexo por raio | reflexo do que está fora da tela | melhor que o de tela nas mesmas fotos | 8.8, 10.2 | manutenção | G |

## 0.13 — Firmeza

**Entrega:** confiar o seu projeto ao Ateliê.

**Prova da versão:** todas as provas anteriores passam, e as onze demos da 0.5 abrem sem perda.

| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |
|---|---|---|---|---|---|---|
| 9.1 | Formatos firmes | projeto de hoje abre amanhã | cena, contrato e MCP com versão; mudança que quebra exige conversor testado | 4.7, 5.8, 6.1 | manutenção | M |
| 9.2 | Guia completo | aprender sozinho | do zero a um jogo pequeno em 2D e outro em 3D, no Linux e no celular, em português e inglês, com cada passo testado | 7.9, 5.12, 7.3 | qualquer | M |
| 9.3 | Pacotes para instalar | usar sem compilar | o .deb e o .rpm passam de uma versão para a seguinte sem perder ajuste nem projeto, e abrem em mais duas distribuições limpas; um pacote que dispensa instalar serve às outras | 5.41, 5.42 | qualquer | M |
| 9.4 | Acessibilidade do editor | mais gente consegue usar | tudo por teclado, letra que aumenta, cores com contraste medido e nada dito só pela cor | 5.4 | qualquer | M |
| 9.5 | Proteção forte no Android | custar caro para quem copia | funções escolhidas embaralhadas com O-MVLL e arquivos cifrados com AES-256; tempo e tamanho medidos; dois modelos de IA tentam recuperar uma função de prova, e o tempo que levaram fica escrito | 5.30 | manutenção | M |
