# Como foi feito o Dominó

Passo a passo para refazer do zero, com o Ateliê compilado. As regras vieram antes da tela, e foram provadas sem ela.

Leia antes, no [README](README.md), "Como jogar", "As regras", "A máquina" e "Usar as regras": dizem o que cada batida vale, as escolhas nossas e o que cada nível faz. Aqui está o que falta para escrever.

## 1. As regras

Crie a pasta `demos/domino` e escreva `regras/` antes de rodar `novo.py`: havendo regras nela, as do molde, que são de outro jogo, não entram. Em `regras/rules.lua` não há nada de tela. O estado é uma
tabela só de números, textos e listas. As funções que a tela chama, e os campos que ela lê, estão no passo 8.

- As 28 pedras, na ordem 0-0, 1-0, 1-1, 2-0 e assim até 6-6, se embaralham trocando cada uma, da última à segunda, por outra sorteada até ali. As sete primeiras são do jogador 1, e assim por diante. O sorteio é este, também para a máquina:

```lua
function rules.draw(seed, n)                                  -- um inteiro de 1 a n, e a semente seguinte, sempre de 52 bits
  seed = seed + 0x9E3779B97F4A7C15 & (1 << 52) - 1
  local mixed = (seed ~ seed >> 30) * 0xBF58476D1CE4E5B9
  mixed = (mixed ~ mixed >> 27) * 0x94D049BB133111EB
  return ((mixed ~ mixed >> 31) >> 1) % n + 1, seed
end
```

- `moves` dá a ponta da esquerda antes da direita. Com a mesa vazia, o lado é `"right"`, e na primeira rodada só vem o duplo seis.
- `play` vira a pedra para encaixar, anota em `passed[jogador]` os números em que ele passou, sem repetir, e aos quatro passes seguidos tranca a rodada.
- `result.player` é quem bateu, ou, no trancado, quem sai na rodada seguinte. No empate não há `player` nem `side`. `result.pips` tem a soma da mão de cada jogador, também em dupla.

## 2. A máquina

Em `regras/machine.lua`, que devolve uma função: recebe as regras e devolve a máquina. Ela só vê o que `view` mostra: `hand`, `line`, `counts`, `passed`, `score`, `mode`, `target`, `round`, `turn`, `starter`, `passes` e `player`.

- **Nível 1:** sorteia uma das jogadas.
- **Nível 2:** dá a cada jogada a soma dos pontos da pedra, mais 5 se é carroça, mais 1 por outra pedra da mão que tenha um dos números dela. Joga a maior; iguais, a primeira.
- **Nível 3:** reparte as pedras que não vê entre os outros, na quantidade que cada um tem e sem dar a ninguém número em que passou. Começa pelas que têm menos donos possíveis, e dá mais chance a quem tem mais
  lugar. Joga cada jogada até o fim da rodada, todos no nível 2, e soma os pontos que o lado dele ganha ou perde. Repete `800 // (jogadas × pedras que faltam jogar)` vezes, pelo menos uma. Entre as melhores, desempata pelo nível 2.
- Com uma jogada só, ela sai direto, e a semente não muda. A conta é por número de pedras, e não por tempo: assim a partida se repete.

## 3. Os testes das regras

Em `testes/`: dar, encaixar, recusar, passar, as quatro batidas, trancar e empatar, a visão, as sementes, e partidas inteiras em que toda pedra aparece uma vez. O mais importante troca as pedras escondidas e cobra a mesma decisão. Outro
mede a vez mais cara: no máximo 800 mil instruções. Em teste comprido, `coroutine.yield()` a cada volta: o teto de instruções recomeça. Rode `build/nucleo/testar demos/domino`.

## 4. O resto da pasta

```
python3 ferramentas/novo.py "Dominó" --demo mesa --em demos
```

A pasta já existe, com as regras: entra só o que falta. `comum/` não se muda. Do jogo do molde, tire:

- `arte/palito.png` e os sons `peca.wav` e `voltar.wav`, com a ficha de cada um em `fichas.toml`, e as dez peças `[palito-…]` de `cenas/menu.cena.toml`;
- dos dois idiomas, `nova.maquina`, `nova.pessoa`, `nova.comeca`, `nova.voce`, `nova.outro`, `jogo.vez_voce`, `jogo.vez_maquina`, `jogo.vez_um`, `jogo.vez_dois`, `jogo.pontos_maquina`, `jogo.pontos_pessoa`, `jogo.desfazer`,
  `fim.ganhou`, `fim.perdeu`, `fim.ganhou_um` e `fim.ganhou_dois`. Os outros ficam, e `menu.nome` é "Dominó", ou "Dominoes".

