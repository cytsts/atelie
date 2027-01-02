# A nossa cópia do The Forge

O [The Forge](https://github.com/ConfettiFX/The-Forge) desenha na placa de vídeo, abre a janela e lê teclado, toque e controle. Ele está
aqui, e não num endereço de fora, para o motor não sumir nem mudar sem a gente querer.

- **Origem:** commit `8c368427e83831b380bfd75a785f8a9d01d81e03`, de 21/12/2026.
- **Quanto veio:** 318 arquivos, 16 MB; o `stb_image.h` veio depois dos outros. O projeto inteiro tem mais de 500 MB, com outros sistemas, exemplos e ferramentas.
- **Licença:** Apache 2.0, em [LICENSE](LICENSE). As peças que ele traz têm cada uma a sua, na própria pasta, e todas estão nos
  [créditos](../../CREDITOS.md). A da HIDAPI não veio com ele: [LICENCA-hidapi.txt](LICENCA-hidapi.txt).

## O que mudamos

O commit que trouxe o motor tem os arquivos como vieram. Tudo o que mudou está nos commits seguintes desta pasta:

| O quê | Por quê |
|---|---|
| nove sombras com outra grafia de maiúsculas no nome, como `FontStash.srt.h` | é assim que o próprio código as chama; no Linux o nome precisa ser igual |
| `ALooper_pollOnce` no lugar de `ALooper_pollAll`, em `AndroidBase.cpp` | o NDK de hoje não aceita mais a antiga |
| `glslangValidator` com permissão de execução | para compilar sombras direto daqui |
| `getWindowDecorations`, em `LinuxWindow.cpp`, espera até meio segundo | sem gerente de janelas que diga o tamanho das bordas, o programa congelava ao abrir |
| `fsl.py` divide o trabalho com `fork` | o jeito novo do Python abre um socket local, que as caixas de isolamento bloqueiam; assim um agente isolado também compila as sombras |
| `LinuxMain`, em `LinuxBase.cpp`, pergunta ao programa, por `gMayCloseWindow`, antes de fechar a janela; e `handleMessages`, em `LinuxWindow.cpp`, não solta mais o mapa de cores nessa hora | o editor fechava sem perguntar pelo que faltava gravar; quem recusa fechar continua usando a janela |
| `toggleFullscreen`, em `LinuxWindow.cpp`, pede a tela cheia à janela raiz, e diz se é para entrar ou sair | é ali que o gerente de janelas escuta; o pedido ia para a própria janela, e quem segue a regra não o via |
| o título da janela, em `LinuxWindow.cpp`, vai também em `_NET_WM_NAME`, em UTF-8 | o acento do nome do jogo saía trocado na barra da janela |
| `Vulkan.c` aceita placa imitada pelo processador, quando não há outra; e avisa, em vez de quebrar, quando não há nenhuma | sai foto, e os testes rodam, em máquina sem placa de vídeo e no Docker |
| `Vulkan.c` aplica as regras do `gpu.cfg` à placa certa, quando há uma recusada antes dela na lista | iam para a posição errada |
| `GraphicsConfig.cpp` dá a nota comum a placa que não está na lista | fora da depuração ela ficava sem nota, e era recusada |
| `LinuxInput.cpp` põe a tecla morta na fila das letras com o número dela | o acento só se via olhando o teclado uma vez por quadro, e sumia quando o quadro demorava |
| `LinuxInput.cpp` faz a batida mais curta que um quadro valer por um quadro; duas da mesma tecla num quadro só valem uma | a tecla e o botão do mouse sumiam quando o quadro demorava |
| `LinuxInput.cpp` dá o 5 do teclado numérico | as outras teclas dele chegavam, e a do 5 não virava tecla nenhuma |
| `stb_image.h` pergunta, a cada bloco do deflate, se pode seguir, quando quem o inclui define `STBI_ZLIB_BLOCK` | um arquivo pequeno com milhões de blocos vazios prendia o programa por minutos |
| `FileSystem.c` não troca, pela da lista `PathStatement.txt`, a pasta que o programa escolheu antes | o programa instalado grava os registros e a memória das sombras na pasta da pessoa, e não na do sistema |
| `VulkanConfig.h`, `AndroidInput.cpp` e `AndroidBase.cpp` deixam de fora as bibliotecas da Google com `ATELIE_NO_AGDK` | delas só há os cabeçalhos aqui, e sem isso o aplicativo não se liga |
| `GraphicsConfig.h` aceita o Vulkan no Android também em x86-64 | é o processador do emulador |
| `AndroidFileSystem.cpp` abre pelo nome o arquivo que está fora do APK, e grava na pasta que só o aplicativo vê | o caminho saía com a pasta escrita duas vezes, e a outra pasta se abre pelo cabo |
| `android_native_app_glue.c` dá 8 MB de pilha à linha do jogo | vinha com 1 MB, e no Linux são 8 |
| `AndroidBase.cpp` dorme até chegar um evento quando o jogo não está na frente, e avisa por `gActiveChanged` quando ele sai e volta | o laço girava sem parar: 22% de um núcleo em segundo plano |
| `AndroidBase.cpp` só refaz os alvos com a janela aberta; `AndroidWindow.cpp` só volta a desenhar com o foco | girar e sair logo depois refazia tudo numa janela morta, e o jogo andava atrás da tela de bloqueio |
| `AndroidInput.cpp` entrega o voltar do sistema como Esc, por um quadro | ele fechava o jogo no meio de um menu |
| `ReloadClient.cpp` não veio; `no-reload.cpp` fica no lugar | ele recarrega sombras pela rede, e um acento no teclado brasileiro derrubava o programa |

`gpu.cfg`, que escolhe a qualidade para cada placa, saiu do exemplo `01_Transformations`.

## Compilar

```
cmake -S . -B build -G Ninja && cmake --build build
```

Para Android, quem chama o CMake é `ferramentas/apk.py`: [exportar.md](../../docs/exportar.md). Do Swappy, do Paddleboat e do Memory Advice, da Google,
vieram só os cabeçalhos, e por isso eles ficam desligados: sem controle de jogo, e com o ritmo dos quadros que o sistema der.

No Linux, as bibliotecas do sistema (X11, GTK 3, libudev e Vulkan) já vêm num desktop comum. Os cabeçalhos estão em `motor/sistema/`, e
ninguém precisa instalar pacote de desenvolvimento.

## Trazer uma versão nova

Um commit só com os arquivos novos como vieram, outro com os ajustes da tabela. Confira se o código passou a pedir algum arquivo que não
está aqui e atualize a origem.
