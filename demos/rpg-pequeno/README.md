# RPG pequeno

Um RPG inteiro, do menu ao fim, montado quase sem código: vila, serra, mina, conversa com escolha, loja, equipamento, batalha por turno e chefe. É a última das
[demos](../../docs/demos.md), e existe para provar que isso se faz com fichas, mapas e eventos. Leva de 20 a 40 minutos.

Só `batalha/` tem script. O resto são arquivos que se mudam sem programar.

## A história

Cinzal vive do sal, e dentro da montanha há um farol, aceso antes da vila, que mantém as galerias quietas. Neste outono a luz começou a falhar,
e o que dormia no fundo subiu: ratos, morcegos, uma escora que cansou de segurar o teto. Dalva, que cuida das lanternas, desce com Tião, que
escora as galerias, e Nara, que conhece as raízes. No fundo, alguma coisa está soprando o farol. Em Cinzal só a chamam de Apaga-luz.

Quem joga decide uma coisa: no farol falta óleo, e o único que há está na lanterna que Celeste pediu de volta.

## Como jogar

```
build/jogador/jogador demos/rpg-pequeno
```

| Para | Toque ou mouse | Teclado | Controle |
|---|---|---|---|
| andar | arraste para o lado | **A D W S** ou setas | direcional ou alavanca |
| conversar, abrir, descansar | toque em quem está perto | **E** ou **Enter** | **X** |
| ver o grupo, vestir, guardar | no botão **Grupo** | **Esc** | **Start** |
| escolher na luta | na linha | setas, e **espaço** ou **Enter** | direcional, e **A** |
| apressar a luta | na tela | **espaço** | **A** |
| voltar uma lista na luta | no botão **Voltar** | **Esc** | **B** ou **Start** |
| pausar a luta | no botão **Pausa**, na sua vez | **Esc** | **Start** |

- **Descanse** na cama da Dalva, no pouso da vila, nas fogueiras da serra e nos lampiões da mina: a vida volta e a partida é guardada.
- **Perdeu?** O jogo volta ao último lugar em que você guardou, com o que tinha lá. A luta seguinte não se repete igual.
- **Saiu no meio da luta?** Também volta ao último lugar guardado: a luta não se guarda no meio. A vitória sobre o chefe se guarda na hora.
- **Vista** o que achar: as roupas e as armas dos baús ficam na bolsa até alguém vestir.
- Chegue ao farol no nível 6. Quem luta com o que está no caminho chega. Gaste o que juntar: arma, roupa e caldo pesam.

## As regras

- **Rodada.** Cada um de pé tem uma vez por rodada, do mais ágil ao menos. A ordem é feita no começo da rodada; no empate, heróis primeiro.
- **Na vez,** o herói ataca, faz um golpe que gasta fôlego, usa um item da bolsa, se defende ou tenta fugir.
- **Acerto.** O do golpe, mais a diferença de agilidade e o que os estados mudam, entre o mínimo e o máximo dos ajustes. Cura nunca erra.
- **Dano.** A força de quem usa, vezes a força do golpe, mais a soma dele, vezes `30 / (30 + defesa do alvo)`. Depois entram o elemento, o crítico,
  uma variação de 10% e a guarda de quem se defendeu. Golpe de ataque se defende com defesa, e o de espírito, com espírito.
- **Elemento.** Brasa pega bem em raiz, raiz em água, e água em brasa; o contrário pega mal. Luz e breu pegam bem um no outro, e mal em si mesmos.
  Quem tem elemento é o inimigo. O herói é protegido pelo que veste, e o ataque comum leva o elemento da arma.
- **Defender** corta o dano à metade até a próxima vez dele, e devolve 2 de fôlego.
- **Estados.** Contam ao fim da vez de quem os tem. Veneno tira vida; sono faz perder a vez, e um golpe acorda; cegueira erra mais; firmeza aumenta
  a defesa; alento devolve vida.
