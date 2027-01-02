# Demos

Onze jogos pequenos em 2D, na pasta `demos/`, junto com o Ateliê. São a prova do marco 0.5: ele só fecha quando os onze se jogam do menu ao
fim, no Linux desktop. O Android vem numa 0.5.x seguinte, com as mesmas partidas gravadas.

Servem para três coisas: mostrar que o Ateliê faz jogo de verdade, ensinar como se faz e virar teste. A cada versão, todas são compiladas e
têm as partidas gravadas repetidas.

## Quais são e o que cada uma prova

| Leva | Demo | O que entra | O que ela prova |
|---|---|---|---|
| Começo | Jogo da velha | contra a máquina ou outra pessoa, placar | o caminho inteiro: menu, jogo, opções, salvar e exportar |
| Começo | Pong | dois no mesmo aparelho, ou contra a máquina | tempo real, dois toques ao mesmo tempo, som na hora certa |
| Tabuleiro | 2048 | deslizar, desfazer, recorde | peça que desliza, gesto, sorteio que se repete |
| Tabuleiro | Empurra-caixas | vinte fases nossas, desfazer até o começo | mapa de azulejos, fase em arquivo de texto |
| Tabuleiro | Damas | regra brasileira, três níveis | regra com obrigação, adversário que pensa |
| Tabuleiro | Xadrez | regra completa, três níveis, ler e gravar partida | conta pesada ao lado do jogo, sem travar a tela |
| Cartas e pedras | Dominó | quatro jogadores, em dupla ou não | informação escondida: ninguém vê a mão do outro |
| Cartas e pedras | Truco | paulista, em dupla, com pedido e blefe | máquina que blefa, e regra que varia por região |
| Cartas e pedras | Pôquer | Texas hold'em, com fichas sem valor | aposta, pote dividido, conta de mão |
| Mundo | Minimetroidvania | três habilidades, mapa, um chefe | física, câmera, salas ligadas e pontos de salvar |
| Mundo | RPG pequeno | vila, masmorra, conversa, loja, batalha por turno | montar um jogo quase sem escrever código |

Cada uma começa assim que as tarefas de que ela precisa ficam prontas. O RPG vem por último porque usa quase tudo; o que falta para ele saiu
da [comparação com o RPG Maker](comparacao-rpg-maker.md).

**Coleção de mesa.** Jogo da velha, damas, xadrez e dominó num jogo só, com uma estante na frente. A pasta `demos/colecao-de-mesa` tem só a estante: um
script junta os jogos, lidos das pastas deles, e a pasta que sai se joga e se exporta como outra qualquer.

```
python3 demos/colecao-de-mesa/montar.py out/colecao            # a pasta não pode existir
build/jogador/jogador out/colecao
python3 demos/colecao-de-mesa/testes/percursos.py build out/fotos-colecao   # cada jogo termina como na demo sozinha
```

## Como nasce uma demo

```
python3 ferramentas/novo.py "Damas" --demo mesa --em demos     # cartas, tabuleiro, o que se joga por vez
python3 ferramentas/novo.py "Corrida" --demo acao --em demos   # o que não para
build/jogador/jogador demos/corrida                            # numa pasta nova, já se joga
python3 ferramentas/conferir.py demo demos/damas               # tudo o que se cobra dela, com o motivo se recusa
```

A pasta nova já é um jogo inteiro: palitos, no molde de mesa, e três moedas, no de ação. Troca-se o que é dele pelo seu, um arquivo por vez, com o jogo
sempre abrindo. Se a pasta já existe, só entra o que falta: regras, arte, som e textos seus ficam como estão. Em `fichas.toml` entra só o que veio do molde;
da arte que já havia, `novo.py` diz quais arquivos estão sem ficha, e você escreve de quem são. Com regras suas na pasta, o menu já abre, mas a partida só depois que
`scripts/jogo.lua` as usar: o do molde procura `regras/jogo.lua`, que não entra.

