# Ateliê

Editor aberto para criar jogos em 2D e 3D, para Linux desktop e Android, junto com o Blender, os programas de pintura e agentes de IA.

[Roteiro](ROTEIRO.md) · [Como cooperar](CONTRIBUTING.md) · [Código de conduta](CODE_OF_CONDUCT.md) ·
[Créditos](CREDITOS.md)

> **Situação:** versão 0.5.0, só para Linux. O editor já faz um jogo 2D inteiro, do projeto novo ao pacote, e há onze demos prontas. O 3D ainda é de prova,
> e o Android vem depois. Veja o [que há nela](CHANGELOG.md).

![A mesma cena do exemplo ao amanhecer, ao meio-dia, ao anoitecer e à noite](docs/imagens/ola.jpg)

## Ver funcionando

No Linux, com placa de vídeo que tenha Vulkan 1.1, git, Python 3, CMake 3.25, Ninja e g++:

```
cmake -S . -B build -G Ninja && cmake --build build && build/ola/ola
```

Abre a paisagem da foto. **A** e **D** andam, **W** e **S** mudam a hora, **Espaço** solta uma lanterna, **F11** enche a tela e
**Esc** sai. O programa inteiro é [um arquivo](exemplos/ola/main.cpp), e [motor/LEIA-ME.md](motor/LEIA-ME.md) mostra como começar o seu.

![O vale de manhã e à noite; a sala da casa à tarde e à noite](docs/imagens/cenas.jpg)

As [cenas de prova](exemplos/cenas/LEIA-ME.md) são maiores: um vale e a sala de uma casa, em 3D, com luz de qualquer hora do dia. Para andar por elas,
`build/cenas/cenas`; **F1** abre o painel que mexe na luz e mostra os tempos. Toda a arte é feita por código; nada foi baixado.

![Duas mil cópias de colunas em ruínas; e as mesmas, com cada versão de longe de uma cor](docs/imagens/colunas.jpg)

`build/modelos/modelos` desenha duas mil cópias em 0,44 ms, trocando a malha de cada uma por outra mais leve conforme a distância. Ele também abre um
`.glb` seu. [Como funciona](docs/modelos.md).

![Uma cena 2D em pixel art, com serras, pinheiros e vaga-lumes em camadas; e a mesma com dez mil imagens](docs/imagens/imagens-2d.jpg)

`build/imagens/imagens` é a base de um jogo 2D: pixel art recortada de uma folha, em camadas com paralaxe, e uma câmera que não borra nem treme. Dez mil
imagens saem em poucos desenhos. [Como funciona](docs/imagens-2d.md). O herói anda por uma [animação em quadros](docs/animacao-em-quadros.md), que dura o
mesmo com qualquer número de quadros por segundo. E `build/nucleo/personagem` monta o [personagem por partes](docs/personagem-por-partes.md): as camadas de um
arquivo de pintura viram roupas e cabelos que se trocam e mudam de cor, e sai a folha nas quatro direções.

![Uma ilha feita de azulejos, com grama, caminho e casa; e um mapa de mil por mil visto de longe](docs/imagens/mapa-de-azulejos.jpg)

`build/azulejos/azulejos` é um mapa de azulejos: pinta-se a grama, o caminho e o muro, e a borda se acerta sozinha. O mapa é um arquivo de texto em que
mudar um azulejo muda uma linha. [Como funciona](docs/mapa-de-azulejos.md).

![O projeto novo em 2D: o personagem no começo do mapa e no fim dele, com serras ao longe](docs/imagens/projeto.jpg)

`python3 ferramentas/novo.py "Meu jogo" --2d` cria um jogo 2D que já roda, com texto e Lua, sem C++: `build/jogador/jogador meu-jogo` o abre.
[Como funciona](docs/projeto.md).

`build/telas/telas` mostra as telas de um jogo: menu, opções com abas, placar, pausa, tabuleiro e cartas, escritas em texto e ligadas por um script em
Lua. Atendem igual a dedo, mouse, teclado e controle, e se ajeitam em janela de qualquer tamanho. [Como funciona](docs/telas.md).

