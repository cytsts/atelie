# Jogo no Android

```
python3 ferramentas/android.py exemplos/ola
```

Compila o jogo para arm64, monta o aplicativo e o confere. Sai em `build-android/ola.apk`, com 4 MB. Com `--instalar`, vai para o aparelho ligado no
cabo e abre.

**Falta abrir num aparelho.** Tudo o que se confere sem ele passa; ninguém viu ainda o jogo na tela de um celular.

## O que precisa

- O kit do Android, com `platforms;android-36`, `build-tools` e o NDK r28 ou mais novo, na pasta `ANDROID_HOME` ou em `~/Android/Sdk`. Quem
  instala aceita os termos da Google: por isso ele não vem na nossa imagem Docker.
- Um JDK, do 17 em diante, com `javac` e `keytool`.
- Para instalar: `adb` e, no aparelho, a depuração USB ligada.

Não usa Gradle nem baixa nada.

## O que o jogo diz de si

Fica em `android.toml`, na pasta do jogo, como [o do exemplo](../exemplos/ola/android.toml):

| Campo | O que é |
|---|---|
| `id` | nome único no aparelho e na loja, como `io.github.nome.jogo`; não muda depois de publicado |
| `nome` | o que aparece embaixo do ícone |
| `tela` | `deitada`, `em-pe` ou `livre` |
| `icone`, `fundo` | um desenho em vetor do Android e a cor de trás dele |

O código do jogo é o mesmo do Linux. O dedo já chega pelas [ações](../motor/LEIA-ME.md#ações-teclado-mouse-controle-e-dedo), e o controle também. O
botão de voltar chega como **Esc**: se o jogo não o usa para sair, ele não sai. `OnPhone`, em `program.h`, serve para mudar o que está escrito na tela.

Arquivo que veio com o jogo se lê com `load_file`, pelo caminho relativo. O que o jogo grava por caminho relativo vai para a pasta dele no aparelho.

## Aparelho sem Vulkan 1.1

O jogo pergunta ao sistema antes de abrir a placa. Se ela não serve, aparece a frase de `Options::no_gpu`, com um botão de fechar. Na loja, o aparelho
nem vê o jogo.

## O que é conferido

O validador faz o APK onde há o kit. Reprova se:

- houver outro processador além do arm64, ou se a biblioteca não servir a páginas de 16 KB;
- ela pedir uma biblioteca ou uma função que o Android 10 não tem, ou não oferecer um nome que o sistema procura: nos dois casos o jogo
  fecharia ao abrir;
- faltar sombra, letra ou a lista de placas;
- o jogo pedir qualquer permissão;
- a assinatura não valer.

A chave é de teste, feita na hora, em `build-android/teste.keystore`. Só serve para instalar pelo cabo. Apagada a pasta, a chave nova não atualiza o que
está no aparelho: desinstale antes. A assinatura de verdade está em [versao-final.md](versao-final.md).

## O que ainda não faz

- Sair do jogo e voltar sem perder a partida: tarefa 2.2.
- Texturas próprias para celular: tarefa 2.5. Por isso as cenas de prova não saem para Android.
- Copiar e colar texto, e o painel de ajustes.
- Mouse ligado ao aparelho.
- Tremer o controle.
