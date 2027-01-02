# Formatos

Projeto de hoje abre amanhã. Cada arquivo de projeto que o Ateliê lê ou grava e a lista de ferramentas que ele dá a um agente têm uma **versão**: um
número inteiro, que só sobe quando uma mudança quebra o que já existe. Este guia diz onde está cada uma, o que quebra, o que se faz quando quebra e quem cobra.

## Onde está a versão

| Formato | O que é | No arquivo | No código | Hoje |
|---|---|---|---|---|
| cena | `.cena.toml`: [formato da cena](formato-da-cena.md) | `formato`, em `[cena]` | `Scene::Format`, em `atelie/scene.h` | 1 |
| contrato | `.ferramenta.toml`: [contrato de ferramenta](contrato-de-ferramenta.md) | `formato`, em `[ferramenta]` | `Tool::Format`, em `atelie/tool.h` | 1 |
| partida | `.partida.toml`: [salvar](salvar.md#o-arquivo) | `formato`, na segunda linha | `Saves::Format`, em `atelie/save.h` | 2 |
| material | `.material.toml`: [materiais](materiais.md#o-material) | `formato`, em `[material]` | `MaterialFile::Format`, em `atelie/material.h` | 1 |
| mapa | `.mapa.toml`: [mapa de azulejos](mapa-de-azulejos.md#o-arquivo) | `formato`, em `[mapa]` | `TileMap::Format`, em `atelie/tilemap.h` | 1 |
| quadros | `.quadros.toml`: [folha de quadros](animacao-em-quadros.md#o-arquivo) | `formato`, em `[folha]` | `FramesFormat`, em `atelie/frames_file.h` | 1 |
| personagem | `.personagem.toml`: [receita de personagem por partes](personagem-por-partes.md#a-receita) | `formato`, em `[personagem]` | `CharacterRecipe::Format`, em `atelie/character.h` | 1 |
| tipo | `.tipo.toml`: [tipo de ficha do jogo](fichas.md) | `formato`, em `[tipo]` | `Cards::Format`, em `atelie/cards.h` | 1 |
| fichas | `.fichas.toml`: [fichas do jogo](fichas.md) | `formato`, em `[fichas]` | `Cards::Format`: os dois arquivos sobem juntos | 1 |
| projeto | `projeto.toml`: [projeto 2D](projeto.md#a-pasta) | `formato`, em `[projeto]` | `Project::Format`, em `atelie/project.h` | 1 |
| extensao | `extensao.toml`: [extensão de um jogo](projeto.md#extensões) | `formato`, em `[extensao]` | `Extension::Format`, em `atelie/extension.h` | 1 |
| tela | `.tela.toml`: [telas do jogo](telas.md#o-arquivo) | `formato`, em `[tela]` | `GameScreen::Format`, em `atelie/screen.h` | 1 |
| idioma | `.idioma.toml`: [os textos do jogo num idioma](opcoes-e-idiomas.md#os-textos) | `formato`, em `[idioma]` | `Language::Format`, em `atelie/language.h` | 1 |
| evento | `.evento.toml`: [evento sem código](eventos.md#o-arquivo) | `formato`, em `[evento]` | `EventFile::Format`, em `atelie/event.h` | 1 |
| estado | `eventos/estado.toml`: [com o que o jogo começa](eventos.md#o-estado-do-jogo) | `formato`, em `[estado]` | `StateFile::Format`, em `atelie/event.h` | 1 |
| roteiro | `.eventos.toml`: [teste dos eventos](eventos.md#testar-um-evento) | `formato`, em `[teste]` | `EventTests::Format`, em `atelie/event.h` | 1 |
| opcoes | `opcoes.toml`: [o que a pessoa escolheu](opcoes-e-idiomas.md#onde-fica) | `formato`, em `[opcoes]` | `Settings::Format`, em `atelie/settings.h` | 1 |
| mcp | as ferramentas do [servidor MCP](mcp.md) | `_meta`, na resposta do `initialize` | `Mcp::Tools`, em `atelie/mcp.h` | 1 |

O Ateliê grava sempre na versão de hoje e lê dela para trás. Arquivo de uma versão **mais nova** é recusado por isso, com um motivo só, que diz até
onde este Ateliê lê. O resto do arquivo nem é conferido, porque pode ser novidade, e não defeito:

```
fase.cena.toml: linha 2, cena, formato: foi gravada por um Ateliê mais novo do que este, que lê até o formato 1
```

### No MCP

O servidor diz duas versões ao responder o `initialize`: a do Ateliê, em `serverInfo`, e a do conjunto de ferramentas, em `_meta`, na chave
`atelie/ferramentas`.

```json
{"protocolVersion": "2025-06-18", "serverInfo": {"name": "atelie", "version": "0.5.0"}, "_meta": {"atelie/ferramentas": 1}}
```

O protocolo só define nome, título e versão em `serverInfo`; `_meta` é o lugar que ele reserva para o que é de cada servidor. A versão do Ateliê muda
a cada versão publicada. A das ferramentas só muda quando uma chamada que funcionava deixa de funcionar: é por ela que um agente, ou quem o configurou,
sabe que o que escreveu ainda vale.

A versão do **protocolo** é outra, e não é nossa: o servidor fala `2025-06-18` e `2024-11-05`. A quem pede uma que ele não fala, também uma mais nova,
ele responde com a mais nova das dele, como o protocolo manda, e quem decide se segue é o agente.

## O que quebra

Quebra a mudança que faz um arquivo que abria deixar de abrir, ou abrir querendo dizer outra coisa:

- tirar um campo, ou mudar o nome dele;
- mudar o sentido de um campo: graus que viram radianos, z para cima que vira y para cima;
- apertar um limite: o nome em que cabiam 80 letras e passam a caber 40, o número que ia até um milhão e passa a ir até mil;
- exigir o que podia faltar, ou recusar o que era aceito;
- no MCP: tirar uma ferramenta ou um parâmetro, mudar o nome ou o tipo de um deles, apertar um limite, ou exigir um parâmetro novo.

Não quebra, e não pede versão nova:

- campo novo que pode faltar, com um padrão que dá o comportamento de antes;
- limite mais largo, e aceitar o que era recusado;
- mensagem de erro, comentário e a frase que explica uma ferramenta ou um parâmetro;
- no MCP: ferramenta nova, e parâmetro novo que pode faltar.

A regra promete o caminho de ontem para hoje, e não o contrário: um arquivo com um campo novo pode não abrir no Ateliê de antes, que não o conhece.

## Quando quebra

1. **Suba o número**, no código e na tabela de cima. O guia do formato passa a mostrar o novo e guarda uma parte para o antigo.
2. **O leitor continua lendo a versão anterior, por um conversor.** Ele lê o arquivo antigo e entrega o mesmo que entregaria se o arquivo fosse novo; ler
   não mexe no disco, e a gravação seguinte já sai na versão de hoje. O modelo é a [partida guardada](salvar.md#formato-antigo), que lê o formato 1 e o 2.
3. **O conversor tem teste, com um arquivo de verdade.** Os exemplos da versão anterior ficam onde estão, em `testes/formatos/NOME/N/`, e os do formato
   novo vão para `testes/formatos/NOME/N+1/`, cada um com o `.esperado` ao lado.
4. **Escreva a mudança** no `CHANGELOG.md` e em [decisoes.md](decisoes.md), com o motivo.

No MCP não há arquivo para converter. O conversor é o servidor continuar atendendo as chamadas de antes: o nome antigo vira apelido do novo, e o
parâmetro que saiu segue aceito. A prova é a conversa da versão anterior, guardada em `testes/formatos/mcp/N/`.

Não suba uma versão sem precisar: cada uma é um conversor a mais para manter.

## Quem cobra

O teste `formats`, em [testes/formatos/formats.cpp](../testes/formatos/formats.cpp). Ele roda sem janela e sem placa de vídeo, a cada validação.

```
testes/formatos/
  cena/1/patio.cena.toml               um arquivo da versão 1, com tudo o que ela aceita e os limites na beira
  cena/1/patio.cena.toml.esperado      o que o leitor de hoje entende dele, em texto
  contrato/1/…   partida/1/…   partida/2/…   material/1/…   mapa/1/…   quadros/1/…   personagem/1/…   tipo/1/…   fichas/1/…
  projeto/1/…   tela/1/…   idioma/1/…   opcoes/1/…
  mcp/1/conversa.txt                   uma chamada de cada ferramenta da primeira foto, com todos os parâmetros
  mcp/1/conversa.txt.esperado          a cena em que o servidor acaba
  mcp/ferramentas.txt                  a foto: cada ferramenta e cada parâmetro, com o que exige, o tipo e o limite
```

O leitor de hoje lê cada exemplo de cada versão, e o que ele entende tem de ser o que está no `.esperado`. Na cena, entra até por onde um ponto de cada
peça vai parar, para o sentido de `lugar.em`, `lugar.giro` e `lugar.escala` não mudar calado.

| O que se fez | O que o teste diz |
|---|---|
| tirou um campo, apertou um limite ou mudou um sentido, sem subir a versão | o leitor recusa o exemplo, ou não o entende mais como antes; mostra a linha, e manda desfazer ou subir a versão |
| subiu a versão e o leitor deixou de ler a anterior | falta o conversor |
| subiu a versão sem guardar um arquivo do formato novo | a versão nova não tem exemplo |
| apagou o exemplo de uma versão anterior | exemplo de versão anterior não se apaga |
| mudou o conversor, e ele dá outra coisa | o conversor não dá mais o que dava |
| tirou, renomeou ou apertou uma ferramenta ou um parâmetro do MCP | a linha da foto que saiu ou mudou, como era e como ficou |
| subiu a versão num lugar e esqueceu a tabela deste guia ou a foto | qual dos dois ficou para trás |

Campo novo com padrão passa sem mexer em nada: os exemplos continuam lidos como antes. Quem quiser que ele fique guardado acrescenta um exemplo à
versão de hoje.

O `.esperado` não se muda para o teste passar. O de uma versão anterior só muda no commit que sobe a versão, e só se o que o programa entende mudou
de forma, como um campo que trocou de nome: passa a ser o que o conversor dá.

### A foto do MCP

`mcp/ferramentas.txt` tem uma linha por ferramenta e uma por parâmetro, com o nome, se é obrigatório, o tipo e os limites, como o servidor os dá em
`tools/list`. A frase que explica fica de fora, e pode melhorar à vontade.

- **Linha que saiu ou mudou** reprova: é mudança que quebra.
- **Linha nova** também reprova, mas por outro motivo, e o conserto é de um minuto: ferramenta nova e parâmetro novo opcional não quebram nem pedem
  versão, só precisam entrar na foto, para passarem a ser guardados também. O teste mostra a linha a acrescentar.
- **Parâmetro novo e obrigatório** numa ferramenta que já existia quebra: quem já a chama passa a ser recusado.
- A foto não sabe se um limite ficou mais largo ou mais apertado. Se só alargou, troque a linha e diga isso no pedido de mudança.

A foto é das ferramentas do Ateliê. O [comando que o jogo ensina](comandos.md#um-comando-do-jogo) aparece na lista do servidor, mas a versão dele é
assunto do jogo.

### Pôr um exemplo, ou refazer a foto

Ponha o arquivo na pasta da versão e rode o teste: ele reprova, e mostra o que o leitor entende. Confira linha por linha se é isso que o arquivo quer
dizer, e só então grave ao lado, com `.esperado` no fim do nome.

```
ferramentas/pesado.py ferramentas/ctest.py build -R formats
build/testes/formatos/atelie_formats_test --foto     # a lista de agora, no texto da foto
```

## O que fica de fora

- **O [resumo](resumos.md)** tem versão, `"resumo": 1`, mas ninguém o converte: é refeito a partir do original.
- **A [arrumação dos painéis](paineis.md)** tem versão na primeira linha. A de outra versão não é convertida: vale a arrumação padrão.
- **O sentido dos campos que a cena só guarda.** A cena aceita qualquer `parte.campo`, e quem entende `malha.arquivo` ou `colisao.forma` é o motor e a
  física. Se um deles passar a ler o campo de outro jeito, este teste não vê: os exemplos só provam que o campo chega inteiro.
- **Os limites dos [comandos](comandos.md)** só entram pela foto do MCP, que os repete.
- **O [canal](programa-ao-lado.md#o-canal) do programa ao lado e o [bloco](peca-na-memoria.md#o-bloco) da peça** têm versão, mas não são arquivo
  guardado: só valem enquanto os dois programas estão abertos.
- **`resumo`, `medidas` e `foto`**, do [MCP](mcp.md#ver-e-medir), os comandos das [fichas](mcp.md#as-fichas-do-jogo) e os parâmetros `copiar.nome` e
  `ver.desde` chegaram depois da conversa de exemplo: estão na foto das ferramentas, e não nela. `gravar_fichas` não está nem na foto, porque só o
  programa do servidor o ensina, e só se o projeto tem fichas.
- **A partida do seu jogo.** O formato daqui é o do arquivo. O que os campos querem dizer é do jogo, que guarda a versão dele: veja [salvar](salvar.md#formato-antigo).
