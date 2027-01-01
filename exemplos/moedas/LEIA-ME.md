# Três moedas

Um jogo inteiro, pequeno, só com cena, tela, script e texto: menu, jogar, pausa, opções, três moedas, som, ganhar, guardar e continuar, em português e em
inglês. Serve de ponto de partida: copie a pasta que `criar.py` faz e troque o que quiser.

```
python3 exemplos/moedas/criar.py ~/moedas          # cria o jogo, com a arte pintada por código e os sons de arte/
build/jogador/jogador ~/moedas                     # A e D andam, espaço pula, Esc pausa
python3 ferramentas/exportar.py build/jogador/jogador ~/moedas    # o pacote para outra pessoa
```

| Arquivo, em [jogo/](jogo) | O que é | Copie quando |
|---|---|---|
| [scripts/menu.lua](jogo/scripts/menu.lua), [telas/menu.tela.toml](jogo/telas/menu.tela.toml) | começar, continuar se há partida guardada, opções e sair | quase sempre: troque o nome da cena da fase e o que vem de `regras/partida.lua`: a partida nova, `ganhou` e, no texto `menu.guardada`, as moedas e o total. Troque também os sons: `musicas/passeio.wav` e `sons/clique.wav` |
| [telas/pausa.tela.toml](jogo/telas/pausa.tela.toml) | voltar ao jogo, opções e ir para o menu | sempre, com a parte do `acionou` de `fase.lua` que atende os três botões: `seguir`, `opcoes` e `menu` |
| [scripts/fase.lua](jogo/scripts/fase.lua), [telas/placar.tela.toml](jogo/telas/placar.tela.toml), [telas/vitoria.tela.toml](jogo/telas/vitoria.tela.toml) | abre a partida, conta as moedas, guarda a cada uma e cuida das telas | como exemplo: é a parte do seu jogo |
| [regras/partida.lua](jogo/regras/partida.lua), [testes/partida.lua](jogo/testes/partida.lua) | o que se guarda e quando se ganha, sem tela nem tecla, e os testes disso | como exemplo |
| [scripts/heroi.lua](jogo/scripts/heroi.lua) | o personagem da física | se o jogo tem um |
| [scripts/moeda.lua](jogo/scripts/moeda.lua) | some com poeira, e no fim avisa todos os scripts com `moeda_pega` | para tudo o que se pega |
| [idiomas/](jogo/idiomas) | os textos, um arquivo por idioma | sempre |

## Como as partes se falam

- **A partida guardada é a passagem de uma cena para a outra.** O menu grava uma nova, ou deixa a que há, e abre a fase; ela só lê o que está guardado.
- **Uma peça avisa as outras por um efeito.** `opacidade(eu, 0, 0.2, "reta", "moeda_pega")` chama `moeda_pega(peca)` em todos os scripts quando acaba, também com
  os efeitos desligados.
- **A tela que prende para tudo**: o relógio, a física e os efeitos. Nenhum script precisa saber que o jogo está pausado.
- **Esc** e o **Start** do controle chamam `pausa()` no script, e o botão do placar também. No menu, onde nenhum script tem `pausa`, eles fecham o jogo.

## O percurso

[percurso.txt](percurso.txt) é uma partida gravada, do menu ao fim, que passa pela pausa, pelas opções e pelos dois idiomas. Ela se repete igual:

```
XDG_DATA_HOME=$(mktemp -d) LC_ALL=pt_BR.UTF-8 build/jogador/jogador ~/moedas --sem-janela --tela 1280x720 --semente 7 --repetir exemplos/moedas/percurso.txt --foto fim.png
```

O teste [coins.py](../../testes/jogador/coins.py) a joga duas vezes, confere a partida guardada, as opções e a foto, e faz o mesmo com o pacote exportado, aberto de
outra pasta. Mudou o jogo de propósito? Rode-o com `--refazer`, que grava outra.

| Teste | O que confere | Precisa de |
|---|---|---|
| `coins_rules`, `coins_languages` | as regras, e que não falta tradução | nada |
| `coins` | o percurso termina igual duas vezes; o dedo também começa e pausa | nada |
| `coins_photos` | o mesmo no jogador e no pacote, com fotos | placa de vídeo, ou a imitada, e `Xvfb` |
