# Movimentos e efeitos em 2D

A peça desliza, a carta vira, a tela escurece, treme e muda de tom, chove, sobe poeira e um golpe passa por cima da cena. Tudo se chama do
[script](scripts.md), numa linha, e cada efeito se desliga nas opções sem mudar o jogo. Por enquanto no Linux; conferir no celular é da tarefa 2.6.

![O golpe com poeira e tela que treme; a carta de lado; a chuva à noite; e a tela escurecendo](imagens/movimentos-e-efeitos.jpg)

```lua
function comeco()
  deslizar("heroi", {40, 0}, 0.3, "fim-suave", "chegou")
end

function chegou(peca)
  golpe{folha = "arte/corte.quadros.toml", onde = "inimigo"}
  tremer()
  poeira(peca)
end
```

Nos exemplos desta página, `heroi`, `inimigo` e `carta` são números de peças da cena. O teste `effects` roda cada um deles como está, e o
`game_effects_example`, o jogo inteiro do fim.

Num [projeto 2D](projeto.md) não há nada a ligar: o jogador já dá estas funções a todo script.

```
build/efeitos/efeitos                                 # um de cada, na janela, e uma lista para ligar e desligar
build/efeitos/efeitos --sem-janela foto.png           # guarda a foto
build/efeitos/efeitos --sem-janela --medir            # quanto cada um custa
```

Na janela, **W** e **S** escolhem um efeito, **Enter** o liga e desliga, **M** é o movimento reduzido, **P** apressa o que está andando e **R** volta ao
começo. O script é [efeitos.lua](../exemplos/efeitos/efeitos.lua). Toda a arte é feita por código; nada foi baixado.

## As funções

| Função | Argumentos | O que faz |
|---|---|---|
| `deslizar` | `peca`, `em` | leva a peça até `[x, y]`, a partir do pai dela |
| `rodar` | `peca`, `giro` | gira até um ângulo, em graus. Mais de 360 dá voltas |
| `crescer` | `peca`, `escala` | leva até um tamanho: um número, ou `{x, y}`. O menor é 0,001: para sumir, use `opacidade`. A peça espelhada continua espelhada |
| `colorir` | `peca`, `cor` | leva até uma cor, que multiplica a da imagem |
| `opacidade` | `peca`, `quanto` | de 0, some, a 1, aparece inteira |
| `virar` | `peca`, (`pedaco`), e por último (`arquivo`) | vira como uma carta: de lado, troca o pedaço da folha, ou a imagem |
| `escurecer` | `quanto`, e por último (`cor`) | cobre a tela: 1 tapa tudo, 0 volta a ver. Sem cor, é preto |
| `tom` | `cor` | multiplica a cor de toda a cena. `{1, 1, 1}` é o normal |
| `tremer` | (`forca`) | treme a câmera, em pontos da cena, cada vez menos |
| `chuva` | `quanto` | chove até mandar parar: 0 para, 1 é temporal |
| `poeira` | `onde`, (`quantas`), (`cor`) | levanta um pouco de poeira, em menos de um segundo |
| `golpe` | `folha`, `onde`, (`toca`), (`aviso`), (`depois`), (`escala`) | toca uma [animação em quadros](animacao-em-quadros.md) por cima da cena, uma vez. Ela precisa de `repete = false` |
| `cancelar_movimento` | (`movimento`) | para onde está, sem aviso, e cancela os que esperavam por ele. Sem dizer qual, todos |
| `apressar_movimento` | (`movimento`), (`vezes`) | acelera, e também os que esperam por ele. Sem `vezes`, acaba no próximo passo. Sem dizer qual, todos |

O quadro marcado na folha do golpe avisa com o evento `aviso`, e o nome do quadro vem junto: `function aviso(nome)`. É como os quadros de uma peça avisam.

Entre parênteses, o que pode faltar. `cor` é `{vermelho, verde, azul}`, de 0 a 1. `onde` é uma peça ou `{x, y}` na cena; o golpe acompanha a peça.

De `deslizar` a `chuva`, depois desses vêm sempre os mesmos quatro, que podem faltar:

| Argumento | O que é |
|---|---|
| `segundos` | quanto dura. Zero é já |
| `curva` | `reta`, `comeco-suave`, `fim-suave`, que é a de quem não diz, ou `mola`, que passa um pouco do ponto e volta |
| `aviso` | o nome do evento que os scripts recebem quando acaba. Se o movimento é de uma peça, ela vem junto |
| `depois` | o número do movimento que tem de acabar antes. Só vale um que já foi pedido |

