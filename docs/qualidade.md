# Níveis de qualidade

O mesmo jogo roda num celular e num computador forte. São três níveis: **celular**, **médio** e **alto**. O jogo tem de ficar bonito no
celular; os outros só acrescentam. Exemplo em [exemplos/cenas](../exemplos/cenas), que se abre assim:

```
build/cenas/cenas --nivel celular
```

Com ele aberto, `F1` mostra os três, para trocar na hora.

## No código

O que se mede com `clock.measure` é um **efeito**, com nome e o nível de onde entra. O desenho que não passa por ali vai em todos os níveis, e ninguém
confere. O que muda de tamanho diz os três valores. Faltou o nível ou um dos valores, não compila.

```cpp
static constexpr Effect Sun{"sombras", Level::Phone}, Mirror{"reflexo", Level::Medium};
static constexpr PerLevel<int> ShadowSize{1024, 2048, 2048};

clock.measure(cmd, Mirror, [&] { ... });     // só faz onde cabe, e mede quanto leva
quality.has(Mirror);                         // para quem lê o resultado dele passar sem
quality.pick(ShadowSize);
```

Efeito que não cabe não deixa imagem. Quem a lê pergunta por `has` e usa outra coisa: sem o reflexo, a água das cenas mostra só o céu.

## O que o motor segura

| Nível | Quadros por segundo, no máximo | Tamanho da cena, em cada lado | Nos exemplos em 3D |
|---|---|---|---|
| celular | 60 | a tela inteira | 30 quadros, e a cena com 75% da tela |
| médio | 60 | a tela inteira | igual |
| alto | 240 | a tela inteira | igual |

De partida a cena é do tamanho da tela, e a pixel art não passa por ampliação nenhuma. O jogo em 3D pede a menor em `open`, como fazem as cenas e os
modelos: `quality.limits.phone = {30, .75f};`. Limite que falta ou não faz sentido não abre o jogo, e a mensagem diz qual é.

- **Teto de quadros.** Poupa bateria e calor. O que sobra do tempo é descanso, no fim do quadro, e o próximo começa lendo o toque mais novo.
- **Cena menor.** `add_targets` recebe o tamanho da cena, e `draw` desenha nela, medindo por `scene_width()` e `scene_height()`. O motor amplia.
- **Botões inteiros.** O que se desenha em `draw_on_top` vai por cima, no tamanho da tela, e não borra em nível nenhum. O mouse e os dedos também
  são medidos na tela.

## Quem escolhe

Ao abrir, o programa olha o tipo da placa: a separada fica no `alto`, a que vem no processador no `médio`, e a imitada, quando não há nenhuma, no
`celular`. `Options::level` ou `--nivel` mandam mais que isso. Quem joga troca quando quiser, e o jogo chama `set_level`: as telas se refazem, sem
fechar nada.

No jogador, a pessoa escolhe o nível na [tela de Opções](opcoes-e-idiomas.md), e ele fica guardado para a próxima vez.

## Medido

Em 31/12/2026, no vale das cenas, às nove da manhã, em 1920x1080, com uma RTX 3070:

| Nível | Na placa | Fora do nível |
|---|---|---|
| celular | 3,6 ms | reflexo, cantos escuros e brilho; tem 30% do capim e sombra de metade do tamanho |
| médio | 6,2 ms | 30% do capim |
| alto | 6,7 ms | nada |

A ampliação usa nove leituras por ponto, e não uma. Com a cena em 75%, guarda 70% da nitidez da inteira; a comum guardaria 57%. A conta é a
média da diferença entre pontos vizinhos na foto.

**Nada disso foi medido num celular.** O Android está adiado: hoje o nível `celular` serve para computador fraco. A tarefa 2.6 acerta os valores.