`build/jogador/jogador exemplos/idiomas` mostra um jogo em dois idiomas, com a tela de Opções que todo jogo ganha: imagem, som, teclas e idioma.
[Como funciona](docs/opcoes-e-idiomas.md).

`python3 exemplos/moedas/criar.py ~/moedas` cria um jogo inteiro, pequeno, para copiar: menu, pausa, opções, física, som, partida guardada e dois idiomas, só com
arquivos de texto. [O que há nele](exemplos/moedas/LEIA-ME.md). [Outro](exemplos/mapas/LEIA-ME.md) mostra três mapas ligados.

`python3 exemplos/vila/criar.py ~/vila` cria uma vila com baú, porta trancada, missão e loja, em dois idiomas e sem nenhum script: cada um é um arquivo curto de
comandos em português. `build/jogador/jogador ~/vila` a abre. [Como funciona](docs/eventos.md).

`build/efeitos/efeitos` mostra os movimentos e efeitos 2D que um script chama numa linha: a peça desliza, a carta vira, a tela escurece e treme, chove e sobe
poeira. Cada um se desliga sem mudar o jogo. [Como funciona](docs/movimentos-e-efeitos.md).

`build/jogador/jogador demos/jogo-da-velha` é a primeira das [onze demos](docs/demos.md) que se joga inteira: contra a máquina ou outra pessoa, por dedo, mouse,
teclado ou controle. `python3 ferramentas/novo.py "Meu jogo" --demo mesa` cria outra, que já roda.

`python3 ferramentas/exportar.py PASTA --tipo deb` faz do jogo um pacote que se instala, no Debian e no Ubuntu; há também `rpm` e `tar`. O próprio Ateliê
vira pacote com `ferramentas/empacotar.py`. [Como funciona](docs/exportar.md).

## A ideia

Quem faz um jogo sozinho ou em grupo pequeno vive pulando entre programas que não se conhecem. O Ateliê junta tudo em volta de uma cena:

- **Blender ao lado.** Um script em Python usa tudo o que o Blender sabe fazer, e a peça aparece na cena na hora, com controles de medida.
- **Pintura onde você gosta.** Krita, GIMP ou PhotoCraft: salvou a textura, a cena atualiza.
- **Agentes de verdade.** Claude, Codex, DeepSeek e outros trabalham na mesma cena que você. Tudo o que fazem dá para desfazer.
- **Motor próprio e leve,** sobre o The Forge. O editor é só para Linux; os jogos vão sair para Linux desktop e Android.
- **Onze jogos para estudar,** todos prontos, como [damas](demos/damas/README.md) e [xadrez](demos/xadrez/README.md). Do jogo da velha a um RPG pequeno, com o passo a passo em português. São a [prova do marco 0.5](docs/demos.md). A [coleção de mesa](docs/demos.md) junta quatro deles num jogo só.

## Como é por dentro

O Ateliê é MIT. Programas de licença GPL, como o Blender, rodam em processo separado. O desenho está em
[docs/arquitetura.md](docs/arquitetura.md), o que serve de alvo em [docs/plataformas.md](docs/plataformas.md) e os motivos em
[docs/decisoes.md](docs/decisoes.md).

## Mexer no repositório

Com Docker, `docker compose run --rm atelie ferramentas/gate` funciona sem preparar a máquina: veja [docs/docker.md](docs/docker.md).
Sem Docker, basta git e Python 3.11.4 ou mais novo.

```
ferramentas/gate                                          # confere tudo
python3 ferramentas/copia.py criar 1.5 meu-nome           # cópia de trabalho para uma tarefa
python3 ferramentas/validar.py rodar                      # valida o commit e dá o hash
```

Pessoas começam por [CONTRIBUTING.md](CONTRIBUTING.md). Agentes de IA começam por [AGENTS.md](AGENTS.md).

## No que acreditamos

Na essência pacífica, plural e cooperativa da humanidade. Não apoiamos guerras, massacres, genocídios, racismo, xenofobia nem
discriminação de gênero. O [código de conduta](CODE_OF_CONDUCT.md) diz como isso vira prática.