Todas devolvem o número do movimento, menos `poeira`, `cancelar_movimento` e `apressar_movimento`.

O `girar` dos [comandos](comandos.md) vira a peça na hora; `rodar` a gira aos poucos. Assim também `mover` e `deslizar`, `escalar` e `crescer`.

## Juntos e em sequência

O que se pede junto anda junto. Com `depois`, um espera o outro, e parte de onde ele chegou. A sequência dura a soma dos tempos, sem perder nem um
passo entre um e outro.

```lua
function comeco()
  local sobe = deslizar{peca = "carta", em = {10, -40}, segundos = 0.2}
  virar{peca = "carta", pedaco = {16, 0, 16, 24}, depois = sobe}
  crescer{peca = "carta", escala = 1.2, segundos = 0.4, curva = "mola", depois = sobe, aviso = "mostrou"}
end

function mostrou(peca)
  dizer(peca .. " está à vista")
end
```

Dois movimentos no mesmo valor da mesma peça não brigam: fica o que foi pedido por último, mesmo que o outro estivesse esperando e comece depois. O
que perdeu só conta o tempo, para o aviso sair na hora.

**Cancelar uma virada** deixa a face que estava à vista: antes do meio, a de antes; depois do meio, a nova, na largura inteira. A virada mais antiga que
ela tinha vencido não recomeça.

`crescer` e `virar` não são o mesmo valor: um é dono do tamanho, e o outro só estreita e alarga a carta no tamanho em que ela estiver. Mudar
`lugar.escala` no meio de uma virada também vale.

Para pular uma animação com um toque, `apressar_movimento()`: tudo chega ao fim no próximo passo, com todos os avisos.

## A tela

```lua
local noite

function comeco()
  noite = tom({0.35, 0.4, 0.8}, 2)                          -- azul e mais escuro
  chuva(0.6, 3)
  escurecer{quanto = 1, segundos = 0.5, depois = noite, aviso = "escuro"}
end

function escuro()                                          -- aqui um jogo trocaria de cena
  chuva(0, 0)
  tom({1, 1, 1}, 0)
  escurecer(0, 0.5)
end
```

Uma cena nova começa clara, sem chuva e sem tom; só quem sai com a tela coberta chega com ela coberta. Para ela abrir aos poucos, o script dela pede, no começo:

```lua
function comeco()
  local fechado = escurecer(1, 0)
  escurecer{quanto = 0, segundos = 0.5, depois = fechado}
end
```

O que se pede já, com zero segundos, está na tela desde o primeiro quadro, mesmo que um menu segure o jogo. Entre uma cena e outra, o escuro fica até o
primeiro passo. Não há um clarão em nenhum dos dois casos. As telas do projeto se desenham por cima do escuro.

**Com uma tela que prende**, o jogo para, mas o escuro e o tom vão até o fim do movimento que vale, em até um quarto de segundo. Vale o que já acabou, o que está
andando ou o que começaria no passo seguinte. Por isso a cena de um menu pode abrir aos poucos, e a pausa no meio de um escurecer fica com o preto atrás. O pedido na
fila, com `depois`, espera a vez dele. Entre vários, ganha o último pedido. Ao fechar a tela, nada volta atrás: o que se vê fica onde está até a cena chegar
ali, também se o jogo pede de novo a mesma coisa. Com `cancelar_movimento`, a tela volta aos poucos ao valor em que a cena está.

Os avisos esperam o jogo andar.

- **O tom** só multiplica: escurece e colore. Ele não clareia nem deixa em preto e branco. Para clarear, `escurecer{quanto = 0.3, cor = {1, 1, 1}}`.
- **O que treme** é a câmera. Camada com paralaxe 0, como o céu, fica parada. Na beira do mapa pode aparecer o que há além dele, também com `camera.limite`.
- **As camadas** dos efeitos se chamam `#efeitos` e `#escuro`, e ficam na frente de todas. O `#` é reservado: nem peça nem camada de mapa o tem.
- **O tom não alcança o golpe**, que brilha por cima, nem as letras e menus que o pincel desenha depois.

## Um jogo inteiro