- **Cair.** Com vida zero, perde os estados e não age. O sal grosso levanta.
- **Fugir** dá certo metade das vezes, e a chance sobe 20 a cada tentativa. Do chefe não se foge.
- **Acabou, acabou.** A luta termina no golpe que derruba o último: o veneno de quem o deu já não conta.
- **Vencer** dá a experiência dos inimigos inteira a cada herói de pé, dinheiro, e às vezes um item. Herói caído não aprende.
- **Perder** é ficar sem ninguém de pé, ou passar de 100 rodadas: sem esse limite, uma luta em que ninguém cai não teria fim. O que acontece então é com o resto do jogo.

Os números desta lista são os das fichas de hoje, quase todos em `fichas/ajuste.tipo.toml`.

### Heróis

| | Classe | Vida | Fôlego | Ataque | Defesa | Espírito | Agilidade | Golpes, com o nível em que aprende |
|---|---|---|---|---|---|---|---|---|
| Dalva | lanterneira | 26 +5 | 12 +3 | 6 +1 | 5 +1 | 10 +2,5 | 10 +1,2 | Fagulha 1, Labareda 2, Clarão 4, Sol de bolso 6 |
| Tião | lenhador | 40 +8 | 6 +1,5 | 10 +2,5 | 8 +2 | 4 +1 | 6 +0,8 | Machadada 1, Fincar o pé 3, Derrubada 5 |
| Nara | raizeira | 32 +6 | 10 +2,5 | 7 +1,5 | 6 +1,5 | 8 +2 | 8 +1 | Emplastro 1, Espinho 1, Chá amargo 2, Jato da mina 3, Roda de ervas 5 |

O primeiro número é o do nível 1, e o outro, quanto cresce por nível. Do nível 1 ao 2 são 50 de experiência, e cada nível pede 50 a mais.

### Inimigos

| | Vida | Ataque | Defesa | Espírito | Agilidade | Elemento | O que faz |
|---|---|---|---|---|---|---|---|
| Rato de sal | 28 | 11 | 4 | 3 | 9 | nenhum | morde, e às vezes dá o bote |
| Morcego cego | 24 | 11 | 3 | 5 | 15 | breu | pia, e faz dormir |
| Limo de poço | 66 | 22 | 9 | 9 | 4 | água | a baba cega |
| Aranha de fuligem | 56 | 24 | 7 | 7 | 13 | breu | envenena, e procura o mais fraco |
| Toco andante | 100 | 28 | 14 | 10 | 5 | raiz | cura os seus |
| Brasa solta | 72 | 10 | 8 | 21 | 14 | brasa | queima um, ou todos |
| Mineiro oco | 135 | 42 | 16 | 12 | 10 | breu | vai em quem tem mais vida, e com pouca vida se desespera |
| O Apaga-luz, o chefe | 640 | 26 | 18 | 48 | 14 | breu | três fases: com 65% da vida fica mais rápido e faz dormir; com 30%, bate mais e se defende menos |

## As fichas

Ficam em `fichas/`, no [formato do Ateliê](../../docs/fichas.md): o arquivo `.tipo.toml` diz os campos e o que cada um faz, e o `.fichas.toml` traz as
fichas. `build/atelie/atelie --fichas demos/rpg-pequeno/fichas` as abre numa tabela.

| Tipo | O que é |
|---|---|
| `ajuste` | a ficha `batalha`, com os números da conta: crítico, variação, fuga, limites |
| `elemento`, `estado` | contra quem é forte e fraco; o que faz e quanto dura |
| `golpe` | o que se faz na vez, e também o efeito dos itens |
| `item`, `equipamento` | o que se gasta, e o que se veste |
| `classe`, `heroi` | as forças, como crescem e os golpes; quem é, e o que veste no começo |
| `decisao`, `fase`, `inimigo`, `grupo` | uma regra do inimigo; o que muda com a vida baixa; quem é; e quem vem junto |

Estas receitas são lidas daqui por um teste, que as põe numa cópia do jogo e luta com o que elas criam: [testes/jogador/rpg.cpp](../../testes/jogador/rpg.cpp).

O nome pode ser o texto mesmo, como `"Cabeçada"`. Com `"@golpe.cabecada"`, ele vem de `idiomas/` e muda com o idioma: ponha a linha nos dois arquivos.

