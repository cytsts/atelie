# Eventos sem código

Um baú que se abre, uma porta trancada, um morador que dá uma missão, uma loja. Cada um é um arquivo de texto curto, com comandos em português, e a peça
da cena diz o nome dele. Não é preciso script. Escreve-se [na janela](#na-janela), à mão ou por um
[agente](mcp.md#as-ferramentas), e o arquivo é o mesmo. Por enquanto no Linux.

![A vila do exemplo: a conversa com escolha, e a loja](imagens/eventos.jpg)

```
python3 exemplos/vila/criar.py ~/vila                # cria o exemplo deste guia
build/jogador/jogador ~/vila                         # setas ou WASD andam, E ou Enter conversa; com o dedo, arraste e toque em quem está perto
build/nucleo/eventos ~/vila                          # confere tudo, e diz o arquivo e a linha do que está errado
build/nucleo/testar ~/vila                           # roda os testes dos eventos, sem janela
```

## Quatro eventos

Um **baú**. Ele começa fechado, e a chave `eu.aberto` é só dele: dez baús usam o mesmo arquivo, cada um se abre uma vez, e dá o que a peça diz na cena.

`eventos/bau.evento.toml`

```toml
[evento]
formato = 1

[pagina.fechado]
faz = '''
ligar "eu.aberto"
som "sons/bau.wav"
dar "eu.item" quantos="eu.quantos"
fala "@bau.achou"
'''

[pagina.aberto]
chave = "eu.aberto"
imagem.pedaco = [48, 0, 48, 48]
```

Uma **porta trancada**, que pede um item e depois deixa passar:

`eventos/porta.evento.toml`

```toml
[evento]
formato = 1

[pagina.trancada]
faz = '''
se item="chave-da-adega"
  tirar "chave-da-adega"
  ligar "adega-aberta"
  som "sons/porta.wav"
  fala "@porta.abriu"
senao
  fala "@porta.trancada"
fim
'''

[pagina.aberta]
chave = "adega-aberta"
imagem.visivel = false
passa = true
```

Uma **loja**. O preço e o nome de cada coisa estão na [ficha](fichas.md) dela:

`eventos/nilo.evento.toml`

```toml
[evento]
formato = 1
quem = "@nilo.nome"
rosto = "arte/rosto-nilo.png"

[pagina.sempre]
faz = '''
fala "@nilo.oi"
loja ["caldo", "chave-da-adega"] vende=true
fala "@nilo.tchau"
'''
```

E uma **missão** com escolha, em três páginas: antes, durante e depois.

`eventos/rosa.evento.toml`

```toml
[evento]
formato = 1
quem = "@rosa.nome"
rosto = "arte/rosto-rosa.png"

[pagina.pede]
faz = '''
fala "@rosa.pede"
escolha
opcao "@rosa.aceito"
  ligar "limoes-pedidos"
  fala "@rosa.obrigada"
opcao "@rosa.agora_nao"
  fala "@rosa.pena"
fim
'''

[pagina.espera]
chave = "limoes-pedidos"
faz = '''
se item="limao" quantos=3
  tirar "limao" quantos=3
  dinheiro 30
  ligar "limoes-entregues"
  fala "@rosa.pronto"
senao
  fala "@rosa.faltam"
fim
'''

[pagina.depois]
chave = "limoes-entregues"
faz = '''
fala "@rosa.depois"
'''
```

Na cena, a peça diz que evento é o dela, e o que há de diferente nesta:

```toml
[bau-1]
evento.nome = "bau"
imagem.arquivo = "arte/bau.png"
imagem.pedaco = [0, 0, 48, 48]
lugar.em = [416, 200]
valor.item = "caldo"
valor.quantos = 2
```

**Os valores da peça.** `valor.NOME`, na cena, é qualquer nome que você escolher. No evento, `"eu.NOME"` vai no lugar de um valor, como em
`ir "eu.cena" em="eu.porta"`, e no texto se escreve `{eu.quantos}`, `{nome.eu.item}` ou `{item.eu.item}`. Assim dez moradores usam um
arquivo só, cada um com o seu nome e a sua fala:

```
[evento]
formato = 1
quem = "eu.quem"
rosto = "eu.rosto"

[pagina.sempre]
faz = '''
fala "{eu.frase}"
'''
```

Vale no campo de qualquer comando e em `quem` e `rosto` de `[evento]`. Em chave, `eu.` é outra coisa, a [chave própria](#o-estado-do-jogo). No resto o arquivo
é recusado, com a linha e o motivo: nos outros campos da página, como `imagem.arquivo`, que a própria peça já diz; num campo de opções fechadas, como
`olha`; dentro de uma lista, que pode ser inteira um valor; em `estado.toml`; e em `agir`, `responde` e `espera`, dos testes. `{eu.NOME}` é só dos textos que o jogo mostra. Um valor que
é texto pode usar outro, sem dar a volta. A conferência aponta a peça em que falta um, e o que não serve. O evento que já começou fica com os valores que leu.

Além de `evento.nome`, a peça pode ter `evento.alcance`, a quantos metros se age, que sem ele é 1, como para falar por cima de um balcão; e
`evento.tamanho`, `[largura, altura]` em pontos, que dá tamanho a uma peça sem imagem, como a entrada de uma casa.

## Na janela

```
python3 ferramentas/novo.py "Meu jogo" --2d --em ~     # um jogo novo, se você ainda não tem um
build/atelie/atelie ~/meu-jogo                         # abre a pasta do jogo; a aba Eventos fica atrás da Vista
```

![O painel Eventos: a lista, as páginas em abas com os comandos em português, os campos do comando escolhido e a fala como aparece no jogo](imagens/eventos-janela.jpg)

Um baú que dá um item, do começo ao fim:

1. **Começar**, se o jogo ainda não tem eventos: cria `eventos/estado.toml` e o tipo de ficha dos itens.
2. Em **Peças**, **+ Nova peça**. Dê o nome, o lugar e a figura.
3. **Criar um evento para ela**: ele já abre, ligado à peça.
4. **+ Comando**, **Mostrar uma fala**, e escreva. A procura já vem aberta: "fala" e **Enter** dão no mesmo. Embaixo aparece a caixa como no jogo, com as páginas em que o texto se parte.
5. **+ Comando**, **Dar um item**. Escreva o nome: se o item não existe, **+ Novo item** o cria.
6. **+ Comando**, **Ligar uma chave**, e escolha `eu.aberto`, que é só desta peça, e **Enter**: numa lista, dá para marcar mais de uma.
7. **+ Página**, com a chave `eu.aberto` na condição: é o que acontece depois de aberto.
8. **Ctrl+S** grava a cena, com o que ainda está num campo aberto dos eventos. Eles já vão para o disco a cada mudança. Jogue com `build/jogador/jogador ~/meu-jogo`.

| Aba | Para |
|---|---|
| **Eventos** | montar: a lista à esquerda, as páginas e os comandos no meio, os campos à direita. Um clique no título do evento mostra os dados dele: nome, quem fala, rosto, arquivo e onde é usado |
| **Peças** | criar uma peça, ligá-la a um evento e dar os valores dela |
| **Chaves e variáveis** | procurar, criar, trocar o nome em todo lugar que a usa, e ver onde é usada; um clique leva ao lugar |
| **Defeitos** | o que não serve, conferido enquanto se monta; um clique leva ao comando |
| **Testes** | rodar os [casos de teste](#testar-um-evento) e ler a resposta |

| Tecla | Faz |
|---|---|
| **Cima** e **Baixo** | escolhem outro comando; com **Alt**, movem o escolhido, com o que está dentro dele |
| **Enter** | abre o primeiro campo; dentro de um campo, usa o que se escreveu. **Shift+Enter** muda de linha |
| **Tab** | usa e vai ao campo seguinte |
| **Ctrl+C**, **Ctrl+X**, **Ctrl+V**, **Ctrl+D** | copiam, recortam, colam e duplicam o comando, também em outra página ou outro evento |
| **Del** | tira o comando |
| **Ctrl+A** | num campo, marca tudo: o que se escrever toma o lugar |
| **Ctrl+Z** e **Ctrl+Y** | desfazem e refazem, na mesma fila da cena e das fichas |
| **Esc** | fecha o campo sem usar, ou desiste do comando pela metade |

- **O que falta completar** fica à vista, em vermelho, e só entra no arquivo quando serve.
- **Texto em mais de um idioma:** **Guardar nos idiomas, por chave** cria a chave em todos e mostra um campo para cada. Começar com `@` escolhe um texto que já há.
- **Arquivo mudado por outro programa** entra em um segundo. O campo aberto acompanha o comando dele, mesmo noutra linha. Se o próprio comando mudou, o primeiro Enter avisa, e diz o que há nele agora; o segundo põe só o seu campo, e Esc deixa o de fora.
- **O lugar em que você escrevia sumiu**, por outro programa ou por um desfazer: o texto fica em **Guardado**, no rodapé. Abra outro campo e clique nele. Com mais de um, cada clique mostra o seguinte no campo, e só sai da lista o que o campo gravar.
- **Gravação que falha** aparece no rodapé. A mudança espera na janela, e vai na mudança seguinte, no Ctrl+S ou ao fechar. Se nem ao fechar der, o texto inteiro fica em `eventos-sem-gravar.txt`, na pasta da arrumação, com a pasta do projeto, e o editor avisa ao abrir. Se o arquivo de antes não abre, usa-se outro, com `-2` no nome.
- **Trocar um nome que a cena aberta usa** muda os eventos no disco na hora, e a cena só quando você a grava. Até lá, o rodapé e as **Propriedades** dizem **Falta gravar a cena**: clique no aviso, ou Ctrl+S.
- **Fechar com um desses nomes ainda no campo** não o troca, porque a cena não é gravada ao fechar. O que você escreveu vai para `eventos-sem-gravar.txt`. Fechar depois da troca, sem gravar a cena, também deixa lá onde ela ficou com o nome velho.
- **Com o jogo rodando pelo F5**, o painel fica parado. O **F5** de hoje joga a cena 3D com os scripts, e não roda eventos: não há chave para ver nem mudar ali.

## O arquivo

`eventos/NOME.evento.toml`, em TOML como os outros. Pode haver pastas dentro de `eventos/`: `eventos/vila/bau.evento.toml` se chama `vila/bau`.

`[evento]` tem `formato`, e pode ter `nome`, para a pessoa, e `quem` e `rosto`, que valem em toda `fala` que não diz os dela.

Cada `[pagina.NOME]` é uma página. **Vale a última que serve**, na ordem do arquivo: por isso a do começo vai primeiro, e as de depois, embaixo.

| Campo da página | O que é | Sem ele |
|---|---|---|
| `gatilho` | o que a começa | `"agir"` |
| `chave`, `variavel`, `item`, `heroi` e as outras [condições](#condições) | quando ela serve. Todas têm de valer | serve sempre |
| `passa` | `true` deixa quem joga passar por cima da peça | `false` |
| `imagem.pedaco`, `quadros.toca` ou qualquer `parte.campo` | muda a peça enquanto a página vale. Quando deixa de valer, o campo volta ao da cena | a peça fica como está |
| `faz` | os comandos, um por linha, entre `'''` | não faz nada |

| `gatilho` | Quando começa |
|---|---|
| `"agir"` | quem joga está perto, virado para ela, e aperta **agir**; ou toca nela |
| `"encostar"` | quem joga anda e encosta nela, ou pisa nela, se `passa` |
| `"encostado"` | os dois se encostam, também quando é ela que anda |
| `"sozinho"` | logo, e prende quem joga até acabar. Recomeça enquanto a página valer: no fim, ligue uma chave que a tire |
| `"paralelo"` | logo, sem prender ninguém, e recomeça sem parar |

Só um evento prende o jogo por vez. Enquanto ele corre, quem joga não anda, e o resto do mundo continua. O `"paralelo"` que muda de página no meio acaba o que
fazia, e a página nova começa. Um `repetir` sem `vezes` dá então uma volta só: acaba a que estava no meio, ou faz a primeira, se ainda não tinha entrado. Vale também para o que viajou e corre fora da cena dele. A peça que um script apaga leva o evento dela.

**Evento comum** é um arquivo que nenhuma peça usa: outro o chama com `chamar "nome"`. Ele também tem páginas, e vale a última que serve. Para um correr em
toda cena, ponha o nome dele em `em_toda_cena`, [no estado](#o-estado-do-jogo); para correr numa cena só, ponha `evento.nome` em `[cena]`. O que corre em toda
cena não fala de `eu.`, porque `eu.` é de uma peça, e ali não há uma: use uma chave ou uma variável do jogo.

### As peças de um mapa

Cada mapa grande tem as pessoas, os baús e as portas dele numa cena com o mesmo nome: `mapas/vila.mapa.toml` e `cenas/vila.cena.toml`. A cena tem a peça do
mapa, a de quem joga, a câmera e as peças com evento, e o evento diz só o mapa:

```
ir mapa="mapas/vila.mapa.toml" lugar=[12, 7] olha="cima"
```

Abre a cena dele, se ela existe, e quem joga fica com os pés nesse lugar da grade. O mapa que não tem cena entra na de agora, e as peças dela ficam: serve para
salas iguais. O evento segue do outro lado, na linha de baixo, também o `"paralelo"`; os outros paralelos da cena de antes acabam. Duas
cenas podem usar o mesmo mapa, como a vila de dia e a de noite: aí `ir` diz a `cena`. Se dois eventos pedem viagem no mesmo passo, vale a última, e os dois seguem.

O escuro é do evento: escureça antes do `ir`, e clareie depois.

```
efeito "escurecer" quanto=1 segundos=0.3 espera=true
ir mapa="mapas/vila.mapa.toml" lugar=[12, 7]
efeito "escurecer" quanto=0 segundos=0.3
```

Quem sai com a tela toda coberta chega com ela coberta, da mesma cor, e assim ela fica até alguém usar `escurecer`. O evento que prende o jogo pode esperar ou falar no escuro
quanto quiser. Se ele acaba sem clarear, ou se é `"paralelo"`, a tela espera um segundo e clareia sozinha. Isso só vale
quando muda a cena ou o mapa: depois de um `ir` só com `lugar` ou `em`, na mesma cena, ela fica coberta até alguém clarear. Meia luz, como `quanto=0.5`, não passa para a outra cena.

O evento `"sozinho"` da cena nova que narra no escuro começa com `efeito "escurecer" quanto=1 segundos=0`. A tela só espera pelo evento que pediu a viagem: sem essa linha,
ela clareia um segundo depois de ele acabar, no meio da narração.

### O que o mapa diz

As [regras do mapa](mapa-para-o-jogo.md#as-regras) valem para quem joga, no movimento que os eventos dão, e para as peças em `mover`: ninguém passa por um lado fechado, nem sai do tamanho
do mapa. `atravessa=true` ignora tudo. A rota de quem viaja acaba na chegada. Com um azulejo de balcão no meio, fala-se com quem está logo depois dele, sem `evento.alcance`. Vale o mapa que responde
ao script: o de `camera.limite` ou, sem ele, o da primeira peça.

### O encontro

A região do mapa já diz quem aparece nela, em `encontros`. Em `eventos/estado.toml` se diz que evento começa, e ele recebe o nome sorteado em `"eu.encontro"`:

```toml
encontro = "encontro"
encontro_a_cada = 20
```

`eventos/encontro.evento.toml`, um só para todas as regiões de todos os mapas:

```
[evento]
formato = 1

[pagina.sempre]
sem_chave = "repelente"
faz = '''
batalha "eu.encontro"
derrota
  ir mapa="mapas/vila.mapa.toml" lugar=[12, 7]
fim
'''
```

Conta cada lugar da grade em que quem joga entra, andando, numa região com encontros. Nome repetido na lista sai mais vezes. Parado, levado por uma rota ou no meio de
outro evento, não conta. Se nenhuma página serve, aquele encontro não acontece. A conferência diz o nome de uma região que o evento não sabe usar, como uma
batalha sem ficha. Para outro jeito de sortear, deixe `encontro` de fora e chame `comecar_evento` num script: esse não dá `"eu.encontro"`, e o
script diz quem saiu ligando uma chave antes, com `mudar_chave`.

### Os comandos

Um por linha: o nome, o valor principal e, depois, `campo=valor`. Texto vai entre aspas. O recuo é para quem lê: quem fecha é o `fim`. Linha que começa com
`#` é comentário, e fica. Onde vai um número, também serve o nome de uma variável, entre aspas: `dar "caldo" quantos="sorte"`.
Na lista, o campo entre colchetes pode faltar; e o que não tem `=` é o valor principal, que vem logo depois do nome.

**Conversa**

| Comando | O que faz | Campos |
|---|---|---|
| `fala` | Mostra uma fala, e espera a pessoa seguir. Se a linha de baixo é `escolha` ou `numero`, os dois aparecem juntos. | `texto`: o que se diz; `[quem=]`: o nome de quem fala; `[rosto=]`: a imagem de quem fala |
| `escolha` | Dá uma lista para escolher. Dentro, uma `opcao` para cada resposta, com o que ela faz embaixo. |  |
| `opcao` | Uma resposta da `escolha`. | `texto`: o que aparece |
| `numero` | Pede um número, e o guarda numa variável. | `pergunta`: o que se pergunta; `em=`: a variável que o recebe; `[de=]`: o menor; sem isto, 0; `[ate=]`: o maior; sem isto, 99 |

**O caminho do evento**

| Comando | O que faz | Campos |
|---|---|---|
| `se` | Faz o que vem embaixo só quando as condições servem. Com `senao`, faz o outro pedaço quando não servem. | as [condições](#condições) |
| `senao` | O que fazer quando não deu. Vai em `se`, `comprar` e `vender`. |  |
| `repetir` | Faz de novo o que vem embaixo. Sem número, só para com `sair` ou `parar`. | `[vezes]`: quantas |
| `sair` | Sai do `repetir`. |  |
| `parar` | Acaba o evento. Num que foi chamado, volta a quem o chamou. |  |
| `esperar` | Espera um tempo. | `segundos`: quanto |
| `chamar` | Faz outro evento inteiro, e volta. | `evento`: o nome do arquivo, sem o fim |
| `fim` | Fecha `se`, `escolha`, `repetir`, `comprar`, `vender` e `batalha`. |  |

**Chaves e variáveis**

| Comando | O que faz | Campos |
|---|---|---|
| `ligar` | Liga uma chave, ou todas as da lista. | `chave`: ela; `eu.NOME` é só desta peça |
| `desligar` | Desliga uma chave, ou todas as da lista. | `chave`: ela |
| `variavel` | Muda uma variável. Com mais de um campo, na ordem desta lista. | `nome`: ela; `[poe=]`: fica com este valor; `[sorteia=]`: [de, até]: um número inteiro, com a mesma chance para todos; `[soma=]`: mais isto; negativo tira; `[vezes=]`: multiplica por isto |
| `recomecar` | Volta ao começo as chaves, as variáveis, o grupo e a bolsa: é o jogo novo. |  |

**Bolsa e dinheiro**

| Comando | O que faz | Campos |
|---|---|---|
| `dar` | Põe um item na bolsa. O que não cabe se perde. | `item`: o nome fixo da ficha dele; `[quantos=]`: sem isto, um |
| `tirar` | Tira um item da bolsa. Se há menos, tira o que há. | `item`: o nome fixo da ficha dele; `[quantos=]`: sem isto, um |
| `comprar` | Troca dinheiro por um item, e faz o que vem embaixo. Com `senao`, faz o outro pedaço se o dinheiro não dá ou se não cabe. | `item`: o nome fixo da ficha dele; `[quantos=]`: sem isto, um; `[preco=]`: de cada um; sem isto, o da ficha |
| `vender` | Troca um item por dinheiro, e faz o que vem embaixo. Com `senao`, faz o outro pedaço se o grupo não tem o item. | `item`: o nome fixo da ficha dele; `[quantos=]`: sem isto, um; `[preco=]`: de cada um; sem isto, metade do da ficha |
| `dinheiro` | Dá dinheiro ao grupo; com número negativo, tira o que houver. | `quanto`: quanto |
| `loja` | Abre a loja, e espera a pessoa sair. | `itens`: o que ela vende: o nome das fichas; `[vende=]`: true deixa o grupo vender as coisas dele |

**O grupo**

| Comando | O que faz | Campos |
|---|---|---|
| `entra` | Põe um herói no fim do grupo. | `heroi`: o nome fixo da ficha dele; `[nivel=]`: sem isto, 1 |
| `sai` | Tira um herói do grupo. | `heroi`: o nome fixo da ficha dele |
| `cura` | Enche a vida e o fôlego do grupo inteiro, ou de um herói. | `[heroi]`: só este; `[vida=]`: só soma isto à vida; negativo machuca; `[folego=]`: só soma isto ao fôlego |

**Cena, tela e batalha**

| Comando | O que faz | Campos |
|---|---|---|
| `mover` | Faz uma peça andar por um caminho. | `peca`: a peça; "eu" é a do evento, e "quem_joga", a de quem joga; `caminho`: a lista dos passos; `[espera=]`: true: o evento só segue depois que acaba; `[velocidade=]`: metros por segundo; sem isto, 2; `[repete=]`: true volta ao começo do caminho; `[atravessa=]`: true passa por parede e por gente |
| `ir` | Muda de cena, de mapa, de lugar, ou tudo junto. O evento segue do outro lado. | `[cena]`: o arquivo; sem isto, a do mapa, ou a mesma; `[mapa=]`: o arquivo; sem isto, o da cena; `[lugar=]`: onde fica quem joga, na grade do mapa: [x, y]; `[em=]`: ou, no lugar dele, uma peça, ou [x, y] em pontos; `[olha=]`: para que lado quem joga fica virado |
| `tela` | Abre uma tela do jogo, e espera ela fechar. | `nome`: o nome do arquivo, sem o fim |
| `efeito` | Um efeito na tela inteira, ou num lugar dela. | `nome`: qual; `[quanto=]`: de 0 a 1, em escurecer e em chuva; 0 acaba com eles; `[cor=]`: [vermelho, verde, azul], de 0 a 1, em escurecer, tom e poeira; `[forca=]`: em tremer, quantos pontos; `[onde=]`: em poeira e em golpe: uma peça, ou [x, y]; `[folha=]`: em golpe, a folha de quadros; `[segundos=]`: quanto dura; `[espera=]`: true: o evento só segue depois que acaba |
| `batalha` | Começa uma batalha. Dentro, `vitoria`, `derrota` e `fuga`, cada uma com o que fazer. | `grupo`: o nome da ficha dos inimigos |
| `vitoria` | O que fazer se o grupo vence. |  |
| `derrota` | O que fazer se ele perde. |  |
| `fuga` | O que fazer se ele foge. |  |
| `guardar` | Guarda a partida. Ponha por último: ao abrir, o evento não continua. | `[espaco=]`: de 1 a 99; sem isto, o automático |
| `continuar` | Abre a partida guardada, na cena em que ela estava. Se o espaço está vazio, o evento segue. | `[espaco=]`: de 1 a 99; sem isto, o automático; `[outra_sorte=]`: true: os sorteios mudam, e o que vem não se repete igual; é para depois de uma derrota |
| `fechar` | Fecha o jogo, como o botão Sair de um menu. |  |
| `script` | Avisa os scripts da cena, pelo nome de uma função deles. | `funcao`: o nome da função; `[com=]`: uma lista de números ou de textos |

**Som**

| Comando | O que faz | Campos |
|---|---|---|
| `som` | Toca um som. | `arquivo`: a partir da pasta do projeto; `[volume=]`: 1 é como está no arquivo |
| `musica` | Troca a música; com "", ela para. | `arquivo`: a partir da pasta do projeto; `[segundos=]`: em quanto tempo; sem isto, 2 |

**Só nos testes**

| Comando | O que faz | Campos |
|---|---|---|
| `responde` | As respostas que as falas de baixo vão pedir, na ordem. | `respostas`: números ou textos |
| `agir` | Faz a página que vale agora, até o fim. | `evento`: o nome do evento; `[peca=]`: de que peça ele é, com os valores dela na cena; sem isto, uma só para cada evento |
| `espera` | Reprova se alguma coisa não está assim. | as [condições](#condições), e mais; `[fala=]`: esta fala apareceu desde o `espera` de antes; `[tocou=]`: este som tocou; `[cena=]`: foi-se para esta cena; `[tela=]`: esta tela abriu |

A lista sai do programa, com `build/nucleo/eventos --comandos`, e é a mesma que a conferência usa.

### Condições

Servem na página, em `se` e no `espera` dos testes. Várias na mesma linha têm de valer todas.

| Condição | Serve quando |
|---|---|
| `chave` | esta chave está ligada; ou todas as da lista |
| `sem_chave` | esta chave está desligada; ou todas as da lista |
| `variavel` | a variável que `ao_menos`, `ate` e `igual` olham |
| `ao_menos` | ela é isto ou mais |
| `ate` | ela é isto ou menos |
| `igual` | ela é exatamente isto |
| `item` | o grupo tem este item; ou todos os da lista |
| `quantos` | quantos dele; sem isto, um |
| `sem_item` | o grupo não tem nenhum deste item |
| `heroi` | este herói está no grupo |
| `sem_heroi` | este herói não está no grupo |
| `dinheiro` | o grupo tem isto ou mais |
| `ate_dinheiro` | o grupo tem isto ou menos |
| `partida` | true: há partida guardada no espaço automático; false: não há |

O menu do começo usa `se partida=true` para só oferecer "Continuar" a quem tem o que continuar.

### O caminho de uma peça

`mover "guarda" ["direita 3", "olha cima", "espera 0.5", "esquerda 3"]` anda três metros, vira, espera e volta. Os passos são `cima`, `baixo`, `esquerda` e
`direita`, com os metros; `olha`, com o lado; e `espera`, com os segundos. `"eu"` é a peça do evento, e `"quem_joga"`, a de quem joga.

- O evento segue sem esperar. Com `espera=true`, ele para até a peça chegar.
- `repete=true` volta ao começo do caminho, até outro `mover` da mesma peça. `velocidade` é em metros por segundo; sem ela, 2.
- Parede e gente barram: a peça espera o caminho abrir. Se há evento esperando por ela, desiste daquele passo depois de um segundo, para o jogo não prender.
  `atravessa=true` passa por tudo.
- A peça com `quadros.arquivo` toca `anda-baixo` ao andar e `para-baixo` ao parar, e assim nos quatro lados, se a folha tem esses nomes.

### O texto

O que começa com `@` é uma chave do [idioma](opcoes-e-idiomas.md#os-textos); o resto aparece como está. Nos dois, entre chaves, entra o que muda:

| No texto | Vira |
|---|---|
| `{dinheiro}` | o dinheiro do grupo |
| `{v.limoes}` | o valor da variável `limoes` |
| `{item.caldo}` | quantos o grupo tem |
| `{nome.caldo}` | o nome que está na ficha do item, ou do herói. Se ele começa com `@`, também é uma chave |
| `{heroi.1}` | o nome do primeiro do grupo |
| `{eu.quantos}` | o [valor](#quatro-eventos) que a peça dá ao evento; também em `{nome.eu.item}` e `{item.eu.item}` |

O que não é um destes é apontado pela conferência, e na tela aparece como foi escrito.

**O texto que não cabe na caixa vira mais de uma página**, e nenhuma letra se perde: parte no fim de uma frase ou numa vírgula, se isso não deixa a caixa quase
vazia. A pergunta do número também, e o número vem depois dela; a opção comprida quebra em mais de uma linha. Ele aparece letra a letra. **Enter**, **espaço**, **E**, o **A** do
controle, um clique ou um toque em qualquer lugar mostram o resto de uma vez e, depois, seguem. Na escolha e no número, as [teclas das telas](telas.md#como-se-usa).

A pessoa desliga o letra a letra nas Opções, na aba Efeitos. Para mudar a aparência, ponha `telas/conversa.tela.toml` ou `telas/loja.tela.toml` no projeto,
com os mesmos nomes da pronta: estão em [Trocar a tela](#trocar-a-tela). A tela que o comando `tela` abre fecha no botão que ela diz em `volta`, ou quando um script a fecha.

## O estado do jogo

Chaves, variáveis, grupo, bolsa e dinheiro ficam num lugar só. O jogo diz quais há em `eventos/estado.toml`, e como tudo começa:

```toml
[estado]
formato = 1
bolsa = ["caldo"]
dinheiro = 20
grupo = ["caio"]

[chaves]
adega-aberta = "A porta da adega foi destrancada"
limoes-entregues = "Dona Rosa recebeu os limões"
limoes-pedidos = "Dona Rosa pediu três limões"

[variaveis]
colhidos = "Quantos limões já se colheram"
```

Cada chave e cada variável tem um nome e uma frase que diz o que ela é. Chave começa desligada, e variável, em zero. Só as `eu.NOME` não se declaram: são da
peça naquela cena. Nome não declarado é defeito, e por isso uma letra trocada aparece antes de alguém jogar.

| Em `[estado]` | O que é | Sem ele |
|---|---|---|
| `grupo`, `dinheiro`, `bolsa` | com o que se começa. Na bolsa, o nome repetido conta mais um | vazio, e zero |
| `itens` | os tipos de [ficha](fichas.md) que são item. Os do primeiro vão para a bolsa, e os dos outros ficam guardados à parte | `["item"]` |
| `cabem` | quantos de cada item cabem | `99` |
| `herois`, `batalhas` | o tipo de ficha dos heróis, e o dos grupos de inimigos | `"heroi"` e `"grupo"` |
| `quem_joga` | a peça de quem joga, em cada cena | `"heroi"` |
| `passo` | a quantos metros por segundo ela anda, para os oito lados, sem script, parando no que o mapa fecha e em peça com evento. Zero, um `script.arquivo` ou um `corpo.tipo` na peça: quem a move é outro | `4` |
| `em_toda_cena` | os eventos que correm em qualquer cena | nenhum |
| `encontro` | o evento que começa quando quem joga anda numa [região com encontros](#o-encontro) | não há encontro |
| `encontro_a_cada` | quantos lugares da grade, em média, de um encontro a outro | `30` |
| `regras` | o script que sabe fazer um herói, como `"regras/grupo.lua"` | o herói novo tem a `vida` e o `folego` da ficha dele |
| `batalha` | o script da batalha, como `"scripts/batalha.lua"` | não há batalha |

### O contrato, para script e batalha

O grupo é uma tabela só de dados. É a que a [batalha do RPG pequeno](demos.md) recebe e devolve:

```lua
{heroes = {{card = "caio", level = 1, xp = 0, hp = 26, energy = 12, gear = {arma = "", roupa = ""}}},
 bag = {caldo = 3},
 money = 20}
```

`card` é o nome da ficha, e `hp` zero é herói caído. O evento só lê e escreve `card`, `level`, `hp` e `energy`; o resto de cada herói é do jogo, e vai e volta
sem mudar. Na `bag` não há zero: o item que acaba sai dela. O que não é do primeiro tipo de `itens`, como equipamento sem dono, não está nesta tabela: pergunte com
`quantos`.

| Função do script | O que faz |
|---|---|
| `chave(nome)`, `mudar_chave(nome, valor)` | lê e muda uma chave, com `true` ou `false` |
| `variavel(nome)`, `mudar_variavel(nome, valor)` | lê e muda uma variável |
| `grupo()`, `mudar_grupo(grupo)` | a tabela de cima, inteira. Uma que não serve é recusada, com o motivo |
| `quantos(item)`, `dar_item(item, quantos)` | quantos o grupo tem, de qualquer tipo; dá ou, com número negativo, tira |
| `comecar_evento(nome)` | começa um evento comum, que prende o jogo; devolve `false` se outro já prende. Começa pela primeira peça da cena que o tem. Se nenhuma o tem, e ele, ou um que ele chama, fala da peça dele com `eu`, o comando é recusado, com o motivo |
| `em_evento()` | diz se há um evento prendendo o jogo |
| `fim_da_batalha(como, grupo)` | acaba a batalha: `"vitoria"`, `"derrota"` ou `"fuga"`. Com `grupo`, guarda como ele ficou |

**A batalha.** `batalha "ratos"` cria uma peça com o script dito em `batalha`, e o avisa com `batalha(nome, semente)`. Ele abre as telas que quiser por cima da
cena, e termina com `fim_da_batalha`. A peça some, e o evento segue na parte que serve. O script que não tem a função `batalha`, ou que para num erro, acaba em
fuga, com aviso:

```
batalha "ratos"
vitoria
  ligar "adega-limpa"
derrota
  ir "cenas/vila.cena.toml" em="cama"
  cura
fim
```

```lua
-- scripts/batalha.lua, com as regras do RPG pequeno
function batalha(nome, semente)
  luta, avisos = rules.start(all, grupo(), nome, semente)
  abrir_tela("batalha")
end
-- e, quando acaba:  fim_da_batalha(({won = "vitoria", lost = "derrota", fled = "fuga"})[luta.stage], luta.party)
```

**O herói que entra.** `entra "nara" nivel=3` precisa da vida cheia dele, e cada jogo faz essa conta de um jeito. O arquivo de `regras` devolve duas funções:

```lua
return {
  novo = function(nome, nivel) return party.new(all, {nome}, nivel).heroes[1] end,   -- um herói inteiro
  cheio = function(heroi) return party.stats(all, heroi) end,                        -- hp e energy cheios dele, para `cura`
}
```

**Na partida.** `guardar`, do evento ou do [script](salvar.md#do-script), leva junto o estado inteiro, a cena, o mapa e o lugar de quem joga. `recuperar`, do script, traz de volta o
estado e acaba com o evento que corria, que era do jogo de antes; o comando `continuar` faz o mesmo e vai para a cena. Se o jogo não tem mais a cena ou o mapa, avisa e nada muda. Uma partida guardada antes de o jogo ter eventos os começa do começo. O evento que guardou não continua de onde estava: deixe `guardar` por último.

## Testar um evento

Sem janela e sem cena. O teste usa os mesmos comandos, para dizer como começa, e mais três: `responde`, antes, `agir` e `espera`.

`testes/vila.eventos.toml`

```toml
[teste]
formato = 1

[caso.a-missao-inteira]
faz = '''
responde [1]
agir "rosa"
espera chave="limoes-pedidos" fala="@rosa.obrigada"
dar "limao" quantos=2
agir "rosa"
espera fala="@rosa.faltam" sem_chave="limoes-entregues"
dar "limao"
agir "rosa"
espera chave="limoes-entregues" sem_item="limao" dinheiro=50
'''

[caso.recusar-nao-muda-nada]
faz = '''
responde [2]
agir "rosa"
espera sem_chave="limoes-pedidos" fala="@rosa.pena"
'''

[caso.a-porta-pede-a-chave]
faz = '''
agir "porta"
espera fala="@porta.trancada" sem_chave="adega-aberta"
responde ["chave-da-adega", "vende caldo", "sair"]
agir "nilo"
espera item="chave-da-adega" sem_item="caldo" ate_dinheiro=11
agir "porta"
espera chave="adega-aberta" sem_item="chave-da-adega" tocou="sons/porta.wav"
'''

[caso.o-bau-so-da-uma-vez]
faz = '''
agir "bau" peca="bau-1"
agir "bau" peca="bau-1"
espera item="caldo" quantos=3 sem_item="limao"
agir "bau" peca="bau-2"
espera item="limao" fala="@bau.achou"
'''
```

`build/nucleo/testar PASTA` roda estes junto dos [testes em Lua](testar-o-jogo.md). O que cai diz a linha, e o que veio:

```
testes/vila.eventos.toml
  CAIU  a-missao-inteira
        linha 12: espera: dinheiro: o grupo tem 40, e era para ter ao menos 50
```

- Cada caso começa do zero, com o que está em `estado.toml`.
- `agir` faz a página que vale agora, seja qual for o gatilho, até o fim. Esperar, andar e mudar de cena acontecem na hora.
- `responde` é a fila das respostas, na ordem: o número da opção, o número pedido, ou, na batalha, `"vitoria"`, `"derrota"` ou `"fuga"`. Na loja, o nome do
  item compra um, `"vende caldo"` vende um, e `"sair"` sai. Faltar resposta reprova, e sobrar também.
- `agir` duas vezes no mesmo evento é a mesma peça: a chave `eu.aberto` fica. Com `peca="bau-2"`, é outra, com os valores que ela tem na cena.
- Depois de `agir`, `espera sem_chave="eu.aberto"` e os outros comandos do caso falam da peça que agiu. Antes, `eu.` reprova: não é de ninguém.

## Conferir e procurar

```
$ build/nucleo/eventos meu-jogo
cenas/vila.cena.toml: linha 16, bau-1, valor.quantos: falta, e quem o usa é eventos/bau.evento.toml: linha 9, fechado
cenas/vila.cena.toml: linha 20, bau-1, valor.item: não há o item cado; há caldo, chave-da-adega, limao
cenas/vila.cena.toml: linha 24, bau-2, evento.nome: não há o evento bao; há bau, chegada, entrar, gato, limao, nilo, placa, porta e mais
eventos/rosa.evento.toml: linha 25, espera, ligar: a chave limoes-entrege não está em eventos/estado.toml
```

Ela aponta evento, comum ou de peça, valor que falta na peça, item, herói, chave, variável, cena, peça, tela, som, imagem e texto que não há; bloco sem `fim`; texto com um `{nome}` que não
existe, em cada idioma; e a página `"sozinho"` que não muda nada e prenderia o jogo.

```
$ build/nucleo/eventos meu-jogo --onde chave limoes-pedidos
eventos/estado.toml: linha 11: Dona Rosa pediu três limões
eventos/rosa.evento.toml: linha 12, pede: ligar "limoes-pedidos"
eventos/rosa.evento.toml: linha 20, espera: chave = "limoes-pedidos"
testes/vila.eventos.toml: linha 9, a-missao-inteira: espera chave="limoes-pedidos" fala="@rosa.obrigada"
testes/vila.eventos.toml: linha 22, recusar-nao-muda-nada: espera sem_chave="limoes-pedidos" fala="@rosa.pena"
```

Serve para `chave`, `variavel`, `item`, `heroi`, `evento`, `cena`, `peca`, `tela`, `som`, `texto` e `valor`, e olha também os scripts.

**Laço sem espera não prende o jogo.** Um evento faz até 1000 comandos por passo. Passou disso, ele continua no passo seguinte, com um aviso que diz onde está.

## Mudar o estado com o jogo aberto

Com `build/jogador/jogador PASTA` na janela, **F9** para o jogo e abre a tela de provas: para ver a porta aberta não é preciso jogar até a chave dela.

| Tecla | O que faz |
|---|---|
| letras e números | procura, no nome e na frase de `estado.toml`. Maiúscula, acento e a ordem das palavras não importam |
| **Tab** | passa de chaves a variáveis e a eventos |
| **Enter** | liga ou desliga a chave; escolhe a variável, e aí se escreve o número; volta ao jogo e começa o evento |
| **Esc** ou **F9** | volta ao jogo. Com um número no meio, **Esc** só desiste dele |

Também com o mouse, com o controle e com o teclado numérico. As chaves próprias das peças desta cena estão na lista, como `bau-1 · aberto`. O evento começa pela primeira peça da cena que o tem, na página que serve agora, e não
começa se outro já prende o jogo, nem se fala da peça dele, com `eu`, e ela não está nesta cena. Ao voltar, as páginas se conferem, como se um comando tivesse mudado a chave.

A tela não grava nada. Mas o que se mudou é do jogo, e vai na partida se ele a guardar depois. Com `--gravar`, o tempo dela aberta fica fora do percurso, e a mudança também: o percurso repetido
não a tem. Ela não abre sem janela, nem em projeto sem `eventos/`, nem quando a pessoa deu o F9 a uma ação do jogo. **No pacote exportado ela não existe:** o jogador só a abre com o
`provas.txt` que a compilação deixa ao lado dele, e o [exportar](exportar.md) não o leva.

## Para programas

Tudo o que se edita passa por comandos com desfazer, como no [mapa](mapa-de-azulejos.md). A janela e os [agentes](mcp.md#as-ferramentas) entram por aqui.

```
build/nucleo/eventos --fazer eventos/bau.evento.toml 'por pagina="fechado" linha=3 texto="dinheiro 5"' 'mudar pagina="fechado" campo="gatilho" valor="encostar"'
build/nucleo/eventos --arrumar eventos/bau.evento.toml       # grava como o Ateliê gravaria: recuo, ordem dos campos
```

| Comando | O que faz |
|---|---|
| `pagina nome= [posicao=] [novo=]` | cria uma página, no fim ou no lugar dito, ou muda uma de lugar ou de nome |
| `tirar_pagina nome=` | tira uma página |
| `mudar campo= [valor=] [pagina=]` | dá valor a um campo da página ou, sem `pagina`, do evento. Sem `valor`, tira |
| `por pagina= [linha=] texto=` | põe comandos antes da linha dita, contada do um, ou no fim. `\n` separa dois. O que abre um bloco ganha o `fim` |
| `trocar pagina= linha= texto=` | troca um comando por outro |
| `tirar pagina= linha=` | tira um comando. O que abre um bloco leva o bloco inteiro |
| `mover pagina= linha= para=` | muda um comando de lugar, com o bloco dele |

```cpp
#include "atelie/event.h"

for (const EventCommand& c : event_commands()) menu(c.name, c.about, c.rules);   // a lista, com os campos, os limites e para o que cada um aponta
EventEditor editor(*EventFile::load(path, flaws));
const Answer a = editor.run(R"(por pagina="fechado" texto="fala \"Oi\"")");      // ou por que não deu
editor.undo();
editor.file().save(path, flaws);
```

Com o projeto inteiro na mão, `EventDesk`, em [event_desk.h](../nucleo/include/atelie/event_desk.h), junta a estes os comandos das chaves, dos textos e dos casos, na fila
de desfazer do editor; é o que a janela e o servidor MCP usam. `say_line`, em [event_forms.h](../nucleo/include/atelie/event_forms.h), diz um comando em português.

`Tales`, em [story.h](../nucleo/include/atelie/story.h), lê a pasta inteira, e `uses` percorre tudo o que um evento aponta. `Story` os roda, e `StoryWorld` é o que há em volta: o
jogador faz um de verdade, e os testes, um que só anota. `Story::state` se lê e se muda com o jogo rodando.

## Trocar a tela

A conversa é uma [tela](telas.md) comum. Um arquivo `telas/conversa.tela.toml` no projeto toma o lugar da pronta. O módulo procura as partes pelo nome, e a que
não houver só não aparece:

| Parte | Tipo | O que o módulo põe nela |
|---|---|---|
| `quem` | texto | quem fala. Some se ninguém |
| `rosto` | imagem | o `rosto` da fala. Some se não há |
| `texto` | texto | a página, até 4 linhas na largura que a tela der |
| `opcoes` | lista | as opções da `escolha` |
| `numero` e `certo` | deslizante e botao | o pedido de `numero`, e o que o confirma |

Esta é a pronta, escrita:

```toml
[tela]
formato = 1
fundo = 0

[quadro]
tipo = "caixa"
ancora = "baixo"
largura = 1400
linha = true

[rosto]
tipo = "imagem"
altura = 200
em = "quadro"
largura = 200
visivel = false

[falas]
tipo = "caixa"
em = "quadro"
moldura = false

[quem]
tipo = "texto"
em = "falas"
tamanho = "pequeno"
visivel = false

[texto]
tipo = "texto"
em = "falas"

[opcoes]
tipo = "lista"
em = "falas"
visivel = false

[numero]
tipo = "deslizante"
em = "falas"
visivel = false

[certo]
tipo = "botao"
em = "falas"
texto = "@conversa.certo"
visivel = false
```

Na `telas/loja.tela.toml`, os nomes são `dinheiro` e `sobre`, textos; `partes`, as abas, com `comprar` e `vender`; `compra` e `venda`, as listas; e `sair`, o
botão. Tocar num item diz o que ele é, e tocar de novo compra ou vende. Quem vende recebe metade do `preco`, e o que tem preço zero não se vende.

## Quanto custa

Num computador de mesa, contas de um processador, sem placa de vídeo:

| O quê | Tempo por passo, de 16,7 ms |
|---|---|
| 100 eventos em paralelo, 6.000 chaves, 6.000 variáveis e um evento de 25 páginas, que troca de página a cada mudança | 0,12 ms; 99 em cada 100 passos em até 0,16 ms |
| O jogo inteiro, sem desenhar, com 100 peças que andam por eventos em paralelo | 0,62 ms |
| Guardar esse estado na partida, 121 KB | 3,8 ms, só quando se guarda |

Uma página só é conferida de novo quando uma chave, uma variável ou o grupo muda. No máximo 1000 comandos por evento em cada passo, e 20.000 de todos juntos.

## Testes

| Teste | O que prova |
|---|---|
| [events.cpp](../testes/nucleo/events.cpp) | o arquivo volta igual, cada defeito diz a linha, desfazer devolve tudo, cada comando faz o que diz, o laço para no teto, a partida volta, três mil edições sorteadas se abrem iguais, cano e arquivo enorme não travam, a peça dá os valores dela, e a conferência acha 28 enganos. Com `--tempo`, a primeira e a última medida da tabela |
| [event_desk.cpp](../testes/nucleo/event_desk.cpp) | os comandos do projeto, a troca de nome em todo lugar, o desfazer que devolve cada arquivo letra por letra, o disco mudado por fora, a gravação que falha, a cena que ficou com o nome velho, projetos ao acaso em que nada que se escreveu some, e a frase de cada comando. Com `--sorteio`, seiscentos projetos. Com `--tempo`, as seis mil chaves e as 25 páginas |
| [event_panel.cpp](../testes/editor/event_panel.cpp) | o painel por contas: do projeto vazio ao baú, partes, conversa em dois idiomas, chaves, defeitos, o campo aberto com o mundo mudando embaixo dele, o nome por trocar ao fechar, projetos ao acaso em que nada que se escreveu some, e nada que saia do lugar |
| [events.py](../testes/editor/events.py), do editor | o mesmo baú pela janela, com mouse e teclado, o que sobra ao fechar com um nome por trocar, e o jogador que o abre |
| [events.py](../testes/mcp/events.py), do MCP | um agente monta um baú e uma loja, erra, desfaz, testa e grava |
| [eventos.py](../testes/nucleo/eventos.py) | os arquivos e as respostas do terminal deste guia são os do exemplo, e os comandos, os do programa |
| [events.cpp](../testes/jogador/events.cpp), do jogador | a conversa pelo teclado, pelo controle e pelo dedo, a loja, rota, gatilho e partida; a batalha do [RPG pequeno](demos.md), na vitória, na derrota e na fuga, com o grupo de volta; e a vila inteira, nos dois idiomas, cujo [percurso gravado](../testes/jogador/percursos) termina igual |
| [events.py](../testes/jogador/events.py) | as fotos da conversa e da loja, com a placa imitada |
| [trial.py](../testes/jogador/trial.py) | a tela de provas na janela, pelo teclado; que o percurso gravado com ela aberta no meio se repete igual; e que no pacote exportado F9 não faz nada |

## O que ainda não faz

- **Na janela:** escrever os casos de teste, mudar os campos de `[estado]` (o grupo, o dinheiro e a bolsa do começo), arrastar um comando com o mouse e pôr a peça com um clique no
  mapa. Os dois primeiros se fazem no arquivo ou por [MCP](mcp.md).
- **Plural no texto**, como no resto dos [idiomas](opcoes-e-idiomas.md#falta).