Uma carta que vira e cresce ao tocar, uma moeda que some e solta poeira, e uma porta que escurece a tela para trocar de cena. São os scripts todos:

![A carta de lado, no meio da virada; a moeda que some com a poeira; a tela escurecendo; e a outra cena abrindo](imagens/efeitos-no-jogo.jpg)

```
python3 exemplos/efeitos/criar.py ~/carta-e-moeda    # cria o jogo, com a arte pintada por código
build/jogador/jogador ~/carta-e-moeda                # toque na carta, na moeda e na porta, ou use E, D e Backspace
```

```lua
-- scripts/carta.lua
local eu, aberta = nil, false
local costas, frente = {0, 0, 32, 48}, {32, 0, 32, 48}     -- os dois pedaços da folha

function comeco(quem) eu = quem end

local function vira()
  aberta = not aberta
  virar(eu, aberta and frente or costas, 0.4)
  crescer(eu, aberta and 1.5 or 1, 0.4, "mola")
end

function toque() vira() end
function passo() if apertou("agir") then vira() end end
```

```lua
-- scripts/moeda.lua
local eu, tem = nil, true

function comeco(quem) eu = quem end

local function pega()
  if not tem then return end
  tem = false
  poeira(eu, 16)
  deslizar(eu, {10, -20}, 0.3)
  opacidade(eu, 0, 0.3, "reta", "moeda_sumiu")             -- o aviso leva o número da peça
end

function toque() pega() end
function passo() if apertou("direita") then pega() end end
function moeda_sumiu(peca) apagar(peca) end
```

```lua
-- scripts/saida.lua
local eu, saindo = nil, false

function comeco(quem) eu = quem end

local function sai()
  if saindo then return end
  saindo = true
  escurecer{quanto = 1, segundos = 0.4, aviso = "escuro"}
end

function toque() sai() end
function passo() if apertou("voltar") then sai() end end
function escuro() abrir(ler(eu, "destino.cena")) end        -- só troca de cena com a tela tapada
```

```lua
-- scripts/clarear.lua
function comeco()
  local fechado = escurecer(1, 0)
  escurecer{quanto = 0, segundos = 0.5, depois = fechado}
end
```

A carta, a moeda e a porta têm cada uma o seu script, e `clarear.lua` é o das duas cenas, em `[cena]`. A outra cena de cada porta está num campo dela,
`destino.cena`: o [arquivo](../exemplos/efeitos/jogo/cenas/mesa.cena.toml).

## Com a física

A peça com `corpo.tipo` tem dois donos: o movimento escreve o lugar dela antes dos scripts, e a física anda depois deles, a partir dali.

| No corpo | `deslizar` | `rodar` |
|---|---|---|
| `"parado"` | muda de lugar, sem empurrar quem encontra | gira, sem empurrar |
| `"levado"` | vai e empurra quem encontra: é o certo para elevador e porta. Se são mais de dois metros num passo, como pode ser com o efeito desligado, aparece lá, sem empurrar | o mesmo |
| `"solto"` | vai pelo caminho, também através de parede, mas o peso continua a contar: no fim, ele cai já com velocidade | a cada passo volta ao ângulo do movimento, e as quinas o levantam do chão: ele ouve `largou` e depois `encostou` |
| `"personagem"` | vai, também através de parede, e perde a velocidade a cada passo | o corpo dele não gira; só a imagem |

- **`crescer` muda o corpo junto**, e `virar` também, até um piso: o lado que estreita não passa de 10 cm, ou do que já tinha, se for menos. Assim quem vira
  andando não perde velocidade nem solta o chão; mas de lado a carta é estreita, e quem estava em cima dela cai.
- **Com o efeito desligado**, `deslizar` chega de um passo para o outro e não encosta em quem está no caminho. Se encostar importa, não dependa dele. Veja
  [a física na cena](fisica-na-cena.md).
- **Para só enfeitar**, ponha a imagem numa peça filha, sem corpo, e mova a filha. O corpo fica quieto, e o jogo não muda com o efeito desligado.
- **Os outros** não tocam no corpo: cor, opacidade, tela, chuva, poeira e golpe são só imagem. `tremer` balança a câmera, e não o mundo.

## Desligar