Já aqui o menu abre; a partida, só depois do passo 9.

## 5. O caminho das pedras

`caminho.lugares(mesa, esquerda, cabe)`, em `scripts/caminho.lua`, devolve uma lista de `{x, y, giro}`, com o meio da mesa no zero, o lado curto da pedra e, em cada ponta, o lugar da marca
em que se toca. `esquerda` é quantas pedras entraram pela esquerda, e `cabe`, o espaço. Também não tem tela, e o teste está em `testes/caminho.lua`.

Partindo do meio, um braço cuida das pedras da direita e desce; o da esquerda é o mesmo girado meia volta. Cada pedra tenta seguir em frente, a carroça atravessada, e só depois virar. Não se vira numa
carroça, nem ao lado dela, nem duas vezes seguidas. Quando adiante uma carroça fica sem jeito, volta-se à pedra mais perto que pode mudar. Se não cabe, tenta-se de novo com a pedra 2 pontos menor,
de 46 até 32; dali em diante se aceita virar logo depois de uma carroça deitada, o que sempre tem jeito. O teste joga mil rodadas e cobra que nenhuma pedra saia do espaço nem fique em cima de outra.

O espaço vem de `scripts/arranjo.lua`, conforme a janela: 466 por 422 pontos na de 640 por 360, e mais largo nas outras. Na larga, quem está dos lados vai para a beira; na pequena, fica entre as caixas de `placar`.

Os outros três ficam em volta, na ordem da vez: a primeira à direita, o parceiro em frente e o terceiro à esquerda.

## 6. A arte

Em `arte/pintar.py`. Uma folha tem as 28 pedras, com o número maior na linha e o menor na coluna, e outra tem as mesmas, menores, para a mesa: assim nenhuma fica borrada.

| Imagem | O que é |
|---|---|
| `pedras.png` | 7 por 7 casas de 176 por 92: marfim, com sombra, e cada número numa cor escura |
| `pedras-da-mesa.png` | a mesma, a 0,6 do tamanho |
| `verso.png` | a pedra virada, azul, com um losango |
| `lugar-LETRA-LADO.png` | o retrato e o nome de Ana, Beto ou Caio, de aro amarelo para o seu lado e coral para o outro |
| `vez.png`, `passou.png` | o anel da vez, e o balão de quem passa |
| `ponta.png` | o sinal de mais, onde a pedra pode ir |
| `bordado.png` | uma faixa bordada, acima e abaixo da mesa: aparece só na janela em pé |
| `fundo.png`, `foco.png` | o pano verde, mais claro no meio, e um canto do foco |

Rode `python3 arte/pintar.py`.

## 7. As cenas

Nas duas, a câmera do molde e o bordado, em `y = -392` e `392`: fora do que se vê com a janela deitada. Na do menu há uma roda de 14 pedras em volta do quadro, que encaixam e não se repetem, de
158,4 por 82,8: 65, 54, 43 e 32 em cima, com `y = -272` e `x = -231, -77, 77, 231`; 21, 10 e 60 à direita, com `x = 270` e `y = -154, 0, 154`; 64, 42, 20 e 50 embaixo, da direita para a esquerda; 53, 31 e 61 à esquerda, de baixo para cima. O nome do jogo está em
`menu.nome`, nos dois idiomas; o de `projeto.toml` é o da janela e o da pasta das partidas.

## 8. O que a tela lê e chama

| Das regras, com `local regras = incluir("regras/rules.lua")` | |
|---|---|
| `new(modo, semente, semente_da_maquina)` | `"pairs"`, `"single"`, `"draw"` (x1 com monte) ou `"duel"` (x1 sem); as duas sementes vêm de `sortear`, uma chamada para cada |
| `moves(mao, mesa, rodada, monte)` | lista de `{tile = 63, side = "left"}` ou `"right"`; a que serve nas duas pontas vem duas vezes. Sem nenhuma, vem só `{draw = true}`, se há monte, ou `{pass = true}` |
| `play(estado, jogada)` | muda o estado; recusada, devolve `false` e o porquê |
| `view(estado, jogador)`, `next_round(estado)`, `ends(mesa)` | a visão, a rodada seguinte e os dois números das pontas |
| `side_of(modo, jogador)` | o lado: 1 ou 2 em dupla; o próprio jogador, sozinho |
| `machine.decide(visao, nivel, semente)` | a jogada e a semente seguinte, que se põe em `machine_seed` |

Do estado, a tela lê `mode`, `round`, `target`, `score`, `hands`, `line` (a mesa, da esquerda para a direita), `turn`, `phase` (`playing`, `round_over`, `match_over`), `winner`, `machine_seed` e `result`, com
`kind`, `player`, `side`, `points` e `pips`. O jogador 1 é a pessoa.

