# Como foi feito o RPG pequeno

O passo a passo, na ordem em que se fez, com o Ateliê compilado. A luta veio antes, e foi provada sem tela. Depois veio o caminho inteiro, simples, e só então o enfeite.

Os textos e as fichas são muitos para caber aqui: copie-os da pasta. O que este guia conta é o que cada passo junta, e como se vê que ele ficou certo.

## 1. As fichas e as regras da luta

Em `fichas/`, cada tipo tem um `.tipo.toml`, que diz os campos, e um `.fichas.toml`. Em `batalha/`, `cards.lua` as lê, `rules.lua` faz a conta da luta, `foes.lua` escolhe pelo
inimigo e `party.lua` cuida do grupo. Nenhum deles sabe que existe uma tela.

```
build/nucleo/testar demos/rpg-pequeno              # as contas e as lutas inteiras
build/nucleo/testar demos/rpg-pequeno --longos     # quem vence, e com que folga
```

## 2. O estado do jogo

Em `eventos/estado.toml`: as chaves que a história liga, com o que cada uma quer dizer, o dinheiro do começo, quem começa no grupo e os três scripts que o motor chama:
`regras` cria um herói, `batalha` mostra a luta, e as fichas de `item` e `equipamento` viram a bolsa.

Escreva as chaves antes dos eventos. Chave que nenhum evento usa, e evento que pede uma que não existe, a conferência acusa.

## 3. A arte

```
python3 demos/rpg-pequeno/arte/pintar.py            # tudo; ou com nomes, só aquelas
```

`gente.py` pinta os heróis e os moradores, andando e lutando; `bichos.py`, os inimigos; e `pintar.py`, o chão, as casas, os baús e os fundos. Azulejo tem 64 pontos.

## 4. Os mapas

```
python3 demos/rpg-pequeno/mapas/desenhar.py
build/nucleo/mapa demos/rpg-pequeno/mapas/*.mapa.toml
```

A folha tem 16 azulejos por linha. As camadas, de baixo para cima: `chao`, `terra`, `agua`, `coisas`, e `barra`, que não se vê e fecha o chão debaixo das casas.
Na serra, três regiões dizem quem aparece em cada uma; perto de onde se descansa, e onde há chefe, nenhuma.

A vila, as casas e a mina são desenhos de letras dentro do programa: uma letra, um azulejo. A serra sai de uma lista de pontos, `PATH`, por onde passa a estrada, e das clareiras,
`GLADES`. O que não é caminho vira mata. Também dá para pintar tudo no editor de mapas.

## 5. As cenas

O menu é `cenas/inicio.cena.toml`, com a capa e o evento `inicio`; o fim, `cenas/fim.cena.toml`. As outras, uma por mapa, com o mesmo nome: `mapas/vila.mapa.toml` abre `cenas/vila.cena.toml`. Cada uma tem o mapa, a câmera que segue quem joga, `heroi`, e as peças. Peça que faz
alguma coisa tem `evento.nome`. Os números e nomes que mudam de uma para outra ficam em `valor.`:

```toml
[bau-1]
nome = "Baú"
evento.nome = "bau"
valor.item = "caldo"
valor.quantos = 2
```

Todos os baús usam o mesmo `eventos/bau.evento.toml`, e todos os inimigos à vista, o mesmo `inimigo.evento.toml`.

## 6. Os eventos

Nesta ordem, jogando a cada um:

1. `passagem`: as portas, de um mapa a outro. Com isso já se anda por tudo.
2. `acorda`, `amalia`, `tiao`, `nara`, `portao`: o começo, até a serra.
3. `inimigo` e `derrota`: a luta, e a volta ao último lugar guardado.
4. `fogueira`, `lampiao`, `cama`, `pouso`: descansar e guardar.
5. `bau`, `bau-da-chave`, `grade`, `zeca`, `bento`: achar, abrir e comprar.
6. `celeste`, `lanterna`, `farol`, `apaga-luz`: a missão, a escolha e o chefe.
7. `manha`, `fim`: o que mudou, e o fim.