### Um golpe novo

O que a ficha não diz vale o padrão do tipo:

```toml
# fichas/golpe.fichas.toml
[cabecada]
nome = "@golpe.cabecada"
forca = 2
acerto = 70
estado = "sono"
chance = 20

# idiomas/pt-BR.idioma.toml
golpe.cabecada = "Cabeçada"

# idiomas/en.idioma.toml
golpe.cabecada = "Headbutt"
```

Para um herói, ponha `"cabecada"` em `golpes` da classe dele, com `nivel` e `custo` no golpe. Para um inimigo, falta uma decisão.

### Um item novo

O item não diz o que faz: aponta um golpe, que diz. Golpe de item não tem custo.

```toml
# fichas/golpe.fichas.toml
[tomar-canja]
nome = "@item.canja"
tipo = "cura"
alvo = "todos os aliados"
forca = 0
soma = 30

# fichas/item.fichas.toml
[canja]
nome = "@item.canja"
sobre = "@item.canja_sobre"
preco = 40
golpe = "tomar-canja"

# idiomas/pt-BR.idioma.toml
item.canja = "Canja"
item.canja_sobre = "Cura 30 de vida de todos."

# idiomas/en.idioma.toml
item.canja = "Chicken soup"
item.canja_sobre = "Heals 30 life for everyone."
```

Ele já vale na luta e no menu do grupo. Para vendê-lo, ponha `"canja"` na lista de `loja`, em `eventos/bento.evento.toml`, que é a venda da vila, ou em `eventos/zeca-vende.evento.toml`, que é a
banca do Zeca. Para pô-lo num baú, `valor.item = "canja"` na peça. Roupa e arma são iguais, em `equipamento.fichas.toml`, com `lugar` e `nivel`, e não precisam de golpe.

### Um inimigo novo

Uma decisão diz **quando**, **que golpe**, **em quem** e com que **peso**. Na vez dele, o inimigo junta as que servem agora e sorteia uma: a de peso 20 sai o
dobro das vezes da de peso 10.

```toml
# fichas/decisao.fichas.toml
[cabeceia]
golpe = "cabecada"
quando = "vida ate"
valor = 50
mira = "menos vida"
peso = 30

# fichas/inimigo.fichas.toml
[bode-da-mina]
nome = "@inimigo.bode_da_mina"
vida = 45
ataque = 14
decisoes = ["morde", "cabeceia"]
xp = 12

# fichas/grupo.fichas.toml
[bodes]
nome = "@grupo.bodes"
inimigos = ["bode-da-mina", "bode-da-mina"]
nivel = 2

# idiomas/pt-BR.idioma.toml
inimigo.bode_da_mina = "Bode da mina"
grupo.bodes = "Dois bodes"

# idiomas/en.idioma.toml
inimigo.bode_da_mina = "Mine goat"
grupo.bodes = "Two goats"
```

Sem `desenho`, ele aparece como uma sombra. Com `desenho = "rato-de-sal"`, usa o do rato; para um novo, ponha o nome de um trecho de `arte/inimigos.quadros.toml`, ou da folha que `folha`
disser, e o `tamanho` na tela. Para encontrá-lo, ponha `"bodes"` em `encontros` de uma região do mapa, ou `valor.grupo = "bodes"` na peça de um inimigo à vista. O ajuste `inimigos_ate`
deixa até cinco por luta, e vai até oito: de cinco em diante, eles aparecem menores.

| `quando` | Serve se |
|---|---|
| `sempre` | sempre. Todo inimigo precisa de uma assim, com golpe sem custo |
| `vida ate` | a vida dele está em `valor` por cento, ou menos |
| `aliado ferido` | alguém do lado dele está assim. O golpe vai no mais ferido |
| `alvo sem estado` | há herói sem o estado que o golpe põe. Só mira esses |
| `de tantas em tantas rodadas` | a rodada é múltipla de `valor` |
| `sozinho` | não sobrou ninguém do lado dele |