A semente não se escolhe na tela: `sortear(0, 1000000000000000)`, uma vez para as pedras e outra para a máquina.

Guarda-se `{jogo = {estado, esquerda, passes}, acabou, escolhas}`: `esquerda` conta as pedras que entraram pela esquerda, porque a mesa sozinha não diz onde está a primeira; `passes` é quem passou desde a última
jogada da pessoa. Guarda-se logo depois de cada `play`, antes de animar, e depois de `next_round`.

## 9. A tela do jogo

Em `scripts/jogo.lua`. Tudo cabe no quadrado de 720 pontos da câmera:

| O quê | Onde e de que tamanho | Ordem |
|---|---|---|
| os outros três, e o monte do x1 | onde disser `scripts/arranjo.lua`; o retrato de 64 por 74; as viradas de 52 por 27, a cada 19, e as do monte, a cada 12 | 10 |
| a mesa | em volta de `y = -57`; a pedra tem de 24 a 46 no lado curto, como disser `caminho.lugares` | 20 |
| a mão | `y = 262`, 12 acima se serve e mais 14 se foi escolhida; 84 por 168, a cada 87, e menor quando são muitas | 60 |
| o balão de quem passou | ao lado do disco | 90 |

A pedra da mesa usa a folha menor, e a da mão, a maior. Na mesa o número pode estar virado: gira-se 180 a mais quando o primeiro algarismo é o menor.

1. `comeco` recupera a partida ou cria uma com `escolhas`, e monta os três lugares. Com a mesa vazia, as pedras saem do meio, uma depois da outra: a primeira leva 0,3 segundo, e cada uma, 0,05 a mais. Depois chama `continua`.
2. `arruma(segundos)` lê o estado e põe cada pedra onde deve, andando até lá em 0,3 segundo. As que não servem escurecem.
3. `lugares` diz à mesa onde se pode tocar: a sua mão e, com uma pedra escolhida, as duas pontas, de 84. O foco vai para a primeira que serve.
4. `escolhe` joga a pedra, ou a levanta e espera a ponta. `joga` chama as regras, conta a da esquerda, guarda, toca e anima. A peça de uma pedra dos outros só nasce aqui, com o lugar da virada que ela era.
5. `continua`, depois que tudo para, decide: a conta da rodada, a máquina, o botão de passar ou a pessoa. É a mesma ao reabrir, e por isso se volta à mesma tela.
6. A máquina pensa por `mesa.pensa("maquina", {visao, nivel, semente}, funcao)`. A função global `maquina` só recebe isso.
7. `passo` chama `mesa.passo(segundos)` **sempre**, em todo passo, também na vez da máquina: é ela que lê o dedo e as teclas e chama o que espera. O que ela devolve vai para `escolhe`. Com uma pedra levantada, `voltar` a
   solta, e escolhê-la de novo também.
8. Quem passa bate na mesa: o balão aparece e some em 1,3 segundo, ou em 0,5 se foi você, e só então vem o seguinte.
9. `conta_da_rodada` escreve como acabou, o que sobrou e o placar, nas telas `rodada` e `fim`. As mãos dos outros se abrem com pedras de 31.
10. `acionou` atende `passar`, `proxima` e `seguir`. Faz tudo na hora: com uma tela que prende aberta, `passo` não roda. `proxima` chama `next_round`, guarda e abre a cena de novo.

**O que a mesa já faz.** A seta segurada anda de novo depois de 0,35 segundo, e daí a cada 0,12. A máquina não responde antes de 0,4 segundo. Enquanto algo anda ou a máquina pensa, o que se escolhe não entra em fila nenhuma: perde-se, e o
toque só apressa a animação. O que espera é o que o script pediu com `mesa.depois`, e roda quando tudo para. Não há desfazer, e por isso nada a cancelar.

**Não há função `pausa()` neste script.** Cada jogada já está guardada, e a pausa, de `comum/pausa.lua`, para tudo sozinha: **Esc**, **Start** e o botão `pausar` não pedem nada daqui. Os botões que `comum/` já atende estão em [docs/demos.md](../../docs/demos.md), em "Nomes de botão que o molde atende".

## 10. As telas e os textos