```
build/nucleo/eventos demos/rpg-pequeno              # nome errado, chave sem uso, peça que não existe
build/nucleo/idiomas demos/rpg-pequeno              # texto que falta num idioma
```

A história também se testa sem janela, em `testes/historia.eventos.toml`: fale com quem for, e confira as chaves, a bolsa e as falas.

## 7. A luta na tela

O que se vê está em `telas/`, e quem o move é `batalha/tela.lua`. Quem escreve outro precisa do que vem aqui.

### O que o motor chama, e o que se devolve

`batalha "ratos"` num evento cria uma peça com o script que `estado.toml` diz em `batalha`, e chama:

| Função do script | Quando |
|---|---|
| `comeco(eu)` | a peça nasceu; `eu` é o nome dela |
| `batalha(nome, semente)` | a luta começa: o grupo de inimigos, e um inteiro sorteado pelo jogo |
| `passo(segundos)` | a cada passo, **menos enquanto uma tela que prende está aberta** |
| `acionou(o_que, valor, tela)` | um botão, ou a linha `valor` de uma lista, contada do um |
| `pausa()` | **Esc** ou **Start**, só quando nenhuma tela prende |

No fim, `fim_da_batalha("vitoria", grupo)`, `"derrota"` ou `"fuga"`: o grupo de dentro da luta vira o do jogo, a peça some, e o evento segue por `vitoria`, `derrota` ou `fuga`.

Por causa do `passo` que não vem, o que um botão pede se faz ali mesmo, em `acionou`, e nunca se deixa marcado para o passo seguinte.

### As funções das regras que a tela chama

| Chamada | Devolve |
|---|---|
| `cards.load(ficha, fichas)` | as fichas: `all.golpe.fagulha.custo`; `all.names.item`, os nomes em ordem. Com defeito, `nil` e a lista |
| `rules.start(all, grupo(), nome, semente)` | a luta e os primeiros avisos, ou `nil` e o motivo |
| `rules.options(all, fight)` | o que o herói da vez pode: `{kind, skill ou item, cost, many, chance, targets, all, why}` |
| `rules.act(all, fight, pedido)` | os avisos; recusado, `nil` e o motivo. O pedido: `{kind = "skill", skill = "fagulha", target = 4}` |
| `rules.advance(all, fight)` | os avisos da vez de quem não escolhe |
| `rules.actor(fight)`, `rules.fighter(fight, i)`, `rules.is_hero(fight, i)` | o número de quem age; o herói ou o inimigo `i`; de que lado ele é |
| `rules.stats(all, fight, i)` | as forças de agora: `hp`, `energy`, `attack`, `defense`, `spirit`, `agility` |
| `words.say(all, fight, aviso, texto)`, `words.name(all, fight, i, texto)` | o aviso em palavras, ou `nil`; o nome, com letra se há dois iguais |
| `words.letter(fight, i)`, `words.of(nome, texto)` | que letra leva, 1 é A; o texto de um nome de ficha, no idioma de agora |

`kind` é `attack`, `skill`, `item`, `defend` ou `flee`. `why` diz que não dá agora, e a linha aparece com o motivo. `all` pega todos, e não se pergunta em quem.

Os campos da luta que a tela lê, e nunca escreve:

| Campo | O que é |
|---|---|
| `fight.stage` | `choose`, `auto`, `won`, `lost` ou `fled` |
| `fight.party.heroes[i]` | `card`, `hp`, `energy`, `gear.arma` |
| `fight.foes[i]` | `card`, `hp` |
| `fight.order`, `fight.at` | os números de quem age na rodada, e em que lugar dela se está |
| `fight.status[i].states` | os estados de `i`: o nome é a chave |
| `fight.group` | o grupo de inimigos: o do chefe tem outro fundo |

O inimigo escolhe em `foes.lua`, sem a tela saber: junta as regras da ficha que servem agora, sorteia uma pelo peso e, dela, em quem. Ele só olha o que está à vista.