| Arquivo | O que faz | O que você faz |
|---|---|---|
| `regras/`, `testes/*.lua` | a conta do jogo e a prova dela: não conhecem tela, som nem toque | escreve, ou já tem |
| `scripts/jogo.lua` | mostra o estado, ouve a pessoa, chama a máquina, guarda e diz quem ganhou | **escreve: é a demo** |
| `telas/nova.tela.toml` | antes de jogar: adversário, nível e quem começa | tira ou põe listas. Sem nenhuma escolha, apague a tela e o `menu.escolhas` de `cenas/menu.cena.toml` |
| `telas/placar.tela.toml` | o que fica ao lado do jogo: de quem é a vez, pontos, desfazer e pausa | ajusta |
| `telas/menu`, `pausa` e `fim` | as outras | deixa; no `fim`, pode pôr mais uma linha de texto |
| `idiomas/` | todo texto, em português e inglês | troca os de `jogo.`, `nova.` e `fim.` |
| `arte/pintar.py` | pinta cada imagem de `arte/`, com o pincel de `comum/pincel.py` | escreve as suas, e roda |
| `cenas/menu.cena.toml` | o menu, com o fundo; no molde de mesa, também dez palitos de enfeite | no de mesa, tira as peças `[palito-1]` a `[palito-10]`, ou põe nelas uma imagem sua: sem `arte/palito.png`, aparecem como quadrados cor-de-rosa, e `conferir.py demo` recusa |
| `som/`, `fichas.toml` | os sons, copiados de `arte/sons`, e de quem é cada arte e som | uma ficha por arquivo |
| `testes/percurso.txt` | as teclas de uma partida inteira, com uma saída no meio | escreve; as ordens estão em `ferramentas/demo.py` |
| `README.md` | o que é, as regras, como jogar e testar | escreve: o do molde fala de outro jogo, e é recusado |
| `comum/` | menu, pausa, partida nova, mesa e pincel, iguais em todas | **não muda.** Faltou algo? Mude no molde, em `ferramentas/moldes/`, e rode `novo.py --comum demos/*/` |

`novo.py --comum` diz cada arquivo que trocou ou repôs. O que era diferente fica ao lado, como `comum/menu.lua.antes`: veja se havia ali algo seu, e apague, porque
`conferir.py demo` o recusa.

### Pôr a tela numa regra que já existe

O exemplo inteiro é o [jogo da velha](../demos/jogo-da-velha/COMO-FOI-FEITO.md), que também tinha só as regras: leia
[scripts/jogo.lua](../demos/jogo-da-velha/scripts/jogo.lua) antes de escrever o seu.

1. Crie com o nome da pasta que já há. Ela ganha o resto do molde.
2. Em `arte/pintar.py`, troque o palito pelas suas peças e rode; na mesma hora, tire os dez palitos de `cenas/menu.cena.toml`. A cena do molde de mesa tem 720 pontos de altura, com o zero no meio: uma peça de 100
   pontos ocupa um sétimo da tela. Deixe livres os 325 pontos de cada lado, onde ficam os botões também na janela pequena; numa janela em pé, eles passam para cima e para baixo.
3. Em `scripts/jogo.lua`, mantenha as funções do molde e troque o miolo:

| Função | O que ela faz em todo jogo de mesa |
|---|---|
| `comeco` | recupera a partida, ou começa uma com `partida.escolhas`; cria as peças; abre o placar |
| `arruma(segundos)` | do estado, calcula onde cada peça está, e manda andar as que mudaram com `mesa.anda` |
| `lugares` | diz a `mesa.lugares` o que se pode escolher agora |
| `joga(lance)` | aplica a regra, **guarda**, anima e, com `mesa.depois`, chama `continua` |
| `continua` | acabou? abre o fim. É a vez da máquina? `mesa.pensa`. Senão, espera a pessoa |
| `maquina(entrada)` | a conta ao lado: recebe o estado, o nível e uma semente, e devolve o lance. O quadro não trava |
| `desfaz` | um lance; contra a máquina, o dela e o seu |
| `passo` | pergunta a `mesa.passo` o que a pessoa escolheu |

