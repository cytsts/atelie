# Barro e Brasa

O grande forno de uma olaria debaixo do morro se apagou. Moringa, uma moringa de barro com uma brasa dentro, acorda no nicho e vai acendê-lo de novo.
É o minimetroidvania das [onze demos](../../docs/demos.md): salas ligadas, três habilidades que abrem caminho, mapa, um chefe e pontos de salvar.

## O mapa das salas

Quinze salas, em três áreas. Cada quadro é uma tela de 20 por 11 azulejos:

```
          ┌───────────────────┬───────────────────┬─────────┬─────────┐
          │ b5 Mirante        │ c1 Boca da        │ c2      │ c3      │
          │                   ○    Cisterna     S ○ Poço    ○ Nicho   │
┌─────────┼─────────────○─────┼─────────┬─────────┤         │ do Peso │
│ b1      │ b2 Corredor       │ b3      │ b4      │         ├─────────┤
│ Nicho S ○    dos Cacos      ○ Sala  S ○ Oficina a         ○ c4    S │
│         │                   │ Morna   │ [duplo] │     (A) │ [garra] │
└─────────┼─────%─────────────┼─────────┼─────────┴─────────┼───────%─┤
          │ f1 Cinzeiro       │ f2      │ f3 Chaminés       │ c5      │
          │                   ○ Forja S ○        (B)        c Fundo(C)│
          └───────────────────┼────b────┼─────────┬─────────┴─────────┘
                              │ f4      │ f5      │
                              │ Véspera ○ Grande  │
                              │       S │ Forno   │
                              └─────────┴─────────┘
```

`○` passagem aberta, `%` chão rachado, `a` `b` `c` portas, `(A)` `(B)` `(C)` as alavancas delas, `S` forninho, que é onde se salva.

| Habilidade | Onde | Como se usa | O que abre |
|---|---|---|---|
| Salto de Vapor, `duplo` | b4 | pular de novo, no ar | o Mirante e, por ele, a Cisterna; os vãos largos; o cântaro de b1 |
| Garra de Ferro, `garra` | c4 | encostar na parede e pular | as chaminés: c3, a alavanca B, e a volta de tudo o que fica embaixo |
| Peso de Chumbo, `peso` | c3 | baixo, no ar | os chãos rachados: a Fornalha, por b2, e o Fundo do Poço, por c4 |

**A ordem possível** é uma só nas habilidades, `duplo`, `garra`, `peso`, e livre no resto:

1. b1, b2, b3, b4: pega o `duplo`.
2. Volta a b2, sobe a b5, atravessa c1 e desce o poço c2. A alavanca A abre o atalho para b4.
3. c4: pega a `garra`. Sobe a chaminé de c2 até c3: pega o `peso`.
4. Quebra o chão de b2 e cai na Fornalha. Ou, antes ou depois, o de c4, onde há um cântaro e a alavanca C, atalho entre a Cisterna e a Fornalha.
5. Em f3, no alto da chaminé, a alavanca B abre o alçapão de f2. Embaixo está f4, e ao lado, o chefe.

**Nunca se fica preso.** O teste [route.lua](testes/route.lua) percorre todos os estados possíveis, lugar e o que já se tem, e prova que de cada um se chega ao fim,
que nenhuma habilidade é precisa antes de se poder pegá-la, e que as salas desenhadas têm as mesmas passagens, portas e coisas do que ele percorre. É
conta, sem física: que cada pulo cabe, quem prova é o [percurso gravado](#o-percurso).