### Uma luta, do começo ao fim

1. `batalha` começa a luta e escurece em 0,3 s. Só no escuro, em `entrou_na_luta`, o palco aparece.
2. **Mostrar.** A tela `luta`, que não prende. Cada aviso da fila vira frase, desenho e som, e espera o tempo dele. Espaço, **A**, **E** ou um toque zera a espera.
3. Fila vazia: `choose` abre a escolha; `auto` chama `rules.advance`, e a fila enche de novo; no resto, o resultado.
4. **Escolher.** A tela `escolha`, que prende. É uma lista só, e cada linha guarda o que faz. `path` diz em que lista se está: vazio é a principal.
5. **Resultado.** O que se ganhou, guardado como aviso e escrito só ao mostrar: assim ele muda de idioma.
6. Escurece em 0,25 s, tira o palco, devolve a câmera e chama `fim_da_batalha`.

A barra de vida mostra a vida dos avisos já mostrados, e não a da luta, que já está no fim da fila. Por isso cada corpo tem a sua cópia, em `bodies[i].hp`.

| Aviso | Espera, em segundos | | Aviso | Espera |
|---|---|---|---|---|
| `turn` | 0,05 | | `defend`, `miss`, `energy` | 0,5 |
| `round` | 0,1 | | `skill`, `item`, `hit`, `heal`, `fallen` | 0,6 |
| `attack` | 0,35 | | os outros | 0,7 |
| | | | `phase` | 1,6 |

Quem ataca avança 46 pontos em 0,12 s e volta em 0,25; quem faz um golpe, 24; quem desvia recua 26. O número do dano sobe 34 pontos em meio segundo e some em 0,9.
O herói da vez fica 22 pontos à frente. Parado, ele respira: 0,6 s em cada quadro.

### O palco

Fica na mesma cena, em `{-30000, -30000}`, longe do mapa. A câmera passa a seguir a peça do palco, e antes se guardam `segue`, `limite`, `altura`, `largura` e `desvio`,
para devolver. O `limite` se tira: com ele a câmera não sai do mapa.

| | Janela deitada | Em pé |
|---|---|---|
| `camera.altura`, `camera.largura` | 580, 620 | 620, 440 |
| `camera.desvio`, para baixo | 92 | 105 |
| pés dos heróis | -95,62; -180,94; -262,122 | 5,186; -75,224; -155,260 |
| um inimigo | 150,96 | 80,84 |
| dois | 110,70; 225,112 | 10,50; 140,96 |
| três | 85,62; 175,92; 262,122 | -25,36; 65,66; 150,104 |
| quatro | 75,58; 145,80; 215,102; 275,126 | -45,30; 25,54; 95,80; 160,108 |

Os pés se contam do meio do palco, com o y para baixo. Quem diz a forma é `janela()`, olhada a cada passo: virar o telefone no meio da luta muda todos de lugar.

| `imagem.ordem` | O que é |
|---|---|
| -1 e 0 | o chão e o alto sem fim; o fundo de 640 por 480, e dois espelhados ao lado |
| 100 + y | quem luta: quem está mais embaixo fica na frente |
| 400, 401, 402 | o fundo da barra, a vida, a letra do inimigo |
| 500 | os números |

O desenho: `arte/lutam.png` tem uma fileira por herói (Dalva, Tião, Nara) e seis poses de 176 por 192: parado, respira, ataca, chama, apanha, caído. O inimigo tem dois
quadros de 192, e aparece com 140 pontos; o toco, com 168; o mineiro, com 176; e o chefe, com 300. A barra do herói tem 74 pontos, a do inimigo, 84, e a do chefe, 200.
Ela é verde até metade da vida, amarela até um quarto, e depois vermelha. O golpe se toca com `golpe{}`, de `arte/golpes.quadros.toml`: cinco quadros de 0,07 s, um efeito por elemento.

### As telas da luta

