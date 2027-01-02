# Exportar um jogo

Um comando faz o pacote que se entrega a outra pessoa. Para Linux desktop, é o `exportar.py`; para Android, o [`apk.py`](#android), por enquanto só de teste.

No editor, o painel **Exportar** roda este mesmo comando com o projeto aberto, e o pacote sai igual. Escolha `.tar.gz`, `.deb` ou `.rpm` e clique em **Exportar para
Linux**: o que faltar, como arte sem crédito, aparece numa lista, e no fim a pasta se abre. Ele leva o que está gravado: com mudança sem gravar, pede **Ctrl+S** antes.

```
python3 ferramentas/exportar.py build/imagens/imagens --nome "Vila"               # um programa que já traz o jogo dentro
python3 ferramentas/exportar.py build/jogador/jogador ~/jogos/meu-jogo             # um projeto 2D do novo.py, com o jogador
python3 ferramentas/exportar.py PROGRAMA PASTA --nome "Meu jogo" --icone icone.png  # outro programa que abre a pasta de um jogo
python3 ferramentas/exportar.py ~/jogos/meu-jogo --tipo deb --versao 1.2           # o projeto 2D num pacote que se instala
```

O programa já tem de estar compilado, na pasta em que foi: copiado sem as sombras compiladas ou as letras, ele é recusado. Com `PASTA`, ela vai inteira no pacote, menos o que começa com ponto, e o programa a recebe como primeiro
parâmetro. O pacote sai em `out/pacotes/`, ou onde `--para` disser, menos dentro
da própria `PASTA`. Sem `--nome`, o jogo se chama como diz o `projeto.toml` da pasta; sem esse arquivo, como o programa. O nome cabe numa linha, com até
80 letras e sem caractere de controle.

## Pacote que se instala: `.deb` e `.rpm`

`--tipo deb` serve ao Debian, ao Ubuntu e ao Mint, e sai em qualquer Linux. `--tipo rpm` serve ao Fedora e aos da família Red Hat, e pede o `rpmbuild`.
Os dois saem da mesma lista. O jogo fica em `/usr/lib/jogo-NOME`, aparece no menu com nome e ícone, e o comando é `jogo-NOME`. Nada se grava ali:
partida e opções vão para `~/.local/share/atelie`, e o que o motor guarda, para `~/.cache/atelie` e `~/.local/state/atelie`, numa pasta de cada jogo.
Desinstalar tira o jogo e deixa as partidas. Aumente `--versao` a cada entrega: é por ela que o sistema sabe que o pacote é mais novo.

## Android

```
python3 ferramentas/apk.py ~/jogos/meu-jogo --nome "Meu jogo"     # um projeto 2D do novo.py
python3 ferramentas/apk.py ola                                    # o exemplo do motor
python3 ferramentas/apk.py demos/domino --abi x86_64              # para o emulador do computador
```

O APK sai em `out/pacotes/`, para arm64, Android 10 ou mais novo. Instale com `adb install`. O programa compila o jogador, monta, assina e confere.
Precisa do kit do Android (NDK, build-tools 35 e plataforma 36, ou mais novos) e do Java, que você instala: ele os acha por `ANDROID_HOME` ou `--sdk`, e diz o que falta.
A chave é de teste, criada na hora na sua pasta pessoal, fora do projeto. Serve para o seu aparelho, não para a loja.

- Sem Vulkan 1.1, o jogo avisa na tela e fecha.
- As partidas ficam na pasta do aplicativo: desinstalar as apaga, e elas não vão para a cópia de segurança do Google.
- Extensão em C++ não abre no Android: escreva-a em Lua.
- O que o jogo escreveria no terminal fica em `files/registro.txt`: `adb shell run-as IDENTIFICADOR cat files/registro.txt`.

## O pacote do próprio Ateliê

`python3 ferramentas/empacotar.py deb`, ou `rpm`, empacota o que está em `build/`. Instalado, o editor é `atelie`, e cada ferramenta é um comando:
`atelie-novo`, `atelie-jogar`, `atelie-testar`, `atelie-exportar`, `atelie-mcp` e outras, com as mesmas opções. `atelie-exportar` deixa o pacote na
pasta em que se está. A cada etiqueta `v*`, e por um botão, o GitHub faz os dois e a soma de cada um: `.github/workflows/pacotes.yml`.
Provado a cada vez: o `.deb` instala no Ubuntu 24.04, e o `.rpm`, no AlmaLinux 10, compatível com o Red Hat 10, e no Fedora 45. Sistema mais velho não serve.

## O que vai dentro

Do `.tar.gz`:

```
vila-linux-x86_64.tar.gz
  vila/
    jogar              abre o jogo, de qualquer pasta; o que vier depois vai para o programa
    por-no-menu.sh     põe o jogo no menu de aplicativos; rode de novo se mudar a pasta de lugar
    vila.desktop  icone.svg
    LEIA-ME.txt        o que o computador precisa ter
    CREDITOS.txt  licencas/
    programa/          o programa, as sombras compiladas, as letras e, em lib/, as bibliotecas que o sistema não traz
    dados/             a PASTA do jogo
```

Quem recebe descompacta e abre `jogar`. O GNOME pode mostrar o arquivo como texto: nele, clique com o botão direito e escolha "Executar como um programa", ou
abra um terminal na pasta e escreva `./jogar`. O `LEIA-ME.txt` diz o mesmo. Não instala nada, e a pasta pode mudar de lugar. O motor guarda registros e a memória
das sombras ao lado do programa ou, se a pasta não aceita escrita, na da pessoa.

**A mesma entrada dá o mesmo pacote, byte a byte:** datas, donos, permissões e ordem dos arquivos são fixos. Outra versão do Python ou da zlib pode
comprimir diferente.

## Créditos e licenças

Saem de [licencas.toml](../licencas.toml), só com o que vai no pacote, e cada peça leva o texto da licença dela. Três linhas de lá mandam nisso:

| Linha | Para quê |
|---|---|
| `texto` | o arquivo com a licença. Sem ele, peça de dentro e letra são recusadas |
| `simbolo` | o que procurar entre as funções do programa: achou, a peça está nele. As bibliotecas de som, por exemplo, só vão com o programa que toca. Sem a linha, a peça vai sempre |
| `arquivo` | a letra ou a biblioteca que é a peça: ela vai se o arquivo for. A que está na pasta do jogo se diz pelo caminho, como `fontes/titulo.ttf` |

A arte e o som **do jogo** têm uma ficha cada, num `fichas.toml` na pasta do arquivo ou numa de cima, e as fichas viram créditos:

```toml
[[arquivo]]
nome = "sons/vento.wav"                        # a partir da pasta da ficha
autor = "Quem fez"
origem = "https://exemplo.org/vento"
licenca = "CC-BY-4.0"                          # arte e som: CC0-1.0, CC-BY-4.0 ou CC-BY-SA-4.0
para = "o vento da montanha"
```

Arte ou som sem ficha vai no pacote, e o comando avisa o nome de cada um.

As letras e as bibliotecas do jogo, que precisam do texto da licença junto, se declaram num `licencas.toml` na pasta dele, no mesmo formato do nosso.
Para letra CC0 basta a ficha. Ali tudo conta como em uso, e os caminhos partem daquela pasta e não saem dela: caminho absoluto, `..`, atalho e nome
que começa com ponto são recusados, para que um projeto baixado de alguém não ponha no pacote um arquivo seu. O ícone e o que fica ao lado do programa
seguem a mesma regra dos atalhos. Letra ou biblioteca que ninguém declarou é recusada.

Programa que passou por `strip` perde os nomes das funções. O comando avisa e põe os créditos de todas as peças.

## Em que computador abre

O comando lê o programa com `readelf` e diz a glibc mais velha que serve e o que ele pede ao sistema; o `LEIA-ME.txt` do pacote repete. **A glibc é a de
onde se compilou:** quem compila num Linux novo faz um jogo que não abre num mais velho. Para alcançar mais gente, compile no mais velho que quiser
atender.

Do sistema saem X11, GTK 3, GLib, udev, a biblioteca do C++ e o Vulkan, que todo Linux desktop tem ou ganha com o driver. O Vulkan não aparece na lista porque o
programa só o procura depois de aberto. Não levamos cópia dessas: o driver da placa precisa das dele. Qualquer outra vai junto, desde que o
programa tenha sido ligado com `atelie_program`, que o faz procurar em `lib/`, e a licença dela esteja declarada.

Antes de abrir, `jogar` confere se o computador serve: AVX2, glibc, biblioteca do C++ e bibliotecas que faltam. Não servindo, diz em português o que
falta, no terminal e, se houver `zenity` ou `kdialog`, numa janela. Falta de Vulkan ele não percebe: aí quem avisa é o programa.

Se algum arquivo do pacote traz escrito um caminho da sua máquina, o comando avisa.

## O que já foi testado

Os testes `export` e `export_opens` abrem o pacote numa caixa que só tem o sistema e a pasta dele, com ambiente limpo e sem ver o projeto: em janela, em
tela cheia com F11 e de volta. Os testes `export_packages` e `package_installed` instalam e desinstalam o `.deb` numa raiz de mentira, e usam o
Ateliê e dois jogos dele com o `/usr` só de leitura. O `.rpm` só se confere onde há `rpmbuild`. É uma tela virtual, com um gerente de janelas mínimo feito no teste. **Falta** abrir em outro computador, em
outra distribuição e nos gerentes de janelas de verdade.
