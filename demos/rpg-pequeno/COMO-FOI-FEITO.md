# Como foi feito o RPG pequeno

O passo a passo, na ordem em que se fez, com o Ateliê compilado. A luta veio antes, e foi provada sem tela. Depois veio o caminho inteiro, simples, e só então o enfeite.

Os textos e as fichas são muitos para caber aqui: copie-os da pasta. O que este guia conta é o que cada passo junta, e como se vê que ele ficou certo.

**Antes do primeiro passo,** leia no [README](README.md) as partes "As regras", "As fichas" e "A batalha em Lua": este guia não as repete. Depois crie a pasta, com:

- `projeto.toml`: `formato = 1`, `nome`, `cena = "cenas/inicio.cena.toml"`, `pontos_por_metro = 64`, `janela = [1280, 720]` e `idioma.base = "pt-BR"`;
- `som/`: dezesseis sons copiados de `arte/sons/`, e duas músicas, de `arte/musicas/`. Quais são, e quando cada um toca, está no passo 7;
- `comum/pincel.py`: copiado de `ferramentas/moldes/demo/comum/`, e não se muda. É a única coisa do molde das demos que entra: o menu é um evento, e não a tela do molde;
- `idiomas/`: começa vazio. Nenhuma chave do molde vem junto, e chave que ninguém usa se apaga.

## 1. As fichas e as regras da luta

Em `fichas/`, cada tipo tem um `.tipo.toml`, que diz os campos, e um `.fichas.toml`. Em `batalha/`, `cards.lua` as lê, `rules.lua` faz a conta da luta, `foes.lua` escolhe pelo
inimigo e `party.lua` cuida do grupo. Nenhum deles sabe que existe uma tela.

Por isso não há aqui um motor de mentira: as regras se testam sozinhas, com `testar`, e a tela da luta quem confere é o robô do passo 11, com o motor de verdade.

O que cada ficha tem, com os limites e o que vale quando falta:

| Ficha | Campos |
|---|---|
| `ajuste` | `ataque` (ficha), `nivel_maximo` (1 a 99; sem dizer, 20), `herois_ate` (1 a 8; sem dizer, 4), `inimigos_ate` (1 a 8; sem dizer, 5), `item_ate` (1 a 999; sem dizer, 99), `rodadas_ate` (1 a 999; sem dizer, 100), `defesa_metade` (1 a 999; sem dizer, 30), `dano_minimo` (0 a 99; sem dizer, 1), `variacao` (0 a 90; sem dizer, 10), `critico` (0 a 100; sem dizer, 5), `critico_forca` (1 a 5; sem dizer, 1,5), `forte` (1 a 5; sem dizer, 1,5), `fraco` (0 a 1; sem dizer, 0,7), `guarda` (0 a 1; sem dizer, 0,5), `guarda_folego` (0 a 99; sem dizer, 2), `acerto_agilidade` (0 a 10; sem dizer, 1), `acerto_minimo` (0 a 100; sem dizer, 25), `acerto_maximo` (1 a 100; sem dizer, 100), `fuga` (0 a 100; sem dizer, 50), `fuga_cresce` (0 a 100; sem dizer, 20) |
| `elemento` | `nome`, `forte` (fichas), `fraco` (fichas) |
| `estado` | `nome`, `pega`, `turnos_de` (1 a 20; sem dizer, 3), `turnos_ate` (1 a 20; sem dizer, 3), `vida` (-100 a 100), `perde_vez` (sim ou não), `acorda` (sim ou não), `ataque` (0 a 5; sem dizer, 1), `defesa` (0 a 5; sem dizer, 1), `espirito` (0 a 5; sem dizer, 1), `agilidade` (0 a 5; sem dizer, 1), `acerto` (-100 a 100), `passa` |
| `golpe` | `nome`, `sobre`, `tipo` (dano, cura, efeito; sem dizer, dano), `alvo` (um inimigo, todos os inimigos, um aliado, todos os aliados, quem usa; sem dizer, um inimigo), `custo` (0 a 999), `nivel` (1 a 99; sem dizer, 1), `usa` (ataque, espirito; sem dizer, ataque), `forca` (0 a 10; sem dizer, 1), `soma` (0 a 9999), `acerto` (1 a 100; sem dizer, 95), `elemento` (ficha), `estado` (ficha), `chance` (0 a 100; sem dizer, 100), `tira` (fichas), `folego` (0 a 999), `levanta` (sim ou não) |
| `item` | `nome`, `sobre`, `preco` (0 a 99999; sem dizer, 10), `golpe` (ficha) |
| `equipamento` | `nome`, `sobre`, `preco` (0 a 99999; sem dizer, 50), `lugar` (arma, roupa, amuleto; sem dizer, arma), `nivel` (1 a 99; sem dizer, 1), `classes` (fichas), `vida` (0 a 999), `folego` (0 a 999), `ataque` (0 a 999), `defesa` (0 a 999), `espirito` (0 a 999), `agilidade` (0 a 999), `elemento` (ficha), `protege` (fichas), `resiste` (fichas) |
| `classe` | `nome`, `vida` (1 a 9999; sem dizer, 30), `vida_cresce` (0 a 999; sem dizer, 6), `folego` (0 a 9999; sem dizer, 8), `folego_cresce` (0 a 999; sem dizer, 2), `ataque` (1 a 9999; sem dizer, 8), `ataque_cresce` (0 a 999; sem dizer, 2), `defesa` (1 a 9999; sem dizer, 6), `defesa_cresce` (0 a 999; sem dizer, 1,5), `espirito` (1 a 9999; sem dizer, 6), `espirito_cresce` (0 a 999; sem dizer, 1,5), `agilidade` (1 a 9999; sem dizer, 8), `agilidade_cresce` (0 a 999; sem dizer, 1), `xp` (1 a 99999; sem dizer, 50), `xp_cresce` (0 a 99999; sem dizer, 50), `golpes` (fichas) |
| `heroi` | `nome`, `sobre`, `classe` (ficha), `arma` (ficha), `roupa` (ficha), `amuleto` (ficha) |
| `decisao` | `golpe` (ficha), `quando` (sempre, vida ate, aliado ferido, alvo sem estado, de tantas em tantas rodadas, sozinho; sem dizer, sempre), `valor` (0 a 100), `mira` (qualquer, menos vida, mais vida; sem dizer, qualquer), `peso` (1 a 100; sem dizer, 10) |
| `fase` | `nome`, `aviso`, `vida_ate` (1 a 99; sem dizer, 50), `decisoes` (fichas), `ataque` (0 a 5; sem dizer, 1), `defesa` (0 a 5; sem dizer, 1), `espirito` (0 a 5; sem dizer, 1), `agilidade` (0 a 5; sem dizer, 1), `elemento` (ficha), `depois` (ficha), `desenho` |
| `inimigo` | `nome`, `sobre`, `vida` (1 a 99999; sem dizer, 30), `folego` (0 a 9999), `ataque` (0 a 999; sem dizer, 8), `defesa` (0 a 999; sem dizer, 6), `espirito` (0 a 999; sem dizer, 6), `agilidade` (0 a 999; sem dizer, 8), `elemento` (ficha), `resiste` (fichas), `decisoes` (fichas), `fase` (ficha), `xp` (0 a 99999; sem dizer, 5), `dinheiro` (0 a 99999; sem dizer, 3), `deixa` (ficha), `chance` (0 a 100; sem dizer, 20), `desenho`, `folha` (sem dizer, arte/inimigos.quadros.toml), `tamanho` (40 a 400; sem dizer, 140) |
| `grupo` | `nome`, `inimigos` (fichas), `nivel` (1 a 99; sem dizer, 1), `foge` (sim ou não; sem dizer, sim), `fundo` |

