# NOME DO JOGO

Três moedas, quarenta segundos e um personagem que anda e pula.

## As regras

- Pegar as três moedas ganha.
- Se o tempo acaba antes, perde.

## Como jogar

| Para | Toque | Teclado | Controle |
|---|---|---|---|
| andar | arrastar para o lado | **A** e **D**, ou setas | direcional |
| pular | tocar | **espaço** | **A** |
| pausar | no botão | **Esc** | **Start** |

A partida é guardada a cada moeda: saia quando quiser, e volte em **Continuar**.

## Como está feito

| Arquivo | O que faz |
|---|---|
| `regras/jogo.lua` | as moedas, o tempo e o fim, sem tela |
| `scripts/jogo.lua` | a partida: conta, guarda e diz como acabou |
| `scripts/heroi.lua`, `scripts/moeda.lua` | o que cada peça faz |
| `cenas/jogo.cena.toml`, `mapas/` | o lugar de tudo |
| `comum/` | menu, pausa e pincel, iguais em todas as demos: não se mudam aqui |
| `telas/`, `idiomas/` | os botões e os textos |
| `arte/pintar.py` | pinta a moeda; o resto é a arte 2D do Ateliê |

## Testar

Na pasta do Ateliê, com ele compilado:

```
build/nucleo/testar PASTA-DO-JOGO                 # só as regras
python3 ferramentas/conferir.py demo PASTA-DO-JOGO   # tudo, do menu ao fim
```

## O que a linguagem precisou

**Foi fácil**: cada peça com o seu script, e os avisos entre eles.

**Faltou**: nada, num jogo deste tamanho.

**Ficou feio**: o aviso do fim de um efeito chega a todos os scripts, e cada um confere se é com ele.

## Créditos

Código, arte e sons do Ateliê. Cada arquivo tem a sua ficha em `fichas.toml`.