Cada efeito tem uma chave, com o nome da função do script. Desligado, **o jogo continua igual**: o valor final chega no próximo passo e o aviso sai do
mesmo jeito, com os avisos dos quadros do golpe na mesma ordem. Chuva, poeira, tremor e golpe não aparecem. Dá para mudar no meio de um movimento.

| Chave | No movimento reduzido |
|---|---|
| `deslizar`, `rodar`, `crescer`, `virar` | chegam logo |
| `tremer`, `chuva`, `poeira` | não aparecem |
| `colorir`, `opacidade`, `escurecer`, `tom`, `golpe` | continuam: aparecem e somem, mas não andam |

No jogador, cada chave é um campo, `efeitos.` e o nome, como `efeitos.chuva`, e o movimento reduzido é `efeitos.reduzido`. Os efeitos
começam ligados, e ele, desligado. A [tela de Opções](opcoes-e-idiomas.md) as mostra na aba **Efeitos**, no idioma do jogo, e guarda a escolha, que vale na hora. No
script, `mudar_opcao("efeitos.chuva", false)` faz o mesmo.

O **movimento reduzido** é para quem passa mal com a tela que anda.

**A tela nunca pisca forte e rápido.** Por mais que o script peça, e mesmo com o efeito desligado, o escuro e o tom levam pelo menos um quarto de segundo
para ir de um extremo ao outro: no máximo duas piscadas por segundo. Só o primeiro passo de uma cena não espera, e
isso no máximo uma vez a cada meio segundo. A folha de quadros de um golpe é de quem a
desenha: evite quadros que alternem claro e escuro na tela toda.

## No programa

Isto é para um programa seu. No jogador, quem faz é o módulo [game_effects.h](../jogador/include/atelie/game_effects.h): ele oferece as chaves de
`options()` às opções do jogo, e segue o que a pessoa escolhe.

```cpp
#include "atelie/effects.h"                                       // no CMake: atelie::script

Effects effects;                                                  // ou Effects(semente)
effects.strips = [&](const std::string& file) { return Effects::Strip{&sheet_of(file), image_of(file)}; };  // as folhas dos golpes
int art = on_gpu.add(Effects::picture(), Filter::Linear);         // em open()

effects.start(editor);                                            // a cada cena que abre; se é de outro jogo, effects.forget() antes
auto list = script_functions(editor);
effects.offer(list);                                              // as funções desta página
auto script = lua_script(list);

for (const auto& n : effects.before(1 / 60.f)) script->send(n.event, n.with);  // a cada passo do jogo: antes dos scripts
script->send(Script::Step, {1 / 60.f});
effects.after(1 / 60.f);                                          // e depois deles
// no quadro em que o jogo espera, em vez dos três: effects.idle(1 / 60.f);

effects.aim(camera);                                              // a cada quadro: treme a câmera, antes de montar a lista
effects.draw(sprites, camera, width(), height(), art);            // com a lista montada, antes de sprites.arrange
```

Para as opções, `effects.switches` é a lista: de cada uma, `name`, `about`, que é o texto para mostrar, e `on`. `effects.turn("chuva", false)` faz o mesmo
pelo nome, e `effects.reduced` é o movimento reduzido. Quem guarda a escolha é o jogo.

- **Passo fixo.** Dê sempre o mesmo tempo a `before` e `after`. Assim o mesmo jogo dá a mesma imagem, em qualquer tela.
- **Sorteio próprio.** A chuva, a poeira e o tremor usam uma semente daqui, e recomeçam a cada cena. O `math.random` do script não muda por causa deles.
- **Os avisos vão para todos os scripts** da cena. Cada um atende o evento que conhece.
- **Passa pelos comandos.** O movimento muda a peça pelo `mudar` do editor, com os limites dos campos. Num jogo rodando, ponha `editor.keep = 1`: não há
  por que guardar cada passo para desfazer.
- **Peça apagada no meio** não é erro: o tempo segue, e o aviso sai na hora de sempre.

Os campos que eles mudam são `lugar.em`, `lugar.giro`, `lugar.escala`, `imagem.opacidade`, `imagem.cor`, `imagem.pedaco` e `imagem.arquivo`. Mostrar a peça
com eles é de quem desenha a cena.

## Tetos

Mil movimentos ao mesmo tempo; o seguinte é recusado, com erro no script. 512 pedacinhos de poeira; o que passar não nasce. Duas mil gotas; numa tela em
que caberiam mais, elas crescem e ficam mais espaçadas.