4. Escolher em dois tempos, como nas damas, é guardar numa variável a peça escolhida, mostrar com `mesa.marca` para onde ela vai, e jogar na segunda escolha.
5. Troque os textos, as fichas, o percurso e os dois documentos, e rode `conferir.py demo` até ele não dizer mais nada. Com `--fotos PASTA` ele guarda as
   fotos do percurso; com `--tela 640x360` e `--tela 480x800`, mostra como fica noutra janela. Olhe todas.

**Toda tela que prende e que a demo cria**, como a do fim da rodada ou a de passar a vez, leva `volta = "pausar"` e um botão `pausar`, com o texto `@jogo.pausar`.
Assim **Esc** e **Start** pausam, e voltar da pausa cai nela de novo. Ligada ao botão que avança, a `volta` decidiria pela pessoa. Faça a tela num arquivo de
`telas/`, e não com `criar_tela`: `conferir.py demo` lê os arquivos e recusa a que não tem. As do molde, `nova`, `pausa` e `fim`, já trazem a `volta` certa: não a mude.

Numa tela que prende, **B** aciona a `volta`, como **Esc** e **Start**, e **Backspace** não faz nada. Na do fim, os três vão para o menu, e a partida começada por ele tem placar novo: não
prometa desfazer depois do fim.

