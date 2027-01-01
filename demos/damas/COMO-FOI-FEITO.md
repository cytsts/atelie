# Como foram feitas as damas

Passo a passo para refazer do zero, com o Ateliê compilado. As regras vieram antes da tela, e foram provadas sem ela.

## 1. As regras e a máquina

Em `regras/rules.lua` e `regras/machine.lua`. O [README](README.md) diz cada regra, com o artigo, e como se chamam as funções. O tabuleiro é uma lista de 32 números, só com
as casas escuras: 1 e 2 são pedra e dama brancas, -1 e -2, as pretas.

## 2. O que a tela precisa a mais

Em `regras/caminhos.lua`, três contas que a regra não faz, porque só a tela quer saber:

- `ways.name(10)` é `"c3"`, e `ways.number("c3")` é 10.
- `ways.all(board, lance)`: todas as voltas de uma tomada, parada por parada. A regra junta as que dão no mesmo, e a pessoa pode querer ir pelo outro lado.
- `ways.why(board, lado, lances, de, para)`: por que um lance não vale. `must` é a captura obrigatória; `most`, a lei da maioria; `stuck`, peça trancada; `far`, casa aonde ela não
  chega.

Em `testes/caminhos.lua`, um teste para cada uma, e a contagem das voltas contra um segundo gerador, em 400 posições sorteadas.

## 3. O resto da pasta

```
python3 ferramentas/novo.py "Damas" --demo mesa --em demos
```

A pasta já existia, com as regras: entrou só o que faltava, com menu, pausa, opções, telas, dois idiomas e sons. `comum/` não se muda.

## 4. A arte

Em `arte/tabuleiro.py`, o que serve a qualquer jogo de oito por oito: o tabuleiro com a beira, as letras em traços, e as marcas das casas. Em `arte/pintar.py`, as cores e as
pedras. Tudo com o dobro do tamanho que tem na cena, para ficar nítido numa tela grande:

| Imagem | Na cena | O que é |
|---|---|---|
| `tabuleiro.png`, `tabuleiro-virado.png` | 688 por 688 | casas de 80, com a1 escura, e uma beira de 24 com as letras e os números |
| `pedra-branca.png`, `pedra-preta.png` | 80 por 80 | um disco visto um pouco de cima, com o lado à mostra e dois sulcos |
| `dama-branca.png`, `dama-preta.png` | 80 por 80 | dois discos empilhados, com uma coroa dourada |
| `pode.png`, `escolhida.png` | 80 por 80 | a beira da casa: verde, e amarela |
| `destino.png`, `ultimo.png` | 80 por 80 | a bolinha, e a casa amarelada do último lance |

Apague `palito.png`, rode `python3 arte/pintar.py` e escreva a ficha de cada uma em `fichas.toml`.

## 5. O tabuleiro na tela

Em `scripts/tabuleiro.lua`, que não conhece regra nenhuma e vai igual para o xadrez. A casa é um texto, como `"c3"`.

1. `abre` põe a imagem, e diz à mesa as 64 casas. Casa clara também é lugar: as setas andam de uma em uma.
2. `confere` recebe casa e imagem, e deixa as peças exatamente assim. É chamada no fim de todo lance: o que a animação fez errado some ali.
3. `leva`, `desbota`, `tira`, `volta` e `coroa` animam. `marca` e `ultimo` trocam as marcas.
4. `passo` chama `mesa.passo` e olha o dedo: se ele anda mais de 12 pontos, é arrasto, e a peça vai com ele. Devolve `"toca"`, `"pega"`, `"larga"` ou `"desiste"`, e a casa.

## 6. A tela do jogo

Em `scripts/jogo.lua`, com as funções do molde:

1. `comeco` recupera a partida, e `passo` a refaz de 100 em 100 lances: inteira, não cabe numa chamada. Sem partida, começa uma: as brancas são de quem se escolheu e, dali em
   diante, de um de cada vez. Quem está de pretas vê o tabuleiro virado.
2. `pega` guarda a peça em `escolha`, com todas as voltas dela. `vai` anda por elas: enquanto só há um caminho, segue; se eles se separam, para, marca as casas e espera.
3. `explica` chama `ways.why` e põe o recado na tela. No meio de uma tomada, a conta é feita com a peça na casa em que ela parou.
4. `conclui` aplica a regra, soma no placar se acabou, **guarda** e, quando a peça chega, tira as tomadas e mostra a coroação.
5. `continua` confere as peças, marca o último lance e as que podem jogar e, se é a vez da máquina, chama `maquina` ao lado. A semente dela volta com o lance, e vai na partida.
6. `desfaz` solta a peça escolhida, se há uma; senão, volta um lance, ou dois contra a máquina. Se ela ainda pensa, `para` joga fora a conta, e volta só o da pessoa.

## 7. As telas e os textos

- `telas/placar.tela.toml`: no alto à esquerda, a vez, as peças e as vitórias; no alto à direita, o recado, que some quando não há o que dizer; embaixo, desfazer e pausa.
- `telas/pausa.tela.toml` ganha o botão `virar`, e `telas/fim.tela.toml`, a linha `motivo`. Os botões do fim vão numa caixa própria, embaixo: em pé, o tabuleiro inteiro fica à vista.
  Em `fim`, `volta = "pausar"` e um botão `pausar`: **Esc** e **Start** pausam ali também, e não decidem nada.
- Em `cenas/menu.cena.toml`, o tabuleiro e as peças no lugar do começo, atrás do menu.
- Em `idiomas/`, um texto para cada motivo: `jogo.porque_most`, `fim.motivo_repetition`. O nome acaba como a regra o chama, e o script só junta os dois pedaços.

## 8. O som

Os do molde, e mais `captura.wav`, `poder.wav` e `erro.wav`, copiados de `arte/sons`, com a ficha.

## 9. O percurso

Em `testes/percurso.txt`. A partida foi achada por um programa que sorteou milhares e guardou a mais curta em que aparecem a lei da maioria, um caminho a escolher e uma
coroação. Rode `python3 ferramentas/conferir.py demo demos/damas --fotos FOTOS`, olhe as fotos, e de novo com `--tela 480x800`.