## Quanto custa

Medido em 01/01/2027, só no processador, um Ryzen 7 5700G, em 1920 × 1080, com outros programas abertos. É o que o efeito soma à mesma cena sem ele, no
menor tempo de cem quadros. **O tempo na placa de vídeo ainda está por medir:** `build/efeitos/efeitos --sem-janela --medir` o diz na última coluna.

| Efeito | No passo, no processador | A desenhar, no processador |
|---|---|---|
| `deslizar`, cem peças | 0,13 ms | menos de 0,01 ms |
| `rodar`, cem peças | 0,14 ms | menos de 0,01 ms |
| `crescer`, cem peças | 0,14 ms | menos de 0,01 ms |
| `colorir`, cem peças | 0,14 ms | menos de 0,01 ms |
| `opacidade`, cem peças | 0,14 ms | menos de 0,01 ms |
| `virar`, cem cartas | 0,15 ms | menos de 0,01 ms |
| `escurecer` | menos de 0,01 ms | menos de 0,01 ms |
| `tom` | menos de 0,01 ms | menos de 0,01 ms |
| `tremer` | menos de 0,01 ms | menos de 0,01 ms |
| `chuva`, no máximo | menos de 0,01 ms | 0,05 ms |
| `poeira`, no teto | menos de 0,01 ms | 0,02 ms |
| `golpe`, dez ou mais juntos | menos de 0,01 ms | menos de 0,01 ms |

O `tom` passa por cada imagem da lista: custa mais quanto mais imagens a cena tem. A cena medida tem perto de trinta. Em
dez mil imagens são 0,01 ms por quadro, no processador, medidos em 01/01/2027 pelo teste `effects`.

**O teto: 1 ms por efeito**, somando o passo, o desenho e a placa de vídeo. O teste `effects_photos` mede e reprova acima disso.

## Testes

| Teste | O que confere | Precisa de |
|---|---|---|
| `effects` | só com números: o valor no tempo, a sequência, os avisos, cancelar e apressar, a peça apagada no meio, cada efeito desligado com o mesmo fim, a tela que não pisca, os tetos, a mesma semente, os erros e os exemplos desta página | nada |
| `effects_drawn` | na foto, ponto por ponto: o escuro, o tom, o tremor, o quadro do golpe; chuva e poeira aparecem e somem; desligado, a foto é a de antes | placa de vídeo |
| `game_effects` | no jogador: os avisos, a câmera que treme com o mapa inteiro à vista, o golpe, o escuro entre duas cenas, `imagem.cor`, as chaves e os erros | nada |
| `game_effects_example` | o jogo desta página, com os scripts como estão aqui, pelo dedo e pelas teclas, com os efeitos ligados e desligados | nada |
| `game_effects_photos` | as fotos dele: iguais em duas voltas e na janela, e a tela toda preta na troca de cena | placa de vídeo, ou a imitada, e `Xvfb` |
| `effects_photos` | o exemplo sai igual em duas voltas e na janela; cada efeito aparece na foto dele, some desligado e cabe no teto de tempo | placa de vídeo e `Xvfb` |

## Cuidados

- **Laço movido por aviso.** Um script que, a cada aviso, pede o movimento seguinte anda um passo por vez com o efeito desligado: ida e volta viram um
  pisca-pisca da peça, sessenta vezes por segundo. Para o que se repete sem fim, conte o tempo em `passo`.
- **Pedido feito de dentro de um aviso.** Com o efeito desligado os avisos saem antes, e o pedido pode chegar em outra ordem. Como fica o último, o fim
  pode mudar: peça na ordem certa com `depois`, ou não mexa no mesmo valor em dois lugares.
- **Guardar a partida no meio de uma virada** guarda a carta fina, como ela está. Guarde depois do aviso, ou chame `apressar_movimento()` e espere um passo.
- **Peça com `quadros.arquivo`** mostra o quadro da animação dela: `virar` a estreita e alarga, mas não troca a imagem.

## O que ainda não faz

- **Celular:** nada disto foi medido no Android.
- **Outro clima:** neve, folhas e vento. A chuva cai sempre para o mesmo lado.
- **Movimento por um caminho** de vários pontos: faça uma sequência com `depois`.
- **Cena 3D:** os movimentos de peça são só para a cena 2D.