Chefe é um inimigo com `fase`: ela diz com que vida começa, o que muda e a fase que vem `depois`.

**Ficha errada não chega à luta.** Campo fora do limite e nome que não existe o Ateliê recusa ao abrir, com a linha. O resto é `cards.load` que diz, com todos os
defeitos de uma vez:

```
golpe fagulha, custo: é negativo: -3
inimigo apaga-luz, fase: as fases dão a volta: chamas-apagadas, so-o-oco, chamas-apagadas
inimigo morcego-cego, decisoes: nenhuma serve sempre e sem custo: um dia ele fica sem ter o que fazer
```

## A batalha em Lua

| Arquivo | O que tem |
|---|---|
| `batalha/cards.lua` | lê as fichas de uma vez e diz os defeitos |
| `batalha/party.lua` | o grupo: criar, vestir, descansar, subir de nível |
| `batalha/rules.lua` | a luta: começar, o que se pode, fazer, conferir a guardada |
| `batalha/foes.lua` | a escolha do inimigo |
| `batalha/words.lua` | os avisos em palavras, no idioma do jogo |
| `batalha/tela.lua` | a luta na tela |
| `batalha/menu.lua`, `grupo.lua` | o menu do grupo; quem entra nele, e inteiro |

```lua
local cards, party, rules = incluir("batalha/cards.lua"), incluir("batalha/party.lua"), incluir("batalha/rules.lua")
local words = incluir("batalha/words.lua")

local all, flaws = cards.load(ficha, fichas)                 -- uma vez, no começo do jogo
if not all then error(table.concat(flaws, "\n")) end

local group = party.new(all, {"dalva", "tiao", "nara"}, 1)   -- o resto do jogo guarda este grupo
local fight, notices = rules.start(all, group, "ratos", seed)  -- seed: um inteiro sorteado pelo jogo

while fight.stage == "choose" or fight.stage == "auto" do
  for _, notice in ipairs(notices) do show(notice, words.say(all, fight, notice, texto)) end
  if fight.stage == "auto" then
    notices = rules.advance(all, fight)                      -- a vez de um inimigo, ou de quem dorme
  else
    notices = rules.act(all, fight, choose(rules.options(all, fight)))  -- {kind = "skill", skill = "fagulha", target = 4}
  end
end
group = fight.party                                          -- "won", "lost" ou "fled": o grupo como ficou
```

- **Quem luta tem um número:** os heróis primeiro, na ordem do grupo, e depois os inimigos.
- **`rules.options`** traz tudo o que o herói tem, com os alvos. O que não dá agora vem com `why`, para a tela mostrar apagado.
- **Pedido recusado** devolve `nil` e o motivo, e a luta fica como estava.
- **Os avisos** vêm na ordem em que aconteceram: `what` é o quê, `who` quem fez, `target` em quem, `amount` quanto, e `name` a ficha.

| `what` | O que houve |
|---|---|
| `round`, `turn` | começou a rodada `amount`; é a vez de `who` |
| `attack`, `skill`, `item`, `defend`, `trapped`, `fled` | o que `who` fez. Sem `target`, foi em todos, ou nele mesmo |
| `hit`, `miss` | acertou, com `affinity` (`strong` ou `weak`) e `critical`; errou |
| `heal`, `energy`, `raised` | ganhou vida, ou fôlego; levantou |
| `state`, `resist`, `hurt`, `over`, `lost_turn` | pegou o estado, resistiu, perdeu vida por ele, ele passou; perdeu a vez |
| `fallen`, `phase` | caiu; o inimigo mudou de fase |
| `won`, `lost`, `exhausted` | venceu; perdeu; passou da última rodada, e logo depois vem `lost` |
| `xp`, `level`, `learned`, `money`, `found` | o que se ganhou |

**Guardar no meio.** A luta é uma tabela só de dados, e a semente está nela: `guardar(fight)` e `recuperar()` bastam, e ela segue como seguiria. Antes de
continuar uma que veio do disco, `rules.flaw(all, fight)` diz o motivo se ela está estragada, e `party.flaw` faz o mesmo com o grupo. Ficha trocada depois de guardar
também conta: herói com mais vida do que a ficha nova deixa é recusado.

