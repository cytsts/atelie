# A nossa cópia do The Forge

O [The Forge](https://github.com/ConfettiFX/The-Forge) desenha na placa de vídeo, abre a janela e lê teclado, toque e controle. Ele está
aqui, e não num endereço de fora, para o motor não sumir nem mudar sem a gente querer.

- **Origem:** commit `8c368427e83831b380bfd75a785f8a9d01d81e03`, de 21/12/2026.
- **Quanto veio:** 318 arquivos, 16 MB; o `stb_image.h` veio depois dos outros, e seis só do Android já saíram. O projeto inteiro tem mais de 500 MB, com outros sistemas, exemplos e ferramentas.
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
| `Vulkan.c` aceita placa imitada pelo processador, quando não há outra; e avisa, em vez de quebrar, quando não há nenhuma | sai foto, e os testes rodam, em máquina sem placa de vídeo e no Docker |
| `Vulkan.c` aplica as regras do `gpu.cfg` à placa certa, quando há uma recusada antes dela na lista | iam para a posição errada |
| `GraphicsConfig.cpp` dá a nota comum a placa que não está na lista | fora da depuração ela ficava sem nota, e era recusada |
| `LinuxInput.cpp` põe a tecla morta na fila das letras com o número dela | o acento só se via olhando o teclado uma vez por quadro, e sumia quando o quadro demorava |
| `LinuxInput.cpp` faz a batida mais curta que um quadro valer por um quadro; duas da mesma tecla num quadro só valem uma | a tecla e o botão do mouse sumiam quando o quadro demorava |
| no Android, saíram o Swappy, o Paddleboat e o Memory Advice, da Google; `AndroidInput.cpp` lê o controle do sistema, e pergunta duas vezes por segundo se ele ainda está lá | só existem prontos, compilados por outros; o ritmo dos quadros fica com a tela |
| `AndroidInput.cpp` entrega os dedos a `motor/src/android.cpp`, e o botão de voltar chega como Esc | cada dedo ganha número próprio, e quem decide sair é o jogo |
| `Config.h` e `AndroidBase.cpp` chamam a nossa parte em Java, `motor/android/AtelieActivity.java`; o aviso leva o nome do jogo | a deles pede outra biblioteca da Google e só se monta com o Gradle |
| em `AndroidBase.cpp`, o fim do aviso e o estado de calor são variáveis atômicas | os dois mudam em outra thread, a da tela |
| `ReloadClient.cpp` não veio; `no-reload.cpp` fica no lugar | ele recarrega sombras pela rede, e um acento no teclado brasileiro derrubava o programa |

`gpu.cfg`, que escolhe a qualidade para cada placa, saiu do exemplo `01_Transformations`.

## Compilar

```
cmake -S . -B build -G Ninja && cmake --build build
```

Para Android, veja [docs/android.md](../../docs/android.md).

No Linux, as bibliotecas do sistema (X11, GTK 3, libudev e Vulkan) já vêm num desktop comum. Os cabeçalhos estão em `motor/sistema/`, e
ninguém precisa instalar pacote de desenvolvimento.

## Trazer uma versão nova

Um commit só com os arquivos novos como vieram, outro com os ajustes da tabela. Confira se o código passou a pedir algum arquivo que não
está aqui e atualize a origem.