**Teste comprido** cai com "passou de 1000000 instruções". Chame `coroutine.yield()` de tempos em tempos, e o teto recomeça: [testar o jogo](testar-o-jogo.md#escrever-um-teste).

Uma tela que prende, como `pausa` e `fim`, para também os movimentos: a animação do fim vem antes, e `abrir_tela("fim")` dentro de `mesa.depois`.

A partida guardada é sempre `{jogo, acabou, escolhas, placar, sempre}`. O menu olha `jogo` e `acabou`, para saber se há o que continuar, e abre a tela
`nova` com as `escolhas` da última vez; `sempre` é o que passa de uma partida para outra até pelo menu, como um recorde. O que a mesa oferece está no alto de `comum/mesa.lua`. No jogo de ação não há mesa: cada peça tem o seu script, e `jogo.lua` conta e guarda.

Se não dá para gravar, com o disco cheio, a partida nova não abre, e uma tela diz por quê, em português ou inglês. É de `comum/partida.lua`, e não pede nada da demo.

No meio da partida, guarde com `salvar.guarda(partida)`, de `comum/partida.lua`, e não com `guardar`. Se não deu, o jogo segue, e o texto `sem-guardar` aparece nas telas `placar` e `fim` até
uma gravação dar certo; cada vez que se guarda é outra tentativa. Ele já vem nas duas telas do molde: numa caixa dos lados, para não cobrir o que se joga, e com o texto `@guardar.sem`, que é do Ateliê.
Se no jogo fica à vista outra tela no lugar do `placar`, ponha o texto nela também, e diga quais são: `salvar.guarda(partida, {"fases", "placar", "fim"})`.

No molde de mesa, a tela do fim tem duas caixas, o resultado em cima e os botões embaixo: numa janela em pé, o meio da mesa continua à vista. No de ação é uma caixa só, no meio.

**Esc** e **Start** pausam em toda demo, e **espaço**, **Enter**, **A** ou um toque escolhem. Não ligue tecla nenhuma.

### Nomes de botão que o molde atende

Cada botão vai a todos os scripts da cena. Estes `comum/` já atende, com o som de clique: não os trate outra vez em `acionou`, e não dê o nome a um botão da mesma cena que faz outra coisa.
Noutra cena, pode: o 2048 tem um `continuar` na do jogo, onde `comum/menu.lua` não está.

| Onde | Nome | O que faz |
|---|---|---|
| em qualquer tela da cena do jogo | `pausar` | abre a pausa |
| `pausa` e `fim` | `seguir` | fecha a pausa |
| | `opcoes` | abre as opções |
| | `de-novo` | começa outra partida, com as mesmas `escolhas`, `placar` e `sempre`: abre a cena de novo, com `jogo` vazio |
| | `menu` | vai para o menu |
| `nao-guardou`, o aviso de que não deu para gravar, nas duas cenas | `entendi` | fecha o aviso |
| `menu` e `nova` | `continuar`, `jogar`, `comecar`, `voltar`, `opcoes`, `sair` | os botões do menu |

Destes, o seu script só precisa ouvir `pausar`, e só se tem pedidos na fila para esquecer. **Esc** e **Start** não passam por `acionou`: chamam a função `pausa()`, também em todos os scripts.

### Testar a tela sem janela

`testar` não tem janela, e a cena dele é vazia e em 3D. Mesmo assim `scripts/jogo.lua` roda ali, se o teste der as funções do motor que mexem em peça, tela, som e dedo. É uma tabela, o **ambiente**, e
`incluir("scripts/jogo.lua", ambiente)` abre a tela com ela. O exemplo serve no jogo que `novo.py --demo mesa` cria: ponha-o em `testes/tela.lua`.

```lua
-- SPDX-License-Identifier: MIT
-- A tela dos palitos, sem janela. `mundo` é o que o teste manda e vê; `ambiente`, o que os scripts enxergam.
local function abre(guardada)
  local mundo = {pecas = {}, conta = 0, telas = {}, teclas = {}, avisos = {}}
  local ambiente = setmetatable({}, {__index = _G})          -- o resto, como math, sortear, guardar e recuperar, é o do teste
  for _, nome in ipairs({"girar", "cancelar", "tocar", "mudar_na_tela", "apressar_movimento", "dedo", "soltou", "cursor"}) do
    ambiente[nome] = function() end
  end
  ambiente.incluir = function(arquivo) return incluir(arquivo, ambiente) end

  ambiente.criar = function(como)                            -- criar("Foco"), ou criar{nome = "Palito", numero = "palito-1", em = {0, 0}}
    if type(como) == "string" then como = {nome = como} end
    mundo.conta = mundo.conta + 1
    local peca = como.numero or mundo.conta
    mundo.pecas[peca] = {["lugar.em"] = como.em or {0, 0}}
    return peca
  end
  local function campos(peca) return assert(mundo.pecas[peca], "essa peça não está na cena") end
  ambiente.mudar = function(peca, campo, valor) campos(peca)[campo] = valor end
  ambiente.ler = function(peca, campo) return campos(peca)[campo] end
  ambiente.mover = function(peca, em) campos(peca)["lugar.em"] = em end
  ambiente.apagar = function(peca) campos(peca) mundo.pecas[peca] = nil end
  ambiente.deslizar = function(como)                         -- a peça já chega; o aviso vem no passo seguinte
    ambiente.mover(como.peca, como.em)
    mundo.avisos[#mundo.avisos + 1] = como.aviso
  end
  ambiente.abrir_tela = function(nome) mundo.telas[nome] = true end
  ambiente.fechar_tela = function(nome) mundo.telas[nome] = nil end
  ambiente.apertou = function(acao) return mundo.teclas[acao] or false end
  ambiente.acao = function(acao) return mundo.teclas[acao] and 1 or 0 end

  function mundo.passos(quantos)
    for _ = 1, quantos do
      for nome in pairs(mundo.telas) do                      -- com uma tela que prende aberta, o jogo está parado
        if not ler_texto("telas/" .. nome .. ".tela.toml"):find("\nprende = false\n", 1, true) then return end
      end
      local avisos = mundo.avisos
      mundo.avisos = {}
      for _, aviso in ipairs(avisos) do ambiente[aviso]() end
      ambiente.passo(1 / 60)
      mundo.teclas = {}                                      -- a tecla vale um passo só
    end
  end
  function mundo.botao(nome, tela) ambiente.acionou(nome, true, tela) mundo.passos(3) end

  assert(not guardar(guardada))
  incluir("scripts/jogo.lua", ambiente)
  ambiente.comeco()
  return mundo
end

teste("quem tira o último palito vê a tela do fim, e a partida fica guardada como acabada", function()
  local mundo = abre({escolhas = {adversario = 2, comeca = 1}, jogo = {palitos = 1, vez = 1, jogadas = {}}})
  mundo.teclas.pular = true
  mundo.passos(4)
  assert(mundo.telas.fim and not mundo.telas.placar, "não abriu a tela do fim")
  assert(recuperar().acabou, "não guardou o fim")
end)

teste("desfazer, no botão, põe os palitos de volta na fila", function()
  local mundo = abre({escolhas = {adversario = 2, comeca = 1}, jogo = {palitos = 11, vez = 2, jogadas = {2}}})
  mundo.botao("desfazer", "placar")
  assert(mundo.pecas["palito-13"]["lugar.em"][2] == 0 and recuperar().jogo.palitos == 13, "não desfez")
end)
```

- **`criar` é chamado de dois jeitos:** com o nome, `criar("Foco")`, como em `comum/mesa.lua`, ou com uma tabela. Devolve o que identifica a peça dali em diante: o `numero` pedido, ou um novo.
- **Um passo** é: os avisos do que chegou, e depois `passo(1 / 60)`. Cada movimento traz em `aviso` o nome de uma função global do script, e é por ela que `comum/mesa.lua` sabe que a peça
  chegou. Sem isso, `mesa.depois` nunca chama ninguém.
- **O que ele recusa:** passo com uma tela que prende aberta, como no jogo de verdade, em que tudo para; e mexer em peça que não está na cena, ou apagá-la duas vezes.
- **O que falta dar:** o que mais o seu script chamar. Se falta uma, o teste cai, com a linha; em geral, também com o nome dela. `crescer` e os outros movimentos são como `deslizar`; `dedo` devolve `{x, y}` ou `nil`, e `soltou`,
  `true` no passo em que o dedo sai. Para os botões da pausa e do fim, inclua também `comum/pausa.lua`, noutra tabela, que enxerga o ambiente por `__index`, e
  mande cada `acionou` e cada `pausa()` às duas.
- **Para achar mais defeitos**, faça o que anda demorar alguns passos, e troque o `apressar_movimento` vazio do exemplo por um que faz tudo chegar no passo seguinte. Depois, sorteie teclas, toques e botões em qualquer passo: cada um tem de fazer só o que pede, e o que se vê tem de ser o que se
  guardou. O [Empurra-caixas](../demos/empurra-caixas/testes/screen.lua) e o [2048](../demos/2048/testes/tela.lua) fazem assim.

### O percurso noutro tamanho de tela

Com `--tela`, `toca`, `clica`, `arrasta` e `puxa` contam o lugar a partir do meio, e acompanham a mesa. Os botões ficam presos aos cantos, e não acompanham: o mesmo toque cairia fora deles. Por isso, no
percurso, o dedo e o mouse são só para a mesa. Botão de tela que prende se aciona com as setas e `pular`, ou com o controle; o do placar, pela tecla que faz o mesmo, como `voltar` e `pausa`.

## Documentação

Toda em português do Brasil, como a do projeto. O `README.md` tem a parte **"O que a linguagem precisou"**: o que foi fácil, o que
faltou e o que ficou feio em Lua. É dela que saem os [requisitos da Seriema](seriema.md).

O código claro é o passo a passo: demo nova não traz guia de como refazê-la.

Regra separada da tela: assim o teste roda sem placa de vídeo, e a mesma regra pode passar para outra linguagem depois. Código repetido é aceito em duas
demos; na terceira, vira peça do molde.

## Como se confere

Em todas: jogar do menu ao fim, com salvar e voltar, e a mesma partida gravada termina no mesmo estado em toda rodada. No celular, quando o Android voltar, a conferência é a mesma.

**Contar sequências de lances.** Em damas e xadrez, um programa joga todos os lances possíveis até uma profundidade e conta as sequências; a
mesma posição alcançada por dois caminhos conta duas vezes. Contagem errada prova que há defeito. Contagem certa **não** prova que não há: um
lance a menos e um a mais se compensam. Por isso são várias posições, em todas as profundidades até a da tabela, e cada regra tem ainda o
teste dela. No xadrez são as seis posições da [Chess Programming Wiki](https://www.chessprogramming.org/Perft_Results), que passam por roque,
tomada de passagem e promoção:

| Posição | Profundidade | Sequências |
|---|---|---|
| 1, a inicial | 5 | 4.865.609 |
| 2 | 4 | 4.085.603 |
| 3 | 4 | 43.238 |
| 4 | 4 | 422.333 |
| 5 | 4 | 2.103.487 |
| 6 | 4 | 3.894.594 |

Têm teste próprio, no xadrez, o lance de cada peça, roque, tomada de passagem, promoção, mate, afogamento, repetição, cinquenta lances e falta
de peças; nas damas, captura obrigatória, lei da maioria, dama que anda longe, promoção e empate.

Nas damas, da posição inicial até a profundidade 8, são 907.830 sequências. De onde vem o número, e o que mais se conta: [damas](../demos/damas/README.md#testar).

**Níveis da máquina.** Em cem partidas, trocando de lado, cada nível faz pelo menos 60 pontos contra o de baixo: vitória vale um, empate, meio.
A máquina pensa por número de contas, não por tempo. Assim ela joga igual num celular mais lento, e a partida gravada se repete.

| Pontos em cem partidas | Médio contra fácil | Difícil contra médio |
|---|---|---|
| [damas](../demos/damas/README.md#a-máquina) | 84,5 | 87,5 |
| [xadrez](../demos/xadrez/README.md#a-máquina) | 98 | 90,5 |

**Mão escondida.** Dominó, truco e pôquer: com a mesma semente, trocam-se só as cartas ou pedras que a máquina não vê. A decisão dela tem de
ser a mesma. Se mudar, ela está espiando.

**Blefe no truco.** Blefe é pedir com mão que ganha menos de uma em cada três, em mil sorteios das cartas que faltam. Abaixo de 5% dos pedidos,
a máquina não blefa; acima de 30%, ela pede à toa.

**Mãos do pôquer.** As 2.598.960 mãos de cinco cartas se dividem assim:

| Mão | Quantas | Mão | Quantas |
|---|---|---|---|
| sequência real | 4 | sequência | 10.200 |
| sequência do mesmo naipe | 36 | trinca | 54.912 |
| quadra | 624 | dois pares | 123.552 |
| trinca com par | 3.744 | um par | 1.098.240 |
| mesmo naipe | 5.108 | carta alta | 1.302.540 |

## Limites

- **Tudo escrito do zero**, com arte, letra e som de licença aberta e crédito. O adversário do xadrez também é nosso: o Stockfish é GPL, e o
  Ateliê é MIT.
- **Nome próprio.** "Sokoban" é [marca registrada](https://sokoban.jp/), por isso a demo se chama Empurra-caixas, com fases nossas.
- **Pôquer e truco sem dinheiro**, sem compra, sem anúncio e sem prêmio. A [regra da loja](https://support.google.com/googleplay/android-developer/answer/9877032)
  trata de aposta de verdade e não fala do jogo sem dinheiro; antes de publicar um deles, conferir de novo a loja e a classificação indicativa.
- **Sem jogo pela internet** neste marco.
- Demo é para estudar. Não entram fases, personagens nem recursos além do que a tabela pede.