## O equilíbrio, medido

Um jogador simples, simulado: levanta quem caiu, cura quem está com menos de 40% da vida, acorda quem dorme e, no resto, bate no inimigo mais fraco com o
golpe que mais tira. Uma vez em dez ele se distrai. A equipe está no nível que a ficha do grupo espera, inteira, com a melhor arma e a
melhor roupa que o nível deixa, três caldos, um café, duas folhas amargas e um sal grosso. Mil lutas contra cada grupo:

| Grupo | Nível | Vence | Rodadas | Vida que sobra | Caídos | Lutas até o nível seguinte |
|---|---|---|---|---|---|---|
| Ratos na entrada | 1 | 100% | 2,0 | 83% | 0 | 3,6 |
| Ratos e um morcego | 1 | 100% | 2,9 | 78% | 0 | 2,3 |
| O poço | 2 | 100% | 2,5 | 84% | 0 | 4,5 |
| A chaminé | 3 | 100% | 2,5 | 79% | 0 | 4,7 |
| As escoras | 4 | 99,9% | 3,7 | 81% | 0 | 3,1 |
| O fogão velho | 4 | 100% | 2,5 | 68% | 0 | 4,2 |
| O turno da noite | 5 | 100% | 3,0 | 78% | 0,01 | 3,7 |
| O farol de dentro, o chefe | 6 | 64,2% | 14,2 | 32% | 0,86 | |

A vida que sobra e os caídos são os das lutas vencidas.

- **O nível pesa.** Contra o chefe, a mesma equipe no nível 5 vence 29,4% das vezes, e no nível 7, 95,1%.
- **Sem descansar.** No nível 5, com a mesma bolsa, a chaminé, as escoras, o fogão velho e o turno da noite, um atrás do outro: ela passa da segunda luta
  em todas as vezes, da terceira em 99,9% e da quarta em 41,3%. Por isso há onde descansar a cada duas ou três lutas.
- **O caminho inteiro.** Com as lutas que estão nas cenas e os baús do caminho, ele chega ao chefe no nível 6 em 96% das vezes, com 24 lutas e uma derrota a cada
  onze jogos, e vence o chefe da primeira vez em 76%.
- **A loja pesa.** Sem comprar arma nem roupa, no nível 4, ele vence as escoras em 98% das vezes; sem isso e sem nada na bolsa, em 82%. Antes do chefe há uma última loja.
- Uma pessoa que pensa joga melhor do que ele, e a que não cura, pior. Isto ainda não foi jogado por ninguém.

```
build/nucleo/testar demos/rpg-pequeno --longos               # repete estas medidas, em menos de um minuto
```

Mexeu numa ficha? Rode de novo: é para isso que eles servem, e **estes reprovam quando o equilíbrio sai da medida**: um grupo comum que vence mais de 5% das vezes, o
chefe fora de 45% a 80% de vitórias da equipe, ou o nível que não pesa. A equipe e a bolsa são as que `testes/apoio/comum.lua` diz. O que saiu das fichas ou mudou de nome fica de
fora da medida: troque lá também, ou ela mede uma equipe menor.

## Testar

```
build/nucleo/testar demos/rpg-pequeno                        # as regras, as fichas e as lutas inteiras, em cinco segundos
python3 ferramentas/conferir.py demo demos/rpg-pequeno        # tudo: também o percurso do menu ao fim, nos dois idiomas, e o pacote exportado
```

O percurso foi jogado por um robô, que troca de mão no caminho, entre teclado, dedo, mouse e controle: [testes/jogador/rpg.cpp](../../testes/jogador/rpg.cpp). O `ctest` o faz jogar tudo de novo, e ele para no que impede a história de
chegar ao fim.

Rodam [no mesmo script do jogo](../../docs/testar-o-jogo.md), com os tetos dele e com as fichas de verdade, sem placa de vídeo nem janela. O `ctest` roda os
primeiros; os demorados são à mão.

