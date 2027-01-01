# NOME DO JOGO

Treze palitos na mesa, duas pessoas, ou uma contra a máquina. Quem tira o último ganha.

## As regras

- Cada um, na sua vez, tira de um a três palitos.
- Quem tira o último ganha.

## Como jogar

| Para | Toque ou mouse | Teclado | Controle |
|---|---|---|---|
| escolher o palito | nele | setas, e **espaço** ou **Enter** | direcional, e **A** |
| desfazer | no botão | **Backspace** | **B** |
| pausar | no botão | **Esc** | **Start** |

Saem o palito escolhido e os que estão à direita dele. Quem toca enquanto um anda vê o fim logo. A partida é guardada a cada jogada: saia quando
quiser, e volte em **Continuar**.

| Nível | O que a máquina faz |
|---|---|
| fácil | sorteia |
| médio | acerta quando restam até sete |
| difícil | acerta sempre que dá: se ela começa, não perde |

## Como está feito

| Arquivo | O que faz |
|---|---|
| `regras/jogo.lua` | as regras e a máquina, sem tela |
| `scripts/jogo.lua` | põe as regras na mesa |
| `comum/` | menu, pausa, mesa e pincel, iguais em todas as demos: não se mudam aqui |
| `telas/`, `idiomas/` | os botões e os textos |
| `arte/pintar.py` | pinta as imagens |

## Testar

Na pasta do Ateliê, com ele compilado:

```
build/nucleo/testar PASTA-DO-JOGO                 # só as regras
python3 ferramentas/conferir.py demo PASTA-DO-JOGO   # tudo, do menu ao fim
```

## O que a linguagem precisou

**Foi fácil**: devolver `nil` e o motivo na jogada recusada.

**Faltou**: nada, num jogo deste tamanho.

**Ficou feio**: copiar a lista de jogadas à mão.

## Créditos

Código, arte e sons do Ateliê. Cada arquivo tem a sua ficha em `fichas.toml`.