| Tela | O que tem |
|---|---|
| `nova` | as listas `modo` (em dupla, sozinho, x1 com monte e x1 sem) e `nivel`, que começa no médio. Os dois nomes vão em `menu.escolhas`, na cena do menu |
| `placar`, que não prende | três caixas de 325. Em cima à esquerda, `vez` e, menor, `aviso`, uma linha para cada um que passou ou comprou. Em cima à direita, `pontos` e, menor, `meta`. Embaixo à direita, `pausar` |
| `passe` | embaixo à direita: `motivo`, com os números que faltam, `passar`, que vira "comprar" quando há monte, e `pausar` |
| `rodada` | nos mesmos três cantos: como acabou e quanto vale; o que sobrou em cada mão, menor, e o placar; `proxima` e `pausar` |
| `fim` | "Vitória!" ou "Derrota", no tamanho de título; quem venceu; e, menor, como a última rodada acabou. Ao lado, o que sobrou e o placar. Embaixo, `de-novo` e `menu` |

Assim a mesa fica à vista com a janela deitada e em pé. `placar`, `passe`, `rodada` e `fim` têm `fundo = 0`. Antes de abrir `rodada` e `fim`, feche `placar`.

Em `passe` e `rodada`, `volta = "pausar"`: **Esc** pausa, e não avança. Ao seguir, o script escreve de novo os textos delas, porque na pausa se pode trocar o idioma. Os textos estão em
`idiomas/`, em português e em inglês. Os nomes dos três, Ana, Beto e Caio, são do script.

**Textos curtos.** Numa caixa de 325, o título leva umas oito letras, e a linha comum, umas dezesseis. Palavra que não cabe se parte: por isso o fim diz "Vitória!", e não "Vocês ganharam!". Escreva os dois idiomas com
`testes/textos.lua` ao lado, que mede tudo.

## 11. O som

De `arte/sons`, com a ficha de cada um em `fichas.toml`:

| Som | Quando |
|---|---|
| `embaralhar` | a cena abre com a mesa vazia |
| `pedra` | uma pedra vai à mesa, de qualquer um |
| `escolher` | você levanta uma pedra, ou a solta |
| `erro` | você escolhe uma que não serve |
| `passo-2` | alguém passa |
| `acerto`, `erro`, `aviso` | fim da rodada: o seu lado ganhou, perdeu, ou ninguém |
| `vitoria`, `derrota` | fim da partida, no lugar dos três de cima |
| `clique` | o botão `proxima`; nos outros, é `comum/` que o toca |

## 12. O teste da tela

Como se faz o motor de mentira está em [docs/demos.md](../../docs/demos.md), em "Testar a tela sem janela". O daqui é `testes/apoio/motor.lua`: cada `motor.abre()` roda o script do zero, como a cena, e a conta da máquina demora alguns passos. Com ele,
`testes/tela.lua` joga doze partidas ao acaso, pausa, sai e reabre em qualquer passo. De tempos em tempos deixa tudo parar e confere: cada pedra no lugar que `caminho` diz, nada atrás das caixas, e a tela que prende é a que o estado pede. Num laço comprido, `coroutine.yield()` a cada volta: o teto de instruções recomeça. Quebre uma vez de propósito: dê `jogo` à máquina no lugar de `regras.view`, e
veja-o cair.

`testes/textos.lua` põe em cada tela o texto mais comprido que ela pode mostrar, nos dois idiomas, e mede com `testes/apoio/letra.lua`, que tem a largura de cada letra da fonte do Ateliê, em milésimos da altura: a letra comum tem 30,
o título, 54, e a menor, 23. Cai se uma palavra não cabe na linha, se até quatro letras sobram na última, se o texto de um botão não cabe, se uma caixa do alto passa de 337 de altura, ou se uma chave não apareceu em tela nenhuma.

## 13. O percurso

Em `testes/percurso.txt`. A tecla de agir basta para jogar: o foco já cai no que serve. A semente é de `ferramentas/demo.py`, que abre o jogo com `--semente 7`: dela sai o que `sortear` responde, e a partida é sempre a mesma. Basta contar quantas vezes ela é apertada até o fim, com 330 passos
entre uma e outra, para as três máquinas jogarem. Rode `python3 ferramentas/conferir.py demo demos/domino --fotos FOTOS`, e de novo com `--tela 480x800` e `--tela 640x360`, e olhe todas. Nesses outros tamanhos o dedo só vale na mesa: veja "O percurso noutro tamanho de tela", em [docs/demos.md](../../docs/demos.md).

Cubra as duas telas do meio: em `rodada` e em `passe`, pause, siga, saia, reabra e continue. Mudou uma regra, a máquina ou a ordem dos sorteios? A partida é outra, e conta-se de novo.

## 14. Os dois documentos

Escreva o `README.md`, que diz como se joga, as regras e o que a linguagem precisou, e este `COMO-FOI-FEITO.md`: os do molde falam de outro jogo, e a conferência os recusa.
