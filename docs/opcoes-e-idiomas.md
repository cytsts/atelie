# Opções e idiomas

Todo jogo do [jogador](projeto.md) já tem uma tela de Opções: imagem, som, teclas e idioma. O que a pessoa muda vale na hora, e fica guardado na pasta dela.
Os textos do jogo ficam num arquivo por idioma, e a tela e o script os pedem pela chave.

![O menu do exemplo, a tela de Opções na aba das teclas e a mesma tela em inglês](imagens/opcoes.jpg)

```
build/jogador/jogador exemplos/idiomas             # o exemplo deste guia: três textos em dois idiomas
build/nucleo/idiomas exemplos/idiomas              # diz que tradução falta
```

## A tela de Opções

Uma chamada do script a abre por cima do que houver: `abrir_opcoes()`.

| Aba | O que há |
|---|---|
| Imagem | tela cheia, sincronia com a tela e o [nível](qualidade.md): leve, médio ou alto |
| Som | volume geral, da música e dos efeitos |
| Teclas | a tecla e o botão do controle de cada ação, e **Voltar ao padrão** |
| Efeitos | **Menos movimento**, e cada um dos [movimentos e efeitos](movimentos-e-efeitos.md#desligar); e o que outro módulo do jogo puser |
| Idioma | os que o jogo tem; com menos de dois, a aba não aparece |

**Trocar uma tecla.** Acione o botão dela e aperte a nova. **Esc**, um clique ou o outro aparelho desistem. **Esc**, **F11** e o **Start** não se podem
escolher. Se a mesma tecla fica em duas ações, a tela avisa quais, e deixa: há jogo em que isso serve. A tecla nova toma o lugar da principal; as
setas e o **Enter** continuam valendo nas ações deles, menos a que for dada a outra.

**F11** e a opção de tela cheia são a mesma coisa, e andam juntas. `--nivel` vale mais que o nível guardado, e não o muda.

### A tela do seu jogo

Ponha `telas/opcoes.tela.toml` no projeto, e ela toma o lugar da pronta. Cada coisa que tem o nome de uma opção, com `-` no lugar do ponto, mostra e muda
essa opção. Ponha só as que quiser:

```toml
[tela]
formato = 1
volta = "voltar"

[quadro]
tipo = "caixa"

[som-geral]
tipo = "deslizante"
em = "quadro"
texto = "@opcoes.geral"
passo = 10

[teclas-pular]
tipo = "botao"
em = "quadro"

[teclas-aviso]
tipo = "texto"
em = "quadro"

[idioma-atual]
tipo = "lista"
em = "quadro"
linhas = 2

[voltar]
tipo = "botao"
em = "quadro"
texto = "@opcoes.voltar"
```

| Opção | Na tela | Tipo | Valor |
|---|---|---|---|
| `video.cheia` | `video-cheia` | `ligar` | `true` ou `false`; começa em `false` |
| `video.sincronia` | `video-sincronia` | `ligar` | começa em `true` |
| `video.nivel` | `video-nivel` | `lista` | `celular`, `medio` ou `alto`; vazio, o que a placa pede |
| `som.geral`, `som.musica`, `som.efeitos` | `som-geral`, `som-musica`, `som-efeitos` | `deslizante` | de 0 a 100; começam em 100 |
| `teclas.pular`, e uma para cada ação | `teclas-pular` | `botao` | como `K_SPACE` |
| `botoes.pular`, e uma para cada ação | `botoes-pular` | `botao` | como `GPAD_A` |
| `efeitos.reduzido`, e um para cada efeito, como `efeitos.chuva` | `efeitos-reduzido` | `ligar` | `reduzido` começa em `false`, e os outros, em `true` |
| `idioma.atual` | `idioma-atual` | `lista` | o código, como `en`; vazio, o do computador |

E três que não são opção: `voltar` fecha, `teclas-padrao` desfaz as trocas de tecla, e `teclas-aviso`, um `texto`, diz qual se repete. O que tiver outro nome
avisa o script, com `acionou`, como em qualquer tela. Vale também para o que o script puser na tela pronta, com `por_na_tela` e `tela = "opcoes"`.

## Os textos

Um arquivo por idioma, em `idiomas/`, com o código dele no nome. Cada texto tem uma chave, `parte.nome`:

`idiomas/pt-BR.idioma.toml`

```toml
[idioma]
formato = 1
nome = "Português do Brasil"
jogo.nome = "A ilha dos limões"
jogo.colher = "Colher um limão"
jogo.total = "{1}, você já tem {2} limões."
```

`idiomas/en.idioma.toml`

```toml
[idioma]
formato = 1
nome = "English"
jogo.nome = "Lemon Island"
jogo.colher = "Pick a lemon"
jogo.total = "You have {2} lemons, {1}."
```

Cada arquivo tem até 4 MB. `formato` e `nome` são obrigatórios; `nome` é como o idioma se chama nele mesmo. `{1}` a `{9}` são os lugares do que muda, e cada idioma os põe na ordem dele.

**Na tela**, o texto que começa com `@` é uma chave. O que entra nos lugares vem depois, separado por `|`:

`telas/inicio.tela.toml`

```toml
[tela]
formato = 1

[quadro]
tipo = "caixa"
largura = 760

[nome]
tipo = "texto"
em = "quadro"
texto = "@jogo.nome"
tamanho = "titulo"

[total]
tipo = "texto"
em = "quadro"
texto = "@jogo.total|Ana|0"

[colher]
tipo = "botao"
em = "quadro"
texto = "@jogo.colher"

[opcoes]
tipo = "botao"
em = "quadro"
texto = "@opcoes.titulo"
```

**No script**, é a mesma coisa:

`scripts/limoes.lua`

```lua
-- SPDX-License-Identifier: MIT
local limoes = 0

function comeco()
  abrir_tela("inicio")
end

function acionou(nome)
  if nome == "colher" then
    limoes = limoes + 1
    mudar_na_tela("total", "texto", "@jogo.total|Ana|" .. limoes)
    dizer(texto("jogo.total", "Ana", limoes))
  elseif nome == "opcoes" then
    abrir_opcoes()
  end
end
```

Prefira `"@chave|um|dois"` ao pôr um texto na tela: quando a pessoa troca o idioma, ele muda sozinho, com a tela aberta. O que vem de `texto()` já é
uma frase pronta, e fica como estava. Um texto que começa mesmo com arroba se escreve `@@`. Um nome digitado pela pessoa pode ter `|`: troque-o antes.

| Função | O que faz |
|---|---|
| `abrir_opcoes()` | abre a tela de Opções |
| `opcao(nome)` | devolve o valor de uma opção, como `opcao("som.geral")` |
| `mudar_opcao(nome, valor)` | muda, aplica e guarda, como se a pessoa a tivesse escolhido |
| `texto(chave, um, dois, tres, quatro)` | devolve o texto no idioma de agora, com até quatro coisas nos lugares. Número sai como o idioma o escreve: `2,5` ou `2.5` |

### Que idioma aparece

1. O que a pessoa escolheu.
2. Se ela não escolheu, o do computador, de `LC_ALL`, `LC_MESSAGES` ou `LANG`. `en-US` serve-se de `en`, e `pt-PT`, de `pt-BR`.
3. Se o jogo não tem esse, o **de base**: `idioma.base` no `projeto.toml`, ou `pt-BR` se ele não diz.

Texto que falta num idioma aparece no de base. Chave que não existe em nenhum aparece como está escrita na tela, e em `texto()` é erro do script, com a linha.

### O que falta traduzir

```
$ build/nucleo/idiomas meu-jogo
idiomas/en.idioma.toml: falta jogo.total, que em pt-BR é "{1}, você já tem {2} limões."
```

A conferência sai com erro se um idioma não tem uma chave do de base, tem uma a mais, ou usa outros lugares; e se uma tela ou um script pede uma chave que não
há. A chave que o script monta aos pedaços, como `"@fase." .. n`, ela não vê. O teste `languages` a roda no exemplo: ponha o seu jogo no teste dele.

### Os textos da tela de Opções

O Ateliê os traz em português do Brasil e em inglês. Em outro idioma, o jogo escreve os dele no mesmo arquivo; e em qualquer um troca o que quiser, com
a mesma chave. A conferência diz quantos faltam. Uma tecla sem nome aqui, como **F5**, aparece com o nome do motor.

```toml
opcoes.titulo = "Opções"
opcoes.voltar = "Voltar"
opcoes.video = "Imagem"
opcoes.som = "Som"
opcoes.teclas = "Teclas"
opcoes.efeitos = "Efeitos"
opcoes.idioma = "Idioma"
opcoes.cheia = "Tela cheia"
opcoes.sincronia = "Sincronia com a tela"
opcoes.nivel = "Qualidade da imagem"
opcoes.geral = "Volume geral"
opcoes.musica = "Música"
opcoes.sons = "Efeitos"
opcoes.aperte = "Aperte a nova"
opcoes.padrao = "Voltar ao padrão"
opcoes.repetida = "{1} está em duas ações: {2} e {3}."
efeitos.reduzido = "Menos movimento"
efeitos.reduzido_sobre = "O que anda, gira ou treme chega logo. Para quem enjoa com isso."
efeitos.deslizar = "Peças que deslizam"
efeitos.rodar = "Peças que giram"
efeitos.crescer = "Peças que mudam de tamanho"
efeitos.colorir = "Peças que mudam de cor"
efeitos.opacidade = "Peças que aparecem e somem aos poucos"
efeitos.virar = "Cartas que viram"
efeitos.escurecer = "Tela que escurece aos poucos"
efeitos.tom = "Cena que muda de tom aos poucos"
efeitos.tremer = "Tela que treme"
efeitos.chuva = "Chuva"
efeitos.poeira = "Poeira"
efeitos.golpe = "Animação de golpe"
nivel.celular = "Leve"
nivel.medio = "Médio"
nivel.alto = "Alto"
acao.esquerda = "Esquerda"
acao.direita = "Direita"
acao.cima = "Cima"
acao.baixo = "Baixo"
acao.pular = "Pular"
acao.agir = "Agir"
acao.voltar = "Voltar"
tecla.space = "Espaço"
tecla.enter = "Enter"
tecla.backspace = "Backspace"
tecla.tab = "Tab"
tecla.leftarrow = "Seta esquerda"
tecla.rightarrow = "Seta direita"
tecla.uparrow = "Seta para cima"
tecla.downarrow = "Seta para baixo"
tecla.lshift = "Shift esquerdo"
tecla.rshift = "Shift direito"
tecla.lctrl = "Ctrl esquerdo"
tecla.rctrl = "Ctrl direito"
tecla.lalt = "Alt esquerdo"
tecla.ralt = "Alt direito"
tecla.del = "Delete"
tecla.ins = "Insert"
tecla.pgup = "Página acima"
tecla.pgdn = "Página abaixo"
tecla.minus = "-"
tecla.equal = "="
tecla.leftbracket = "["
tecla.rightbracket = "]"
tecla.semicolon = ";"
tecla.apostrophe = "'"
tecla.grave = "`"
tecla.backslash = "\\"
tecla.comma = ","
tecla.period = "."
tecla.slash = "/"
numero.virgula = ","
botao.up = "Direcional para cima"
botao.down = "Direcional para baixo"
botao.left = "Direcional esquerdo"
botao.right = "Direcional direito"
botao.back = "Select"
botao.l3 = "Alavanca esquerda"
botao.r3 = "Alavanca direita"
conversa.certo = "Certo"
conversa.letras = "Fala letra a letra"
conversa.letras_sobre = "Desligado, a fala aparece inteira de uma vez."
loja.titulo = "Loja"
loja.comprar = "Comprar"
loja.vender = "Vender"
loja.sair = "Sair"
loja.dinheiro = "Dinheiro: {1}"
loja.linha = "{1}: {2} · tem {3}"
loja.de_novo = "{1} Escolha de novo para levar."
loja.de_novo_vende = "{1} Escolha de novo para vender."
loja.comprou = "Levou: {1}."
loja.vendeu = "Vendeu: {1}."
loja.caro = "O dinheiro não dá."
loja.cheio = "Não cabe mais um."
loja.nada = "Não há nada para vender."
provas.procura = "Procurar: {1} · {2} de {3}"
provas.chaves = "Chaves"
provas.variaveis = "Variáveis"
provas.eventos = "Eventos"
provas.sair = "Voltar ao jogo"
provas.ligada = "ligada"
provas.desligada = "desligada"
provas.numero = "{1}: {2}. Novo número: {3}"
provas.numero_errado = "{1} não é um número."
provas.mudou = "{1}: {2}. Vale ao voltar ao jogo."
provas.nada = "Nada com este nome."
provas.sem_chave = "Este projeto não tem nenhuma chave."
provas.sem_variavel = "Este projeto não tem nenhuma variável."
provas.sem_evento = "Este projeto não tem nenhum evento."
provas.mais = "Há mais do que cabe na lista: escreva outra parte do nome."
provas.dica_chave = "Escreva para procurar. Enter liga ou desliga. Tab troca de aba."
provas.dica_variavel = "Escreva para procurar. Enter escolhe a que vai mudar. Tab troca de aba."
provas.dica_evento = "Escreva para procurar. Enter volta ao jogo e começa o evento. Tab troca de aba."
provas.dica_numero = "Escreva o número e aperte Enter, ou use os botões. Esc desiste."
provas.ocupado = "Já há um evento no meio: volte ao jogo e acabe com ele antes."
provas.sem_peca = "Este evento fala da peça dele, e ela não está nesta cena."
provas.sem_pagina = "Nenhuma página deste evento serve agora: veja as condições dele."
guardar.titulo = "A partida não foi guardada"
guardar.porque = "O disco está cheio, ou a pasta das partidas não deixa gravar. Resolva isso e tente de novo."
guardar.sem = "Sem guardar: veja o disco."
```

### As letras

A letra do motor é a Noto Sans. Ela cobre:

- português, inglês, espanhol, francês, alemão, italiano, polonês, tcheco, turco e as outras línguas da Europa em alfabeto latino;
- vietnamita, e as línguas indígenas do Brasil que usam til e acento em qualquer vogal, como o guarani. O **g̃** dele é um **g** com um til à parte, e não conferimos como fica;
- grego, e russo, ucraniano, búlgaro e sérvio, em cirílico.

Ela **não** tem árabe, hebraico, hindi, tailandês, armênio, chinês, japonês, coreano, emoji nem setas: no lugar sai um quadrado. E o motor escreve letra por
letra, da esquerda para a direita: o árabe e o hindi, que juntam letras, pedem mais do que trocar a letra.

## Onde fica

`~/.local/share/atelie/NOME-DO-JOGO/opcoes.toml`, ao lado das [partidas guardadas](salvar.md#do-script), ou em `$XDG_DATA_HOME/atelie/`, se ela existe. Só vai para o arquivo o que a pessoa mudou:

```toml
[opcoes]
formato = 1
idioma.atual = "en"
som.musica = 40
teclas.pular = "K_J"
```

Grava-se um segundo depois da última mudança e ao fechar, num arquivo ao lado que só então toma o lugar do outro: se a luz cai no meio, fica o de antes.
Se a gravação falha, por disco cheio, o jogo avisa e tenta de novo na mudança seguinte, a cada minuto e ao fechar.
Arquivo estragado, ou de um Ateliê mais novo, vira `opcoes.toml.antes`, e o jogo abre no padrão, com aviso. Se só um valor não serve, só ele volta ao padrão.
O idioma cujo arquivo falta ou veio com defeito continua escolhido: o jogo usa o do computador até ele voltar.

`--sem-janela` e `--ensaio` também leem este arquivo e o idioma do computador. Num teste, diga os dois: `XDG_DATA_HOME=pasta-vazia LC_ALL=pt_BR.UTF-8`.

## De um módulo

Um [módulo](projeto.md#ligar-um-módulo) oferece as opções dele em `offer` e as lê quando precisa. A que é de ligar aparece sozinha na aba **Efeitos**, com o
nome e a explicação, e fica guardada com as outras:

```cpp
struct Shake : Module {
    bool on = true;
    void offer(Game& game, std::vector<ScriptFunction>&) override { game.settings.offer({"efeitos.tremer", "A tela treme", "Nas batidas e nas explosões.", true}); }
    void input(Game& game, GameFrame&) override { on = game.settings.yes("efeitos.tremer"); }
};
```

O campo se escreve `parte.campo`, com minúsculas sem acento, números e `_`. Outro nome é recusado, com aviso na tela, e a opção não existe. O nome e a explicação podem ser chaves, como `"@efeitos.tremer"`. Uma opção de outro tipo se oferece com uma `Rule`, como as dos comandos, e um padrão; para aparecer,
ponha-a na sua tela de Opções.

| Para | Use |
|---|---|
| o valor de agora | `game.settings.yes(campo)`, `number(campo)` ou `text(campo)` |
| mudar | `game.settings.set(campo, valor)`: devolve por que não deu, ou nada |
| saber se algo mudou | `game.settings.changes()`, um número que cresce |
| as teclas de uma ação | `game.origins[i]` |
| um texto | `game.languages.text(chave, {um, dois})` |
| o volume | `sound.person(person_volumes(game.settings))`, a cada quadro: multiplica o que o jogo escolheu, sem mexer nele |

O código está em `atelie/settings.h`, `atelie/language.h` e [game_options.h](../jogador/include/atelie/game_options.h).

## Testes

| Teste | O que confere | Precisa de |
|---|---|---|
| `options` | os idiomas, as chaves, as opções e o arquivo delas; o jogo do exemplo usado pelo dedo e pelas teclas: cada opção vale na hora, volta ao reabrir, e o arquivo estragado vira padrão; a tela do projeto; os exemplos deste guia | nada |
| `languages` | o exemplo não tem tradução faltando | nada |
| `game_together` | os módulos de verdade, juntos: o volume da pessoa no som, uma pasta só, o dedo entre o placar e o jogo, e a tela que para tudo | nada |
| `options_window` | a foto das telas, nos três níveis; na janela, a tecla trocada, o idioma, a tela cheia e a sincronia | placa de vídeo e `Xvfb` |

`options_window` roda também com `-no-card`, na placa imitada pelo processador.

## Falta

- Escolher a resolução e o monitor.
- Plural: `{2} limões` com um limão só. Por enquanto, são duas chaves, e o script escolhe.
- Trocar os gestos do dedo e a alavanca.
- O controle foi testado com batidas simuladas, e não com um aparelho.
