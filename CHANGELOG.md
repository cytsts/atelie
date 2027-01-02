# Mudanças

O que mudou em cada versão, para quem usa. A mais nova em cima.

## 0.0.0

Regras, roteiro e ferramentas do repositório. O motor abre uma janela no Linux, com um exemplo: uma paisagem com dia e noite.
Duas cenas de prova em 3D, um vale e a sala de uma casa, por onde se anda a qualquer hora do dia.
O programa não congela mais ao abrir quando não há gerente de janelas.
Um comando diz se uma mudança mexeu na foto ou no tempo dos exemplos: `ferramentas/comparar.py`.
Painel de ajustes nas cenas de prova: **F1** abre, e dá para mexer na luz, na névoa, nas nuvens e no vento e ver o tempo de cada etapa.
`mapa.json`: cada módulo do código numa linha, para um agente achar o lugar certo lendo pouco.
O jogo pergunta pela ação, e não pela tecla: ela responde igual a teclado, mouse, controle e dedo, e uma gravação se repete em teste.
Cena em texto, a mesma para 2D e 3D: cada peça num trecho, cada campo numa linha. `build/nucleo/cena` confere e arruma.
Mudança de quem você não conhece se valida isolada, sem rede, sem senha e sem ver as suas pastas: `ferramentas/isolado.py`.
A cena muda por comandos com nome, limites e desfazer: `build/nucleo/cena --fazer` já os usa num arquivo.
Sem placa de vídeo, o motor desenha com uma imitada pelo processador: devagar, mas dá para tirar foto e rodar os testes.
Cada etapa da validação diz quanto demorou, e `validar.py tempos` mostra o que mais gasta nesta máquina.
Com o quadro lento, nenhuma tecla se perde e o olhar com o mouse não para mais na borda da tela.
Peça pronta: uma cena entra dentro de outra, mudar a original muda todas, e cada cópia guarda só o que tem de diferente.
Modelos: o motor abre `.glb`, `.gltf` e cenas 3D, e desenha milhares de cópias com versões mais leves de longe. Veja com `build/modelos/modelos`.
Resumo para IA: `build/nucleo/resumo .` escreve ao lado de cada modelo e cena quantos são, que tamanho têm e o que está perto de quê.
Física em 3D, com o Jolt: caixas, terreno, malhas, raios e consultas, por uma interface nossa.
A cena vira colisão sozinha: o que se vê é o que para quem anda. `build/fisica/colisao` mostra o que cada cena tem.
Achar caminho em 3D: bichos e pessoas desviam de parede, sobem rampa e degrau, e o caminho se refaz quando uma parede entra ou sai.
Imagens 2D: pedaços de uma folha, em camadas com paralaxe, vistos por uma câmera que não borra nem treme. Veja com `build/imagens/imagens`.
Validar não trava mais a máquina: um quarto das threads, prioridade baixa, e uma prova por vez na placa de vídeo.
Validar demora menos: só roda de novo o que mudou. `validar.py rodar --completa` faz tudo do zero.
Janela do editor, em `build/atelie/atelie`: painéis que se arrastam, se encaixam e viram abas, e voltam para o lugar ao reabrir. Vista, Peças, Propriedades, Mapa e Fichas já funcionam; Arquivos também; Conversa ainda está vazio.
Animação: o personagem com ossos toca e mistura os movimentos do modelo, e assenta os pés no chão inclinado. Veja com `build/modelos/modelos --boneco`.
Script em Lua: cria e muda peças pelos mesmos comandos, atende eventos, e o erro dele diz a linha sem derrubar a cena. Veja `docs/scripts.md`.
Arquivo de pintura abre sem o programa que o gravou: `.kra`, `.ora`, `.psd` e `.png`. `build/motor/atelie_painting` diz o tamanho ou grava o PNG.
Contrato de ferramenta: um arquivo diz o nome, o script e cada medida, com limite e padrão. `build/nucleo/ferramenta` confere, e recusa medida sem limite.
Salvar a partida: vários espaços e um automático; a gravação anterior fica guardada, e arquivo estragado ou cortado é percebido sem derrubar o jogo.
O que está tapado não é desenhado: a placa de vídeo escolhe as cópias a cada quadro, sem piscar. **T** em `build/modelos/modelos` compara.
Um agente de IA usa os comandos do editor por MCP: `build/mcp/mcp` abre uma cena e entrega criar, mover, desfazer e os outros. Veja `docs/mcp.md`.
Blender ao lado, sem janela: roda o script de uma ferramenta, devolve o que ele imprimiu ou o erro com a linha, volta se cair e fecha junto. Veja `docs/programa-ao-lado.md`.
Montar a cena no editor: a vista mostra a cena em 3D, e a peça escolhida se move e gira por alças ou por número, para na grade e gruda nos pontos de encaixe.
Dois módulos grudados não deixam fresta: giro de 90 em 90 graus sai exato, e as faces ficam no mesmo plano, bit a bit.
Animação em quadros: a folha de quadros vira animações com nome, tempo por quadro e aviso no quadro marcado, e dura o mesmo com qualquer número de quadros por segundo.
Mapa de azulejos: pintar, preencher e apagar por comandos, com a borda que se acerta sozinha, num arquivo em que mudar um azulejo muda uma linha. Veja com `build/azulejos/azulejos`.
Formatos firmes: cena, contrato, partida, material, mapa de azulejos, folha de quadros e ferramentas do MCP têm versão, e a mudança que quebra sem conversor é reprovada. Veja `docs/formatos.md`.
Modelo de fora e material: `trazer` põe um glTF conferido na pasta do projeto, e `revestir` dá a ele um material escrito em texto. Veja `docs/materiais.md`.
Criar, duplicar e apagar peças na janela do editor: o painel Peças lista a cena em árvore, um clique no chão põe a peça nova, **Ctrl+D** duplica e **Delete** apaga.
Desfazer sem perda: cada gesto da janela é um passo, e cem passos desfeitos devolvem o arquivo igual, byte a byte. O teto é de dez mil passos.
No editor, o arrasto solto onde não pode diz por quê, o campo de número vazio mantém o valor, e **Ctrl+S** e **Ctrl+Z** valem com o campo aberto.
Conferência de peça: furo, face virada, UV, normal, grade e mesma seed, com o índice e o lugar de cada defeito. `build/nucleo/peca` confere um `.glb`. Veja `docs/conferencia-de-peca.md`.
Peça direto na memória: a malha que o script faz no Blender chega à cena sem arquivo, com `entregar(objeto)`. Doze mil triângulos, em 13 ms. Veja `docs/peca-na-memoria.md`.
Pelo MCP o agente também vê o que fez: `resumo`, `medidas` e `foto` da cena aberta, e toda resposta tem teto de tamanho.
Fichas do jogo: heróis, itens, habilidades e inimigos em tabela, editados na janela, em texto ou por MCP; campo errado é recusado com o motivo. Veja `docs/fichas.md`.
Arte e som de começo, em `arte/`: azulejos com borda, personagens, peças, baralho, dominó, ícones, 28 sons e duas músicas, livres para qualquer jogo. Arte sem autor, origem e licença é recusada.
A mesma partida se repete com a mesma semente, e a máquina que joga pensa ao lado, por número de contas, sem segurar a tela: `sortear`, `relogio` e `pensar` nos scripts. Veja `docs/sorteio-e-conta-longa.md`.
Textura viva: salvar a imagem no Krita, no GIMP ou no PhotoCraft atualiza a cena em até um segundo, sem piscar. O material aceita `.kra`, `.ora` e `.psd`. Veja `docs/textura-viva.md`.
Personagem 2D por partes: as camadas de um `.ora` viram partes que se trocam e mudam de cor, e `build/nucleo/personagem` monta a folha nas quatro direções, sem parte solta. Veja `docs/personagem-por-partes.md`.
Pelo MCP, apagar mais de 10 peças e fichas num pedido, sair da pasta do projeto e rodar código livre pedem o sim de quem abre o servidor: `--liberar`.
Três níveis de qualidade, que se trocam com o jogo aberto. Cada um tem teto de quadros, e a cena pode ser menor que a tela sem borrar os botões.
As cenas de prova não congelam mais quando a janela muda de tamanho.
Jogar no lugar: **F5** na janela do editor roda uma cópia da cena, com scripts e física, e **F5** de novo volta à de antes, idêntica. Começa de outra cena, lugar ou partida.
Exportar com um comando, no Linux: um `.tar.gz` que abre sem o Ateliê, com os créditos e as licenças do que vai nele. Veja `docs/exportar.md`.
A tela cheia pede ao gerente de janelas do jeito que a regra manda: antes, alguns podiam não ver o pedido.
Som: toca, repete sem emenda, põe no lugar e troca de música aos poucos, com volume para música, ambiente, vinheta e efeito. Veja `docs/som.md`.
Projeto novo em 2D: `python3 ferramentas/novo.py "Meu jogo" --2d` cria um jogo que já roda, e `build/jogador/jogador PASTA` o abre, com cena, mapa, quadros e scripts. O script dele já tem som, sorteio que se repete com `--semente`, partida guardada e as fichas do projeto. Veja `docs/projeto.md`.
Script em vários arquivos: `incluir("regras/mesa.lua")` roda outro arquivo do projeto, e o erro diz o arquivo e a linha certos. `ler_texto("fases/1.txt")` dá o texto de um arquivo.
A partida inteira se guarda com uma chamada do script: `guardar(jogo)` e `recuperar()`, com listas dentro de listas e a mesma cópia de segurança.
Testar o jogo sem tela: `build/nucleo/testar PASTA` roda os testes das regras e repete as partidas gravadas; com `--longos`, só os demorados. As demos se testam assim. O projeto novo já traz um. Veja `docs/testar-o-jogo.md`.
Física em 2D, com o Box2D: caixas, rampas, plataformas de um lado só, sensores e raios; o mapa de azulejos vira chão, e há um personagem que anda, pula e empurra. Veja `docs/fisica-2d.md`.
Física na cena: com `corpo.tipo`, a peça de um projeto 2D cai, bate, é levada ou vira um personagem que anda e pula, sem C++; o script manda nela, sabe quem encostou e lê cada dedo e o mouse em pontos da cena. O projeto novo já usa. Veja `docs/fisica-na-cena.md`.
Telas do jogo: menu, opções e placar em texto ou pelo script, para dedo, mouse, teclado e controle, sem nada sob o recorte da câmera. Veja com `build/telas/telas`.
Tabuleiro e cartas nas telas do jogo: grade de casas iguais, figura que se aciona, mão de cartas, e peça que muda de casa pelo script. Veja `docs/telas.md`.
No jogador, as telas do projeto abrem pelo script, atendem antes do jogo e ficam nítidas em qualquer nível.
Opções prontas em todo jogo: imagem, som, teclas e idioma, aplicados na hora e guardados, com `abrir_opcoes()`. Os textos ficam num arquivo por idioma, e `build/nucleo/idiomas` diz o que falta traduzir. Veja `docs/opcoes-e-idiomas.md`.
Movimentos e efeitos em 2D: a peça desliza, a carta vira, a tela escurece, treme e muda de tom, chove, sobe poeira e o golpe passa por cima, tudo numa linha do script; cada um se desliga sem mudar o jogo. Veja com `build/efeitos/efeitos`. Todo projeto 2D já os tem, e `python3 exemplos/efeitos/criar.py PASTA` cria um jogo pequeno com eles. Cada um tem uma chave na tela de Opções, com **Menos movimento**.
Um jogo inteiro para copiar, só com arquivos de texto: menu, pausa, opções, física, som, guardar e continuar, em dois idiomas. Veja `exemplos/moedas/LEIA-ME.md`.
O jogador repete uma partida gravada, com `--repetir`, e o script fecha o jogo com `fechar_jogo()`.
Demo Empurra-caixas: vinte fases nossas em texto, com a solução mais curta provada, numa grade que guarda o seu recorde de cada uma; joga-se por setas, controle, botão ou toque no chão, e se desfaz até o começo. Veja `demos/empurra-caixas/README.md`.
Regras da demo Pong: a bola que não atravessa a raquete, dedo e tecla dos dois lados, máquina em três níveis e a gravação que dá o mesmo jogo. Veja `demos/pong/README.md`.
Pintar o mapa na janela: `build/atelie/atelie fase.mapa.toml` abre o painel Mapa, com pincel, borracha, balde, camadas e grade, e cada traço é um passo do desfazer. Veja `docs/montar-2d.md`.
O Dominó se joga: em dupla ou cada um por si, com a máquina nos outros lugares, em três níveis. Abra com `build/jogador/jogador demos/domino`.
Mapa que o jogo entende: lado fechado, dano, balcão, escada, regiões com encontros, fundo, mapa que dá a volta, passagens e árvore de mapas, pintados na janela e perguntados pelo script do jogo. Na árvore, `*` é mapa por gravar. Veja `docs/mapa-para-o-jogo.md`.
De um mapa a outro numa linha do script: `atravessar("heroi")` segue a passagem do mapa, e `ir(mapa, lugar, olha)` vai de qualquer lugar, com a tela que escurece e clareia. O evento sem código faz o mesmo com `ir mapa="mapas/vila.mapa.toml" lugar=[12, 7]`. Quem sai com a tela coberta chega com ela coberta, e clareia quando quiser. `onde()` guarda na partida o mapa e o lugar, e `encontrar(regiao)` sorteia quem aparece. Veja com `python3 exemplos/mapas/criar.py PASTA`.
Na física da cena, o azulejo fechado dos quatro lados segura, mesmo fora de terreno, e o que fecha em cima e deixa algum lado aberto é plataforma. Camada de fundo, com paralaxe, não segura mais ninguém. O mapa que dá a volta segura em todas as voltas.
Eventos sem código: baú, porta trancada, missão com escolha e loja em comandos em português, sem script, com páginas, valores que cada peça dá ao seu, chaves, variáveis, grupo e bolsa guardados na partida, conversa com nome e rosto, teste em texto e conferência com arquivo e linha. `python3 exemplos/vila/criar.py PASTA` cria uma vila assim. Quem anda por evento respeita o lado fechado e fala por cima do balcão, e a região do mapa começa a batalha dela. Veja `docs/eventos.md`.
Tela de provas: com o jogo aberto da pasta, **F9** o para, acha chave, variável e evento pelo nome, liga, muda o número ou começa o evento. No pacote exportado ela não existe. Veja `docs/eventos.md`.
Os testes das regras veem as fichas do projeto: `build/nucleo/testar` lê a pasta `fichas/`, e diz a linha se há defeito nelas.
Barro e Brasa, o minimetroidvania das demos, do menu ao fim: quinze salas em três áreas, três habilidades, mapa, um chefe e pontos de salvar. Veja `demos/barro-e-brasa/README.md`.
Um percurso gravado se repete em qualquer projeto sem placa de vídeo, com `atelie_walk_test`, e diz como acabou.
Demo do truco, do menu ao fim: paulista e mineiro, em dupla, com balão de fala, mão de onze e uma tela para passar o aparelho. Baralho nosso, pintado por script. Veja `demos/truco/README.md`.
Molde das demos: `python3 ferramentas/novo.py "Nome" --demo mesa` ou `--demo acao` cria um jogo inteiro, com menu, continuar, opções, pausa, fim, salvar, dois idiomas, testes e documentos, e `python3 ferramentas/conferir.py demo PASTA` o joga do menu ao fim e recusa o que falta, com o motivo. Veja `docs/demos.md`.
Jogo da velha, a primeira demo que se joga inteira: três níveis, duas pessoas, placar e desfazer, por dedo, mouse, teclado e controle. Veja com `build/jogador/jogador demos/jogo-da-velha`.
Barro e Brasa passa na mesma conferência das outras demos: **Esc** e **Start** pausam em qualquer momento, também na luta, na troca de sala e quando a brasa se apaga; numa janela em pé veem-se 240 pontos da sala; e quem venceu continua explorando.
**Esc** e o **Start** do controle agora pausam, com `pausa()` no script, e só fecham o jogo que não a tem. Numa tela, **Start** também volta.
Mudar `comeca` de uma tela aberta leva o foco na hora. A câmera 2D aceita `camera.largura`, para a janela em pé, e `camera.livre`, para arte alisada.
Demo 2048: desliza-se com o dedo, o mouse, as setas ou o controle, com recorde que fica e desfazer que devolve também o sorteio. Veja `demos/2048/README.md`.
Damas, do menu ao fim: três níveis ou duas pessoas, tocando ou arrastando a peça, a captura obrigatória e a lei da maioria explicadas quando se tenta outro lance, e a tomada em série passo a passo. Veja com `build/jogador/jogador demos/damas`.
Xadrez, do menu ao fim: três níveis ou duas pessoas, lista dos lances, promoção com escolha, cada fim com o motivo, e a partida guardada e aberta em FEN e PGN. Veja com `build/jogador/jogador demos/xadrez`.
O percurso de uma demo também arrasta o dedo, com `arrasta X Y X Y`.
Demo do pôquer, do menu ao fim: Texas hold'em de dois a seis, com potes divididos, aumento fácil de escolher e a mão dita em palavras. As fichas não valem nada. Veja `demos/poquer/README.md`.
Num projeto 2D, o jogo cria ações com as teclas dele, no `projeto.toml`: `acoes.sobe_esquerda = ["K_W"]`. Assim duas pessoas dividem o teclado.
O Pong se joga: contra a máquina, com dedo, mouse, teclado ou controle, ou dois no mesmo teclado, até 3, 7 ou 11 pontos. Abra com `build/jogador/jogador demos/pong`.
Demo do RPG pequeno, do menu ao fim: vila, serra, mina, conversa com escolha, loja, equipamento, batalha por turno e chefe, feitos de fichas, mapas e eventos. Só a batalha tem script. Veja `demos/rpg-pequeno/README.md`.
O evento sem código fecha o jogo com `fechar`, e a função `texto` lê os idiomas também nos testes sem janela.
O evento sem código sabe se há partida guardada, com `se partida=true`, e o script sabe o tamanho da janela, com `janela()`, e ouve `virou(largura, altura)` quando ele muda, também com uma tela que prende. Depois de uma derrota, `continuar outra_sorte=true` não repete a mesma luta.
Pacotes que se instalam: `ferramentas/exportar.py PASTA --tipo deb` ou `rpm` põe o jogo no menu, e `ferramentas/empacotar.py` faz o do próprio Ateliê. O programa instalado não grava na pasta do sistema: registros e memória das sombras vão para a da pessoa. Veja `docs/exportar.md`.
Depurador dos scripts: `jogador PASTA --depurar PORTA` para na linha que você marcar, mostra e muda as variáveis, e fala com o VS Code. Veja `docs/scripts.md`.
O jogo se estende sem mudar o motor: pastas em `extensoes/`, em Lua ou em C++, que dão funções aos scripts. `ferramentas/extensao.py` cria, compila e aceita uma.
Eventos e conversas se montam na janela do editor, no painel **Eventos**, sem escrever o arquivo: comandos em português, escolhas prontas, a fala vista como no jogo, chaves, defeitos com clique e testes. Um agente faz o mesmo pelas ferramentas `eventos_*` do servidor MCP. `build/atelie/atelie meu-jogo` abre a pasta do jogo. Veja `docs/eventos.md`.
A vista do editor mostra a cena 2D como o jogo a desenha, e nela se escolhe, arrasta, gira, duplica, cria e apaga cada peça. Veja `docs/montar-2d.md`.
No editor, F5 abre o jogo 2D noutra janela, com o que ainda não foi gravado; o painel Registro mostra o que ele diz, e o painel Testes roda os testes do projeto: [docs/jogar.md](docs/jogar.md).
Painel **Arquivos** no editor: abre tudo do projeto com um clique, cria, muda o nome e manda para a lixeira do sistema; abrir projeto e guardar como usam a janela do sistema. Trocar de cena ou fechar sem gravar agora pergunta. Veja `docs/paineis.md`.
No editor, o painel Depurar para os scripts do jogo 2D numa linha ou no erro, mostra a pilha e as variáveis e muda um valor: [docs/scripts.md](docs/scripts.md#depurar).
No editor, o painel Exportar faz o pacote para Linux do projeto aberto, mostra o que falta e abre a pasta: [docs/exportar.md](docs/exportar.md).
No editor, a vista 2D mostra na hora a imagem, a folha ou o mapa que outro programa mudou, e a queixa de um defeito sai quando ele é consertado. Num botão, o texto que passa um pouco da largura encolhe em vez de ser cortado.
