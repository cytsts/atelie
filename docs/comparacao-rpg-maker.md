# Comparação com o RPG Maker

O RPG Maker deixa uma pessoa sozinha terminar um RPG sem programar. Esta lista diz o que ele oferece para isso, o que o nosso motor já tem e
onde o plano cobre. Serve para achar o que faltava, não para copiar.

Olhado em 30/12/2026 na [ajuda oficial do RPG Maker MZ](https://rpgmakerofficial.com/product/MZ_help-en/). O teste de batalha isolada foi
visto num jogo do MV, a versão anterior.

**O motor hoje** tem janela, teclado, mouse, leitura de imagem, textura comprimida, desenho de formas e letras, e foto da tela. De
jogo, o que já há está ligado ao guia dele; o resto é plano.

| O que ele oferece | Motor hoje | No plano |
|---|---|---|
| [Mapa](https://rpgmakerofficial.com/product/MZ_help-en/01_07_01.html) em 4 camadas, com borda automática | não | já estava: 3.5, 3.6 e 4.4 |
| [Passagem por lado do azulejo](https://rpgmakerofficial.com/product/MZ_help-en/01_08_10.html), terreno que machuca, balcão, escada | [sim](mapa-para-o-jogo.md) | **faltava**: 5.23 |
| [Regiões, fundo com profundidade, mapa que dá a volta, encontros](https://rpgmakerofficial.com/product/MZ_help-en/01_07_03.html) | [sim](mapa-para-o-jogo.md); o fundo é de azulejos, e quem sorteia o encontro é o jogo | **faltava**: 5.23 |
| Passar de um mapa para outro, com a árvore de mapas | [o mapa diz aonde leva](mapa-para-o-jogo.md#passagens-e-a-árvore); abrir o outro é do jogo | **faltava**: 5.23 |
| Masmorra gerada: salas ou labirinto | não | parte: 4.10, por pedido |
| [Eventos sem código](https://rpgmakerofficial.com/product/MZ_help-en/01_09_03.html): páginas com condição, cinco gatilhos, rota de movimento | não | **faltava**: 5.24 |
| Chaves, variáveis e evento comum | não | **faltava**: 5.24 |
| Procurar evento; ver e mudar chaves durante o teste | não | **faltava**: 5.24 |
| Conversa com rosto, escolha e número | só letras e formas | **faltava**: 5.25 |
| [Banco de dados](https://rpgmakerofficial.com/product/MZ_help-en/01_08.html): heróis, classes, itens, inimigos | não | **faltava**: 5.22 |
| Batalha por turno ou por tempo, vista de frente ou de lado | não | só por turno, na demo do RPG: 5.27 |
| Menu, loja, equipamento | só letras e formas | telas em 5.6; comprar, vender e dar item, que **faltavam**, em 5.24; a loja pronta, em 5.27 |
| Escurecer, tremer, mudar o tom, chuva, animação de golpe | não | **faltava**: 5.9 |
| Música, ambiente, vinheta e efeito em separado | não | estava pela metade: 5.5 |
| Salvamento automático e espaços | não | estava pela metade: 5.8 |
| Testar o jogo, uma batalha ou um evento | não | estava pela metade: 5.4 começa de qualquer cena, 5.24 testa um evento e 5.27, a batalha |
| [Gerador de personagem](https://rpgmakerofficial.com/product/MZ_help-en/01_05.html) por partes | não | **faltava**: 6.17, com camadas do Krita |
| Muita arte e som prontos | não | **faltava**: 5.10 |
| [Sair para Windows, macOS e navegador](https://rpgmakerofficial.com/product/MZ_help-en/01_11_03.html) | Linux | Linux desktop e aplicativo de Android: 2.7 |
| Cifrar imagem e som | não | já estava: 9.5, no Android |
| Ligar e desligar extensões | não | fica para depois; até lá, módulo de script |

No Android, a ajuda dele só fala de jogar pelo navegador. No Ateliê, o jogo sai como aplicativo.

## O que não dá para aproveitar

A arte e os sons que vêm com ele [só podem ser usados em jogo feito com ele](https://rpgmakerweb.com/eula), salvo autorização por escrito. A
nossa coleção de começo é outra, de licença aberta.

## Tamanhos para comparar

| | RPG Maker MZ | A nossa prova |
|---|---|---|
| Mapa | até 256 por 256 azulejos | 256 por 256, no celular, dentro do teto de tempo: 5.27 |
| Chaves e variáveis | 5.000 de cada | 6.000 de cada: 5.24 |
| Itens, inimigos e habilidades | 2.000 de cada | 2.000 de cada, todos juntos: 5.22 |
| Páginas por evento | 20 | 25: 5.24 |

São tamanhos provados, não limites.

RPG Maker é marca da dona dele. O Ateliê não tem ligação com ela.