```
build/nucleo/testar demos/rpg-pequeno              # as contas e as lutas inteiras
build/nucleo/testar demos/rpg-pequeno --longos     # quem vence, e com que folga
```

## 2. O estado do jogo

Em `eventos/estado.toml`: as chaves que a história liga, com o que cada uma quer dizer, o dinheiro do começo, quem começa no grupo e os três scripts que o motor chama:
`regras` cria um herói, `batalha` mostra a luta, e as fichas de `item` e `equipamento` viram a bolsa.

As chaves: `acabou`, a história acabou; `acordou`, Dalva acordou, e o jogo começou; `amalia-benzeu`, Amália deu o sal e o café; `amalia-pediu`, Amália pediu que se suba ao farol; `chama-guardada`, a chama da lanterna ficou guardada para a Celeste; `chama-na-janela`, a chama do Anselmo está na janela do pouso; `chave-da-grade`, o grupo tem a chave da grade; `farol-aceso`, o Apaga-luz foi vencido, e o farol acendeu; `grade-aberta`, a grade das escoras está aberta; `grupo-completo`, os três estão juntos, e o portão da serra abre; `lanterna-achada`, a lanterna do Anselmo foi achada; `lanterna-entregue`, Celeste recebeu a lanterna; `lanterna-pedida`, Celeste pediu a lanterna do pai; `nara-veio`, Nara entrou no grupo; `oleo-usado`, o óleo da lanterna foi derramado no farol; `tiao-veio`, Tião entrou no grupo; `viu-a-manha`, o grupo voltou à vila; `viu-a-mina`, o grupo entrou na mina; `viu-a-vila`, Dalva viu o farol piscar; `viu-o-apaga-luz`, o grupo já viu o Apaga-luz; `zeca-contou`, Zeca já explicou o que faz na serra; `zeca-subiu`, Zeca foi atrás deles, pela serra. Cada peça também tem as suas, que começam com `eu.`: `eu.vencido`, `eu.aberto`, `eu.aceso`.

Escreva as chaves antes dos eventos. Chave que nenhum evento usa, e evento que pede uma que não existe, a conferência acusa.

## 3. A arte