| Tela | Prende | **Esc**, **Start** e **B** |
|---|---|---|
| `luta` | não | abre `pausa`, por `pausa()` |
| `escolha` | sim | na lista principal, `pausar`; nas outras, `voltar` uma lista |
| `resultado` | sim | `pausar`. Nunca segue adiante |
| `pausa` | sim | `seguir` |

O campo `volta` da tela diz que botão essas teclas apertam, e o script o troca com `mudar_na_tela("tela", "volta", "voltar", "escolha")`. Esc nunca decide nada. Ao fechar a
pausa, os textos da tela de trás se escrevem de novo, porque o idioma pode ter mudado nas opções.

A luta não se guarda no meio: quem sai volta ao último lugar em que guardou, e a pausa avisa.

## 8. O menu do grupo

`batalha/menu.lua` é o script de toda cena em que se anda, e abre a tela `grupo` por **Esc** ou pelo botão no canto. São quatro abas: o grupo, a bolsa, vestir e a partida.

| Função | O que faz aqui |
|---|---|
| `grupo()`, `mudar_grupo(g)` | a cópia do grupo que o jogo guarda, e trocá-la. Mudou a cópia? Só vale depois de `mudar_grupo` |
| `em_evento()` | se há conversa ou evento: nele o menu não abre |
| `quantos(nome)`, `dar_item(nome, n)` | quanto há na bolsa do jogo; dar, ou tirar com número negativo |
| `party.stats`, `party.skills`, `party.needed` | as forças, os golpes que sabe, e quanto falta para o nível |
| `party.equip(all, hero, lugar, nome)` | veste, ou tira com `""`. Recusado, `nil` e o motivo |
| `guardar({})` | grava a partida; devolve o motivo se não deu |

O grupo: `heroes[i] = {card, level, xp, hp, energy, gear = {arma, roupa, amuleto}}`, `bag = {caldo = 3}` e `money`.

A bolsa só usa o que cura um tanto certo, dá fôlego ou levanta; o resto diz que é da luta. Cada linha da lista guarda a função que ela faz, e `voltar` refaz a lista de
antes. Abrir as opções fecha este menu: na volta, ele se abre já no idioma novo.

## 9. Guardar na hora

O que não se pode perder se guarda quando acontece, e não depois da cena. Vencido o chefe, `apaga-luz` liga `farol-aceso` e guarda. O farol acender é outro evento,
`farol-acende`, sozinho, que espera essa chave: quem fecha o jogo no meio dele vê a cena de novo, e não luta de novo.

Perder faz o contrário: `derrota` chama `continuar`, que volta ao último lugar guardado.

O menu pergunta `se partida=true`, e só oferece **Continuar** a quem tem uma partida.

## 10. O equilíbrio do caminho

`testes/longos/caminho.lua` joga trezentas vezes as lutas que estão no caminho, e diz em que nível se chega ao chefe. Mudou um inimigo de lugar? Mude a lista lá e rode de novo.

Um teste comprido chama `coroutine.yield()` de tempos em tempos, como a cada luta: o teto de um milhão de instruções recomeça ali. Os de `testes/longos/` rodam só com `--longos`.

## 11. O percurso

`testes/percurso.txt` joga do menu ao fim, e troca de mão no caminho: teclado, dedo, mouse e controle. Quem o escreve é um robô, que anda, conversa e luta sozinho:

```
build/testes/jogador/atelie_rpg_test demos/rpg-pequeno motor/fonts/NotoSans-Regular.ttf \
  demos/rpg-pequeno/testes/caminho.txt --gravar demos/rpg-pequeno/testes/percurso.txt
python3 ferramentas/conferir.py demo demos/rpg-pequeno
```

Aonde ele vai, e com que, está em `testes/caminho.txt`. `--em-pe` joga numa janela de 480 por 800, e `--semente 8`, com outra sorte.

O robô também aperta a pausa em cada tela da luta, abre as opções, volta, e confere que nada andou; sai de uma luta pelo menu; e fecha o jogo logo depois do chefe.
 Mudou um mapa, um inimigo ou uma ficha? O percurso gravado deixa de servir, e o robô faz outro.
