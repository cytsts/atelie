# Mudanças

O que mudou em cada versão, para quem usa. A mais nova em cima.

## 0.5.0

A primeira versão. Faz-se um jogo 2D inteiro na janela, da primeira peça ao pacote, só para Linux. A parte 3D já roda, mas ainda é de prova.

Os comandos abaixo são os da árvore compilada. Com o pacote instalado, `atelie` abre o editor, `atelie-novo` faz as vezes de `python3 ferramentas/novo.py` e
`atelie-jogar`, as de `build/jogador/jogador`. As pastas `demos/` e `docs/` ficam só no repositório.

**O editor** (`build/atelie/atelie`, ou `atelie`)

- **Novo projeto**, no painel Arquivos, cria o jogo e o abre: do nome ao pacote, sem sair da janela.

- Vista da cena 2D como o jogo a desenha: escolher, arrastar, girar, duplicar, criar e apagar peças, com até dez mil passos de desfazer. Veja `docs/montar-2d.md`.
- Mapa de azulejos com pincel, balde, borracha, camadas e borda que se acerta sozinha.
- Eventos sem código: baú, porta, missão, loja e conversa montados com comandos em português, com páginas, chaves e variáveis. Veja `docs/eventos.md`.
- Fichas de heróis, itens, habilidades e inimigos em tabela. Veja `docs/fichas.md`.
- Arquivos do projeto: abrir, criar, mudar o nome e mandar para a lixeira. Fechar sem gravar pergunta antes.
- **F5** abre o jogo com o que ainda não foi gravado; Registro mostra o que ele diz, e Testes roda os testes do projeto. Veja `docs/jogar.md`.
- Depurar para o script numa linha ou no erro, mostra a pilha e muda variáveis; o VS Code também se liga a ele. Veja `docs/scripts.md`.
- Exportar faz o pacote para Linux e mostra o que falta. Veja `docs/exportar.md`.
- Salvar a imagem no Krita, no GIMP ou no PhotoCraft atualiza a cena em até um segundo. Veja `docs/textura-viva.md`.

**O jogo em 2D**

- `python3 ferramentas/novo.py "Meu jogo" --2d`, ou `atelie-novo "Meu jogo" --2d`, cria um projeto que já roda; `--demo mesa` ou `--demo acao` cria um com menu, pausa, opções e dois idiomas.
- Scripts em Lua, e extensões do projeto em Lua ou em C++, sem mudar o motor.
- Física com o Box2D: a peça cai, empurra, anda e pula sem C++. Veja `docs/fisica-2d.md`.
- Câmera com camadas de fundo, animação em quadros, personagem montado por partes, movimentos e efeitos.
- Telas em texto para dedo, mouse, teclado e controle; opções de imagem, som, teclas e idioma prontas. Veja `docs/telas.md` e `docs/opcoes-e-idiomas.md`.
- Som e música com volume por tipo e troca aos poucos. Veja `docs/som.md`.
- Partida guardada em vários espaços, com cópia de segurança que se recupera sozinha.
- Testes das regras e partidas gravadas repetidas sem tela. Num jogo com eventos, **F9** no jogador da árvore abre a tela de provas, que muda chaves e variáveis. Veja `docs/testar-o-jogo.md`.
- Arte e som de começo em `arte/`, livres para qualquer jogo.

**Onze demos** em `demos/`: jogo da velha, pong, 2048, Empurra-caixas, damas, xadrez, dominó, truco, pôquer, o minimetroidvania Barro e Brasa e um RPG pequeno. Abra com `build/jogador/jogador demos/xadrez`.

**O motor em 3D, de prova**

- Cenas com dia e noite, modelos `.glb` com cópias aos milhares, animação de ossos, física com o Jolt e caminho que desvia de parede.
- Três níveis de qualidade, que se trocam com o jogo aberto. Sem placa de vídeo, o processador a imita, devagar: precisa do pacote `mesa-vulkan-drivers`.

**Para agentes de IA e ferramentas**

- Servidor MCP que abre a cena, mede, fotografa, cria, move, desfaz e monta eventos, com limites e permissão para o que é perigoso. Veja `docs/mcp.md`.
- O Blender roda ao lado, sem janela, e entrega a peça direto na memória. Por enquanto é biblioteca e exemplo: ainda não está no editor. Veja `docs/peca-na-memoria.md`.

**Pacotes**

- O Ateliê sai em `.deb` e `.rpm`, e os jogos também em `.tar.gz`, com os créditos e as licenças do que levam.
- `python3 ferramentas/apk.py PASTA` faz o APK de um jogo 2D, para testar no seu aparelho. Só rodou em emulador. Veja `docs/exportar.md`.
- No Android, o jogo sai, volta, gira, dobra e espera com a tela bloqueada sem perder a partida. Fora da tela, ele fica mudo e não gasta processador. O voltar do sistema volta uma tela.
- O dominó e a coleção de mesa se jogam só com toque, em pé e deitado. Os menus cabem na tela baixa, e a mesa do dominó tem menos texto.

**Ainda não tem:** Android pronto para publicar, e o 3D montado do começo ao fim na janela.