- **Criar, mudar ou tirar ficha não quebra nenhum destes**, a não ser que ela tenha defeito; os de `--longos` reprovam pelo equilíbrio. As contas se conferem com
  fichas só dos testes, em `testes/apoio/fichas.lua`. As do jogo passam por `testes/jogo.lua`, que luta contra cada grupo até o fim e usa cada golpe e cada item em cada
  alvo.
- `testes/acaso.lua` sorteia 250 jogos inteiros de fichas que `cards.load` aceita, com os extremos dos campos, e joga cada um duas vezes, uma delas apertando qualquer
  coisa. Nenhuma luta dá erro, se estraga ou fica sem fim.
- Uma luta contra o chefe está gravada pedido a pedido em `testes/partidas/`, e acaba sempre igual. Mudou uma regra de propósito? `--gravar` grava o fim novo.
- Cada valor de uma luta no meio é trocado por onze outros, um por vez: ou ela é recusada, ou segue sem erro.
- Ler as fichas gasta menos de 70 mil instruções. O pedido mais caro, com a escolha do jogador simulado, gasta 22 mil, na maior luta que as fichas deixam. O teto do script é um milhão, e o teste
  para em 800 mil.

## Como está feito

| Pasta | O que tem | Como se muda |
|---|---|---|
| `mapas/` | a vila, quatro casas, a serra de 256 por 256 e as quatro salas da mina | no editor de mapas; ou em `mapas/desenhar.py`, que os desenhou |
| `cenas/` | o que há em cada mapa: gente, portas, baús, inimigos | no editor de cenas |
| `eventos/` | o que acontece ao falar, abrir e chegar; [como se escrevem](../../docs/eventos.md) | no texto |
| `fichas/` | heróis, golpes, inimigos, itens, roupas e preços | na tabela do Ateliê |
| `idiomas/` | todos os textos, em português e inglês | no texto |
| `telas/` | as telas da luta, da pausa e do grupo | no editor de telas |
| `batalha/` | as regras da luta e as duas telas que as usam | é o único script |
| `arte/` | as figuras, pintadas por `arte/pintar.py` | no programa, ou por cima |

**Uma conversa nova** é um arquivo em `eventos/` e uma peça na cena com `evento.nome`. **Um baú** nem isso: copie o de outra sala e troque `valor.item`.

Por que as telas da luta e do grupo ficam aqui, e não no motor: elas mostram nível, fôlego e três lugares de vestir, que são escolhas deste jogo. O que serve a todo RPG,
como grupo, bolsa, dinheiro e loja, já está no motor.

Passo a passo, do zero: [COMO-FOI-FEITO.md](COMO-FOI-FEITO.md).

## O que ficou de fora

- Trocar de herói, mudar de classe e ganhar mais de um item por inimigo.
- Uma pessoa jogando do começo ao fim: a dificuldade foi medida só com jogador simulado.

**Nas fichas do Ateliê,** o que fez falta: uma lista com um número ao lado de cada nome, como item e chance, ou golpe e nível. Sem ela, o nível mora no golpe, e é o mesmo
em toda classe; cada inimigo deixa um item só; e a regra dele é uma ficha à parte. Falta também dizer que um campo não pode ficar vazio.

## O que a linguagem precisou

**Foi fácil**

- Receber `ficha` e `fichas` como funções: o teste troca um campo sem tocar no disco.
- A luta é uma tabela de dados, e guardar é uma chamada.

**Faltou**

- **Campo conferido antes de rodar.** `card.custo` escrito errado dá `nil`, e só aparece quando alguém usa aquele golpe.
- **Percorrer nomes em ordem.** `pairs` não tem ordem certa: onde ela muda o sorteio ou os avisos, é preciso percorrer a lista das fichas.

**Ficou feio**

- A conferência da luta guardada repete, campo por campo, o que as regras já sabem.

## Créditos

Código, nomes e textos do Ateliê, com licença MIT. A arte sai de [arte/pintar.py](arte/pintar.py), e os sons são os do Ateliê, todos em CC0. Cada arquivo tem a sua
ficha em [fichas.toml](fichas.toml).