```
cp arte/azulejos/terrenos.png demos/rpg-pequeno/arte/     # o chão de onde se parte, da arte de começo do Ateliê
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

Escreva nesta ordem, jogando a cada um: as passagens, e já se anda por tudo; o começo, até a serra; a luta e a derrota; os descansos; baús, grade e lojas; a missão, a escolha e o chefe;
por último, o que mudou e o fim.

Os quatro gatilhos: **agir**, que é o padrão e vale também para o toque; **encostar**; **sozinho**, uma vez ao chegar; e **paralelo**, sempre. Das páginas vale a última que serve. Os que se
chamam não têm peça: outro evento os chama.

| Evento | Gatilho | Páginas, e o que fazem |
|---|---|---|
| `inicio` | sozinho | o menu. Com `se partida=true`, oferece continuar, e o jogo novo pergunta antes |
| `comecar` | chamado | `recomecar`, as três falas da história, e a casa da Dalva em `[3, 4]` |
| `acorda` | sozinho | sem `acordou`: duas falas, a ajuda de andar, e guarda |
| `cama` | agir | uma fala, e `descansar` |
| `chegada` | sozinho | sem `viu-a-vila`: a luz pisca, com `tom` azul por um segundo |
| `amalia` | agir | pede que se suba ao farol, e dá 2 caldos e 30 moedas; diz quem falta; com os três, dá sal grosso e café; deseja sorte; com `farol-aceso`, conta o que mudou, liga `acabou`, guarda e leva ao fim |
| `tiao` | agir | só vem com `amalia-pediu`. A escolha muda a resposta, e não a história |
| `nara` | agir | como ele. O segundo que entra liga `grupo-completo` |
| `zeca` | agir | na vila: conta do portão; some quando sobe a serra; volta no fim |
| `portao` | encostar | sem `grupo-completo`, barra; depois, `passa = true` |
| `placa` | agir | diz `valor.texto`. O poço também é uma |
| `passagem` | encostar | escurece em 0,15 s, vai a `valor.mapa`, em `valor.lugar`, e clareia em 0,2 |
| `parede` | | só barra |
| `musica` | paralelo | toca `valor.musica`. A mesma música segue de uma cena a outra |
| `chegada-na-serra` | sozinho | sem `zeca-subiu`: duas falas, a ajuda do menu, e guarda |
| `chegada-na-mina` | sozinho | sem `viu-a-mina`: duas falas |
| `zeca-na-serra` | agir | conta o que faz ali; depois, só vende |
| `zeca-no-farol` | agir | a última loja, na sala do chefe; some depois dele |
| `zeca-vende` | chamado | a loja do Zeca |
| `bento` | agir | a loja da vila |
| `inimigo` | encostar | luta com `valor.grupo`. Vencido, liga `eu.vencido` e some |
| `encontro` | chamado pelo motor | luta com o grupo sorteado na região. Com `farol-aceso`, não há mais |
| `derrota` | chamado | uma fala, e `continuar outra_sorte=true`: volta ao que se guardou, e a luta não se repete igual |
| `fogueira` | agir | uma fala, e `descansar` |
| `lampiao` | agir | o mesmo. A primeira vez o acende, com `eu.aceso` |
| `pouso` | chamado | cobra 10 moedas; com `lanterna-entregue`, é de graça |
| `descansar` | chamado | todo descanso: escurece, `cura`, clareia, guarda, e só então diz que guardou |
| `bau` | agir | dá `valor.item`, tantos quantos em `valor.quantos`, e mostra o baú aberto |
| `bau-de-moedas`, `bau-da-chave` | agir | dá `valor.moedas`; liga `chave-da-grade` |
| `grade` | agir | com a chave, abre: liga `grade-aberta`, some e deixa passar |
| `celeste` | agir | pede a lanterna do pai; quem diz não também pode achá-la. Trazida, dá a figa, e diz outra coisa se o óleo foi gasto |
| `lanterna` | agir | no chão das escoras; liga `lanterna-achada` |
| `apaga-luz` | encostar | com a lanterna e sem a ter entregue, a escolha: derramar o óleo cura e dá 3 lampiões; guardar a chama muda a vila. Depois, o chefe. Vencido, liga `farol-aceso`, cura e guarda |
| `farol-acende` | sozinho | com `farol-aceso` e sem `viu-a-manha`: a cena da luz, e a vila em `[16, 10]` |
| `farol` | | só o desenho: apagado, ou aceso |
| `lanterna-na-janela` | agir | no pouso, só com `chama-na-janela` |
| `manha` | sozinho | a vila depois: duas falas, e guarda |
| `fim` | sozinho | as últimas falas, e o menu |

O que não se adivinha:

- **Uma decisão só muda o jogo:** a do óleo. Ela fica em `oleo-usado` ou `chama-guardada`, e Celeste, Amália, a janela e o fim a leem.
- **`encontro_a_cada = 50`** passos, em `estado.toml`, com três regiões na serra. Com 70, o grupo chegava no nível 3 às escoras, que pedem 4. Na mina só se luta com quem se vê.
- **Descanso** fica a uma ou duas lutas do seguinte: quatro fogueiras na serra, e um lampião em cada sala.
- **O escuro é do evento:** escurecer, `ir`, clarear. Quem sai com a tela toda coberta chega com ela coberta.
- **Guardar** vem por último, porque ao abrir o evento não continua.

```
build/nucleo/eventos demos/rpg-pequeno              # nome errado, chave sem uso, peça que não existe
build/nucleo/idiomas demos/rpg-pequeno              # texto que falta num idioma
```

A chave de um texto é o assunto, um ponto e o nome: `amalia.pede`, `bau.vazio`. Os maiores assuntos: `luta` (os avisos, com o nome do aviso: `luta.hit`, e as listas), `grupo` (o menu e os nomes dos
grupos de inimigos), `golpe`, `inimigo`, `estado`, `equipamento` e `item` (os nomes e o que são). `{1}` e `{2}` são o que o script encaixa.

A história também se testa sem janela, em `testes/historia.eventos.toml`: fale com quem for, e confira as chaves, a bolsa e as falas.

### Onde fica cada coisa

O mapa de cada cena tem azulejos de 64. Os lugares são `[coluna, linha]`, contados do zero, e vão em pontos na cena: o meio do azulejo e o pé da peça.

| Cena | O que há, além das portas |
|---|---|
| `vila`, 34 por 26 | Amália `[17, 13]`, Nara `[25, 19]`, Zeca `[14, 4]`, portão `[16, 2]`, poço `[15, 13]`, baú `[29, 5]`; portas da Dalva `[5, 6]`, do Tião `[25, 6]`, do pouso `[5, 19]`, da venda `[22, 21]` |
| `serra`, 256 por 256 | entra-se em `[20, 251]`, e a mina é em `[226, 33]`; fogueiras `[97, 193]`, `[112, 138]`, `[192, 134]`, `[228, 43]`; Zeca `[222, 40]`; inimigos `[22, 229]`, `[74, 166]`, `[170, 150]`, `[206, 76]`; cinco baús, no fim das trilhas |
| `mina-galeria` | três chaminés, lampião `[18, 17]`, a chave em `[4, 14]` |
| `mina-escoras` | duas escoras, um fogão, a lanterna em `[28, 11]`, a grade em `[17, 2]`, lampião `[12, 18]` |
| `mina-fogao` | dois fogões, dois turnos da noite, a foice em `[28, 14]`, lampião `[11, 19]` |
| `mina-farol` | lampião `[10, 16]`, Zeca `[17, 15]`, o chefe em `[14, 8]`, o farol atrás dele |

O inimigo à vista tem `evento.tamanho` da largura do corredor: não se passa por ele sem lutar.

## 7. A luta na tela

O que se vê está em `telas/`, e quem o move é `batalha/tela.lua`. Quem escreve outro precisa do que vem aqui.

### O que o motor chama, e o que se devolve

`batalha "ratos"` num evento cria uma peça com o script que `estado.toml` diz em `batalha`, e chama:

| Função do script | Quando |
|---|---|
| `comeco(eu)` | a peça nasceu; `eu` é o nome dela |
| `batalha(nome, semente)` | a luta começa: o grupo de inimigos, e um inteiro sorteado pelo jogo |
| `passo(segundos)` | a cada passo, **menos enquanto uma tela que prende está aberta** |
| `virou(largura, altura)` | a janela mudou de tamanho, **também com uma tela que prende** |
| `acionou(o_que, valor, tela)` | um botão, ou a linha `valor` de uma lista, contada do um |
| `pausa()` | **Esc** ou **Start**, só quando nenhuma tela prende. O botão **Pausa** das telas que prendem chega por `acionou("pausar")`, e faz o mesmo |

No fim, `fim_da_batalha("vitoria", grupo)`, `"derrota"` ou `"fuga"`: o grupo de dentro da luta vira o do jogo, a peça some, e o evento segue por `vitoria`, `derrota` ou `fuga`.

Por causa do `passo` que não vem, o que um botão pede se faz ali mesmo, em `acionou`, e nunca se deixa marcado para o passo seguinte. E nada desliza: o que tem de estar
no lugar quando a tela abre se põe direto, com `mudar`.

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
| `rules.affinity(all, fight, elemento, i)` | `"strong"`, `"weak"` ou nada |
| `rules.targets(fight, i, golpe)` | em quem pode ser, e se pega todos sem escolher |
| `rules.living(fight, "heroes")`, ou `"foes"` | os que estão de pé |
| `rules.decisions(all, fight, i)` | as decisões que valem agora: as da fase, ou as da ficha |
| `rules.draw(semente, n)` | de 1 a `n`, e a semente seguinte |
| `rules.flaw(all, fight)`, `party.flaw(all, grupo)` | o defeito do que veio do disco, ou nada |
| `party.new(all, nomes, nível)` | um grupo novo: `{heroes, bag}` |
| `party.rest(all, grupo)` | nada: todos inteiros |
| `party.gain(all, herói, xp, conta)` | nada: `conta("level")` e `conta("learned", golpe)` dizem o que houve |
| `rules.useful(all, item)`, `rules.whole(all, item)` | se o item serve fora da luta; se pega o grupo todo |
| `rules.use(all, grupo, item, i)` | fora da luta: outro grupo, com um item a menos, e os avisos; ou `nil` e o motivo |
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
| `fight.group` | o grupo de inimigos. `fundo`, na ficha dele, diz o cenário; vazio, é o da mina ou o do campo |

O inimigo escolhe em `foes.lua`, sem a tela saber: junta as regras da ficha que servem agora, sorteia uma pelo peso e, dela, em quem. Ele só olha o que está à vista.

### Uma luta, do começo ao fim

1. `batalha` começa a luta e escurece em 0,3 s. Só no escuro, em `entrou_na_luta`, o palco aparece.
2. **Mostrar.** A tela `luta`, que não prende. Cada aviso da fila vira frase, desenho e som, e espera o tempo dele. Espaço, **A**, **E** ou um toque zera a espera.
3. Fila vazia: `choose` abre a escolha; `auto` chama `rules.advance`, e a fila enche de novo; no resto, o resultado.
4. **Escolher.** A tela `escolha`, que prende. É uma lista só, e cada linha guarda o que faz. `path` diz em que lista se está: vazio é a principal.
5. **Resultado.** O que se ganhou, guardado como aviso e escrito só ao mostrar: assim ele muda de idioma.
6. Escurece em 0,25 s, tira o palco, devolve a câmera e chama `fim_da_batalha`.

**A fila de avisos** é a resposta inteira de um pedido, e só se pede outra com ela vazia: não cresce nem enche. Não há fila de teclas. Quem aperta durante um golpe só o apressa, e esse
aperto não escolhe nada na lista que abre depois. Tecla segurada vale um aperto em `apertou`, e não corre a luta; na lista, a seta segurada repete, porque a tela do motor faz isso.

**O que o resultado mostra:** na vitória, o título e uma linha para cada ganho (experiência, nível, golpe aprendido, dinheiro, item). Na derrota, e também quando passam as 100 rodadas, o título e
"A luta está perdida.". Na fuga não há resultado: a luta fecha depois do aviso.

A barra de vida mostra a vida dos avisos já mostrados, e não a da luta, que já está no fim da fila. Por isso cada corpo tem a sua cópia, em `bodies[i].hp`.

| Aviso | Espera, em segundos | | Aviso | Espera |
|---|---|---|---|---|
| `turn` | 0,05 | | `defend`, `miss`, `energy` | 0,5 |
| `round` | 0,1 | | `skill`, `item`, `hit`, `heal`, `fallen` | 0,6 |
| `attack` | 0,35 | | os outros | 0,7 |
| | | | `phase` | 1,6 |

Quem ataca avança 46 pontos em 0,12 s e volta em 0,25; quem faz um golpe, 24; quem desvia recua 26. O número do dano sobe 34 pontos em meio segundo e some em 0,9.
O herói da vez fica 22 pontos à frente, já posto ali quando a escolha abre, e volta em 0,12 s. Parado, ele respira: 0,6 s em cada quadro.

### O palco

Fica na mesma cena, em `{-30000, -30000}`, longe do mapa. A câmera passa a seguir a peça do palco, e antes se guardam `segue`, `limite`, `altura`, `largura` e `desvio`,
para devolver. O `limite` se tira: com ele a câmera não sai do mapa.

| | Janela deitada | Em pé |
|---|---|---|
| `camera.altura`, `camera.largura` | 580, 620 | 620, 500 |
| `camera.desvio`, para baixo | 92 | 105 |
| pés dos heróis | -95,62; -180,94; -262,122 | -40,200; -115,236; -185,268 |
| um inimigo | 150,120 | 120,70 |
| dois | 110,70; 225,112 | 75,32; 180,84 |
| três | 85,62; 175,92; 262,122 | 30,26; 115,52; 195,96 |
| quatro | 75,58; 145,80; 215,102; 275,126 | 10,24; 75,44; 140,68; 205,100 |
| cinco a oito, um atrás e um na frente | x de 60 a 440, y 36 e 112 | x de -30 a 200, y -40 e 42 |

Os pés se contam do meio do palco, com o y para baixo. Ao nascer, quem diz a forma é `janela()`; depois, `virou`, que vem até com a escolha, a pausa ou o resultado abertos.

Uma função só, `place(i)`, diz onde fica cada parte de quem luta. Ela roda ao nascer, quando a escolha abre e em `virou`, e antes cancela o que ainda deslizava. Com os pés em `x, y` e a barra de largura `l`:

| Parte | Canto de cima, à esquerda |
|---|---|
| a vida, de 8 de altura | `x - l/2`, `y + 10` |
| o fundo escuro, que passa 3 de cada lado | `x - l/2 - 3`, `y + 7` |
| o contorno claro, que passa 4,5 | `x - l/2 - 4,5`, `y + 5,5` |
| a letra, de 18 por 24 | pelo meio dela: `x - l/2 - 16`, `y + 13` |

Em `virou` os números que subiam se apagam, e a câmera toma a altura, a largura e o desvio da outra forma.

| `imagem.ordem` | O que é |
|---|---|
| -1 e 0 | o chão e o alto sem fim; o fundo de 640 por 480, e dois espelhados ao lado |
| 100 + y | quem luta: quem está mais embaixo fica na frente |
| 399 a 402 | o contorno claro da barra, o fundo escuro, a vida, a letra do inimigo |
| 500 | os números |

O desenho: `arte/lutam.png` tem uma fileira por herói (Dalva, Tião, Nara) e seis poses de 176 por 192: parado, respira, ataca, chama, apanha, caído. O inimigo tem dois
quadros de 192. O nome, a folha e o tamanho na tela estão na ficha dele, em `desenho`, `folha` e `tamanho`: 140 pontos, o toco 168, o mineiro 176 e o chefe 264. Sem desenho, aparece uma
sombra, e a luta segue. De cinco em diante, encolhem: vezes `1,27 - 0,084 × quantos`. A fase muda o desenho, se a ficha dela diz outro. A vida é verde-clara, laranja até a metade e vermelha até um quarto: o contorno e o fundo a separam da grama. A barra do herói tem 74 pontos, a do inimigo, até 84, e a de
quem passa de 250, 200.

O golpe se toca com `golpe{}`, de `arte/golpes.quadros.toml`: cinco quadros de 0,07 s, um efeito por elemento.

### As telas da luta

| Tela | Prende | **Esc**, **Start** e **B** |
|---|---|---|
| `luta` | não | abre `pausa`, por `pausa()` |
| `escolha` | sim | na lista principal, `pausar`; nas outras, `voltar` uma lista |
| `resultado` | sim | `pausar`. Nunca segue adiante |
| `pausa` | sim | `seguir` |

O campo `volta` da tela diz que botão essas teclas apertam, e o script o troca com `mudar_na_tela("tela", "volta", "voltar", "escolha")`. Esc nunca decide nada. Ao fechar a
pausa, os textos da tela de trás se escrevem de novo, porque o idioma pode ter mudado nas opções.

O que o script escreve, ou ouve, em cada uma. Estes nomes têm de estar no arquivo da tela:

| Tela | O script escreve | O script ouve |
|---|---|---|
| `luta` | `aviso`, `ordem`, `heroi1`, `heroi2`, `heroi3` | |
| `escolha` | `pergunta`, `ordem`, `heroi1` a `heroi3`, `sobre`, `lista` (`itens`, `escolhido`), `voltar` e `pausar` (um visível por vez), `tela` (`volta`) | `lista`, `voltar`, `pausar` |
| `resultado` | `titulo`, `ganhos` | `seguir`, `pausar` |
| `pausa` | | `seguir`, `opcoes`, `sair` |

As caixas são do arquivo: `topo` em cima e `baixo` embaixo, e na escolha, dentro dela, `gente` à esquerda e `acoes` à direita.

### Os sons

| Som | Na luta | No menu do grupo e nos eventos |
|---|---|---|
| `aviso` | a luta começa; alguém pega um estado | o farol pisca, na chegada à vila |
| `escolher` | o pedido foi aceito | vestir ou tirar; baú |
| `erro` | o que não dá agora; fuga que falhou | o que não serve; a grade sem chave |
| `carta` | usar item; voltar uma lista | abrir o menu |
| `golpe`, `poder` | ataque; golpe com fôlego, e fôlego que volta | `poder`: usar item, descansar, achar a lanterna, o óleo |
| `pancada`, `machuca`, `explosao` | o inimigo apanha; o herói apanha, ou o veneno; em cheio, e a fase do chefe | |
| `pedra`, `passo-1` | defender; escapar, e fugir | |
| `vitoria` | venceu; baixinho, na cura | alguém entra no grupo; a figa; o farol acende |
| `derrota` | perdeu; baixinho, quem cai | |
| `salvar` | | guardar; fogueira |
| `moeda`, `porta` | | dinheiro; a grade que abre |
| `passeio`, `aventura` | | a música do menu, da vila, das casas e da serra; a da mina |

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

A tela `grupo` tem as abas `partes`, com `grupo`, `bolsa`, `vestir` e `partida`. O script escreve em `heroi1` a `heroi3`, `dinheiro`, `itens`, `sobre_item`, `roupas`, `sobre_roupa`, `recado` e `voltar`, e ouve
`partes`, `itens`, `roupas`, `guardar`, `opcoes`, `sair`, `voltar` e `fechar`. Da tela `andar`, que fica à vista, ouve o botão `grupo`.

O grupo: `heroes[i] = {card, level, xp, hp, energy, gear = {arma, roupa, amuleto}}`, `bag = {caldo = 3}` e `money`.

A conta do item é a da luta, em `rules.use`: a bolsa usa o que cura, levanta ou dá fôlego, e o resto diz que é da luta. O que pega todos não pergunta em quem. O que não mudaria nada não se gasta. Cada linha da lista guarda a função que ela faz, e `voltar` refaz a lista de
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

Aonde ele vai, e com que, está em `testes/caminho.txt`. `--em-pe` joga numa janela de 480 por 800, e `--semente 8`, com outra sorte. A do percurso gravado é 7, a mesma que
`conferir.py demo` dá ao jogo: percurso gravado com outra não serve.

O robô também aperta a pausa em cada tela da luta, abre as opções, volta, e confere que nada andou; sai de uma luta pelo menu; e fecha o jogo logo depois do chefe.
Com dois e com oito inimigos, vira a janela na escolha, na pausa, no resultado e no meio de um golpe, e exige cada um onde estaria se a luta tivesse começado naquela forma.

Mudou um mapa, um inimigo ou uma ficha? O percurso gravado deixa de servir, e o robô faz outro.

## 12. Os documentos

Por último, `fichas.toml`, com a origem e a licença de cada arquivo, o `README.md` e este guia. O README diz as regras, as teclas, as fichas e os números medidos; este, a ordem e o que não se adivinha. Mudou um inimigo?
Os números do README se medem de novo, com `--longos`.
