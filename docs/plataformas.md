# Plataformas

Os jogos saem para **Linux desktop** e **Android**, desde o começo, e **só estão prontos quando rodam nos dois**. O editor roda só no Linux
desktop. Windows, Mac e iPhone ficam para depois.

Linux desktop é o computador comum, com janela, teclado e mouse. Onde os documentos dizem só "Linux", é dele que falam.

## O mínimo

| | Linux desktop | Android |
|---|---|---|
| Sistema | 64 bits, x86-64 | Android 10 (API 29), só arm64 |
| Placa | Vulkan 1.1 | Vulkan 1.1 |
| Versão-alvo | — | a que a Play exige no ano; em 2026, API 36 |
| Texturas | BC7 | ASTC |
| Entrada | teclado, mouse e controle | toque e controle |
| Tela | janela de qualquer tamanho e tela cheia | a tela toda, deitada ou em pé, como o jogo pedir |
| Entrega | [um pacote](exportar.md) que abre sem instalar o Ateliê | um APK para instalar direto, e um AAB para a loja |

**Por que Android 10 e Vulkan 1.1.** É o [mínimo que o Google recomenda](https://developer.android.com/games/develop/vulkan/native-engine-support)
para jogo com Vulkan. Na [última medida publicada](https://developer.android.com/about/dashboards), de novembro de 2025, 88,8% dos celulares e
tablets tinham Vulkan 1.1 ou mais novo. Para alcançar o resto seria preciso um segundo desenho em OpenGL ES, que o The Forge já tirou do código.

## Regras que valem para tudo o que se faz

Cada uma passa a ser cobrada quando a tarefa dela entra: níveis na 2.4, medida no celular na 2.6, pausa na 2.2, formato de tela na 5.6 e
entrada na 2.3.

1. **Todo efeito diz o nível em que cabe.** São três: `celular`, `medio` e `alto`. Efeito sem nível é [recusado](qualidade.md). O jogo tem de funcionar e ficar
   bonito no nível `celular`; os outros só acrescentam.
2. **Todo teto se mede no celular de verdade.** Meta: 60 quadros por segundo em 2D e 30 em 3D, por dez minutos, sem cair pelo calor. A memória
   ganha teto quando o primeiro aparelho for medido. O Android 17 limita a memória de cada aplicativo conforme o aparelho.
3. **O jogo pode parar a qualquer momento.** Ligação, tela bloqueada, giro e outro aplicativo na frente: ele pausa, guarda e volta igual.
4. **A tela pode ter qualquer formato.** Nada importante fica sob o recorte da câmera nem nas bordas de gesto: as [telas do jogo](telas.md) cuidam
   disso, com a área segura que a plataforma diz.
5. **A regra do jogo não conhece o aparelho.** Ela recebe "pular", não "tecla espaço" nem "toque no canto".

## O que pesa no celular, e o que fazemos

São os caminhos conhecidos. Cada um entra quando a medida no celular pedir.

| Peso | Resposta |
|---|---|
| pintar o mesmo ponto várias vezes | desenhar da frente para trás, juntar imagens numa folha só, pouca transparência empilhada |
| resolução alta demais | desenhar menor e ampliar; a tela de botões fica na resolução cheia |
| luz e sombra na hora | luz calculada antes, pelo Blender, e poucas sombras vivas |
| textura grande | ASTC e tamanho por nível |
| malha pesada | versões de longe, escolhidas mais cedo que no computador |
| calor e bateria | teto de quadros, e trabalho dividido entre os núcleos |

## Exigências de fora

- **Páginas de memória de 16 KB.** A Play [já exige](https://developer.android.com/guide/practices/page-sizes) de quem mira a API 35 ou mais nova,
  e a partir de 01/02/2027 recusa atualização sem isso. O NDK r28 e os mais novos já saem certos.
- **Só arm64.** A Play exige 64 bits, e não obriga a ter 32.
- **Quem instala fora da loja.** Desde 30/09/2026 o Brasil está nos primeiros países da
  [verificação de desenvolvedor](https://developer.android.com/developer-verification), por enquanto só para as lojas participantes; em 2027
  vale para todos. Há conta gratuita, com limite de 50 aparelhos. Instalar pelo cabo continua livre.
- **O kit do Android não é aberto.** Os [termos](https://developer.android.com/studio/terms) não deixam redistribuir. Por isso a nossa
  imagem Docker nunca o traz pronto: quem compila para Android baixa o kit na própria máquina e aceita os termos. É a única peça assim.

## O que já foi medido

Em 30/12/2026, no Linux, com o NDK r29:

- Dos 88 arquivos do The Forge que o Ateliê vai usar no Android, 85 compilam para arm64 sem mudança. Os outros três têm causa conhecida: uma
  função que o NDK novo tirou, uma declaração que não combina e um leitor de controle que é só do Linux.
- As sombras do exemplo compilam no formato do Android.
- O pacote que vem com o The Forge só se monta no Windows. O nosso sai por [`apk.py`](exportar.md#android).

Em 02/01/2027, no emulador, com Android 16, x86-64, páginas de 16 KB e a placa de vídeo do computador:

- O exemplo e o dominó abrem, respondem ao toque, vão para trás e voltam. O dominó grava a partida e a continua depois de fechado à força.
- O aviso de falta do Vulkan 1.1 apareceu e fechou o programa, com a resposta do aparelho trocada de propósito.
- O dominó em arm64 abriu até o menu, traduzido pelo emulador.
- Sair, bloquear a tela, girar, mudar de tamanho e ser fechado pelo sistema: vinte vezes cada, com o dominó no meio de uma partida. Ela voltou igual nas cem.
  Repita com `ATELIE_APARELHO=emulator-5554 ctest --test-dir build/linux -R export_device`. Sem o aparelho dito, esses testes se declaram pulados.
- Em segundo plano, o processador foi de 22% de um núcleo a zero, e o som parou. Na frente, o som abriu a 48 kHz, em estéreo; ninguém o ouviu, porque o emulador estava mudo.

**Nada rodou ainda num celular de verdade**, nem num Android mais velho que o 16. Velocidade e calor não foram medidos, e o recorte da câmera ainda não é lido.
