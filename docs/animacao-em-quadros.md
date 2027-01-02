# Animação em quadros

O personagem 2D que se mexe: uma folha de quadros vira animações com nome, cada quadro com o seu tempo, e um quadro marcado avisa o jogo quando é
alcançado. Quem manda é o tempo, nunca o número de quadros desenhados: a animação dura o mesmo a 30, 60 ou 144 quadros por segundo. É só conta, sem
placa de vídeo. Por enquanto no Linux; conferir no celular é da tarefa 2.6.

```cpp
#include "atelie/frames.h"

FrameSheet moves;                                                 // em open()
moves.grid = {.columns = 8, .w = 16, .h = 16};                    // a folha é uma grade de quadros de 16 pontos, oito por linha
FrameClip& walk = moves.add("anda", {9, 8, 10, 8}, .12f);         // os números dos quadros na grade, e os segundos de cada um
walk.frames[0].cue = walk.frames[2].cue = "passo";                // o pé bate no chão nestes dois
moves.add("para", {8, 11}, 2.5f).frames[1].seconds = .15f;        // parado, pisca de vez em quando
FramePlayer body;
body.sheet = &moves, body.play("para");

body.play(walking ? "anda" : "para");                             // a cada quadro, em update(seconds): pedir a que já toca não a recomeça
body.advance(seconds);
for (const std::string& cue : body.cues) if (cue == "passo") raise_dust();
sprites.list.push_back({.image = sheet, .region = body.region(), .at = hero, .anchor = {.5f, 1}, .flip_x = faces_left});
```

A conta está em [frames.h](../motor/include/atelie/frames.h), ao lado das [imagens 2D](imagens-2d.md): `region()` devolve o pedaço da folha pronto
para o `Sprite::region`, e `flip_x` vira quem anda para o outro lado. No CMake basta `atelie::common`, que já vem com `atelie::engine`.

## Ver

```
build/imagens/imagens          # A e D andam: o herói troca de quadro, e cada passo levanta poeira; parado, ele pisca
```

A folha do herói é feita por código, em [art.cpp](../exemplos/imagens/art.cpp); nada foi baixado.

## A folha e as animações

| O quê | O que é |
|---|---|
| `FrameSheet::grid` | a grade da folha, com as medidas de `cell`: quadros por linha, largura e altura de um quadro, beira e espaço entre vizinhos |
| `FrameSheet::image` | o nome do arquivo da folha. Quem abre a imagem é o jogo, com `add_file` |
| `FrameSheet::add(nome, quadros, segundos, repete)` | uma animação com quadros da grade, todos com o mesmo tempo |
| `FrameClip::frames` | os quadros, na ordem em que aparecem. O mesmo quadro da folha pode aparecer mais de uma vez |
| `Frame::cell` | o número do quadro na grade, contado do zero, da esquerda para a direita e de cima para baixo |
| `Frame::region` | um pedaço qualquer, para a folha que não é em grade; vale quando `cell` é negativo |
| `Frame::seconds` | quanto tempo este quadro fica na tela. Cada um pode ter o seu |
| `Frame::cue` | o aviso: um nome, como `"passo"` ou `"golpe"`. Vazio, não avisa |
| `FrameClip::loop` | repete; com `false`, para no último quadro |

`Frame` é `FrameClip::Frame`. Uma folha pode misturar os dois jeitos; a grade é uma só por folha.

## Quem toca

Um `FramePlayer` por personagem; a folha é uma só para todos, e tem de durar mais do que eles.

| Para | Use |
|---|---|
| trocar de animação | `play("anda")`: começa do primeiro quadro. Pedir a que já toca não muda nada; `play("anda", true)` recomeça |
| andar o tempo | `advance(segundos)`, uma vez por quadro desenhado ou por passo do jogo |
| saber o que mostrar | `region()`, para o `Sprite::region`; `frame()` dá o lugar do quadro na animação |
| mais devagar ou mais rápido | `speed`: 2 é o dobro, 0,5 a metade |
| parar e continuar | `paused` |
| saber o que aconteceu | `cues`: os avisos do último `advance`, na ordem |
| saber se acabou | `ended()`, na que não repete; `time()` diz quantos segundos desta volta já passaram |

`play` devolve falso se a folha não tem animação com esse nome, e a de antes continua.

## O tempo é que manda

`advance` gasta o passo de tempo quadro a quadro: o lugar na animação é o quadro de agora e quanto tempo já passou dentro dele. Por isso:

- **Dura o mesmo em qualquer máquina.** Dez segundos são dez segundos em 300 passos, em 1440 ou num só. O teste toca a mesma animação a 30, 60 e
  144 quadros por segundo, com passos irregulares e com travadas de mais de uma volta, e confere o quadro, o instante e os avisos contra a conta
  feita à mão.
- **O aviso é dado uma vez por passagem.** Quando o quadro marcado é alcançado, o nome dele entra em `cues`. Se o passo pula vários quadros de uma
  vez, todos os marcados no caminho avisam, na ordem. Depois de uma travada de três voltas, são três voltas de avisos.
- **Parado não avisa de novo.** Nem dentro do mesmo quadro, nem em pausa, nem no último quadro da que não repete.
- **O primeiro quadro também é alcançado:** se ele é marcado, avisa no primeiro `advance` depois do `play`, e de novo a cada volta.

Um passo maior do que cem voltas da animação é relógio errado, e não travada: quem toca vai para o instante certo e só avisa a última volta.

## O arquivo

A folha se guarda num texto que acaba em `.quadros.toml`, no jeito do [arquivo de cena](formato-da-cena.md):

```toml
# SPDX-License-Identifier: MIT
[folha]
formato = 1
imagem = "heroi.png"
grade.quadro = [16, 16]
grade.colunas = 8

[anda]
quadros = [9, 8, 10, 8]
tempo = 0.12
repete = true
aviso.passo = [0, 2]

[pula]
pedacos = [0, 32, 16, 24, 16, 32, 16, 24, 32, 32, 16, 24]
tempo = [0.1, 0.35, 0.1]
repete = false
aviso.chao = [2]
aviso.salto = [1]
```

O exemplo inteiro é [heroi.quadros.toml](../testes/imagens/heroi.quadros.toml).

```cpp
#include "atelie/frames_file.h"                                   // no CMake: atelie::core

Flaws flaws;
auto moves = load_frames("arte/heroi.quadros.toml", flaws);       // vazio se não deu: cada defeito diz a linha em `say()`
save_frames(*moves, "arte/heroi.quadros.toml", flaws);            // recusa a folha com defeito, e o arquivo de antes fica
```

`[folha]` é a folha inteira; cada outro trecho é uma animação, e o nome dela tem só minúsculas sem acento, algarismos, `-` e `_`, começado por letra.

| Campo | Onde | O que é |
|---|---|---|
| `formato` | folha | a versão do formato: hoje, 1. Arquivo de versão mais nova é recusado, dizendo isso |
| `imagem` | folha | o arquivo da folha; pode faltar. No [projeto 2D](projeto.md), conta a partir da pasta do projeto |
| `grade.quadro` | folha | `[largura, altura]` de um quadro, em pontos inteiros da folha |
| `grade.colunas` | folha | quantos quadros por linha |
| `grade.beira`, `grade.espaco` | folha | a beira da folha e o espaço entre dois vizinhos; sem eles, zero |
| `quadros` | animação | os números dos quadros na grade, contados do zero, na ordem em que aparecem |
| `pedacos` | animação | em vez de `quadros`, para a folha que não é em grade: `x, y, largura, altura` de cada quadro, quatro números por quadro |
| `tempo` | animação | os segundos de cada quadro: um número para todos, ou uma lista com um por quadro |
| `repete` | animação | `true` ou `false`; sem ele, repete |
| `aviso.nome` | animação | os quadros que dão esse aviso, pelo lugar de cada um na animação, contado do zero. Um aviso por quadro |

### O que o programa garante

- **Gravar, ler e gravar de novo dá o mesmo arquivo, byte a byte.** As animações ficam na ordem em que estão, os campos numa ordem fixa, os
  avisos em ordem de letra e os números na forma mais curta.
- Folha com defeito não se grava, e a que estava no disco fica.
- Arquivo estragado é recusado com a linha, a animação, o campo e o que fazer. Primeiro vêm os defeitos de escrita, todos juntos; sem eles, os
  de conteúdo, como um tempo que falta ou um aviso num quadro que não existe.

```
linha 9, anda, aviso.passo: a animação tem 3 quadros, contados do zero: não há o 9
linha 8, anda, tempo: tem 2 tempos para 3 quadros: ponha um por quadro, ou um número só para todos
```

O que se perde: a ordem dos campos, os espaços e as quebras de linha de quem escreveu à mão, e a lista de tempos iguais, que vira um número só. Numa animação que mistura
quadros da grade com pedaços soltos, todos saem como `pedacos`. Comentário só no topo do arquivo; no meio é recusado, para não sumir calado.

Do TOML, não cabe o que já não cabe na [cena](formato-da-cena.md#do-toml-o-que-não-cabe).

## Os mesmos nomes da animação com ossos

Quem usa as duas encontra os mesmos nomes. A [animação com ossos](animacao.md) mistura movimentos; a de quadros mostra um de cada vez.

| Conceito | Com ossos | Em quadros |
|---|---|---|
| a animação, com nome | `Clip` | `FrameClip` |
| tocar | `Mixer::play(clip, fade)` | `FramePlayer::play(nome)`, sem passagem aos poucos |
| andar o tempo | `Mixer::advance(segundos)` | `FramePlayer::advance(segundos)` |
| velocidade | `Playing::speed` | `FramePlayer::speed`, só para a frente |
| laço | `Playing::loop`, de quem toca | `FrameClip::loop`, da animação |
| o instante | `Playing::time` | `FramePlayer::time()` |

## Testes

| Teste | O que confere | Precisa de |
|---|---|---|
| `frames` | só com números: a mesma duração e os mesmos avisos a 30, 60 e 144 quadros por segundo e com passos irregulares; velocidade, pausa e troca; o arquivo que volta igual byte a byte, e mais de setenta arquivos estragados recusados na linha certa | nada |
| `sprites_photos` | o exemplo, com o herói tocado pela animação, sai igual em duas voltas e na janela | placa de vídeo e `Xvfb` |

## O que ainda não faz

- **Celular:** nada disto foi conferido no Android. A mesma duração nele é da tarefa 2.6.
- **De trás para a frente:** `speed` negativo fica parado. Faça outra animação com os quadros na ordem contrária.
- **Passagem aos poucos e mistura:** não há, entre quadros desenhados. A troca é seca.
- **Abrir a imagem:** `imagem` é só o nome do arquivo; quem a leva para a placa é o jogo.
- **Cena de arquivo:** ligar uma peça de um `.cena.toml` a uma folha de quadros fica para as tarefas que montam o projeto 2D.
- **Conferir no terminal:** não há comando que confira ou arrume um `.quadros.toml`, como o `cena` faz com a cena; `load_frames` diz os defeitos.
- **Editor:** não há painel para marcar quadros e avisos com o mouse; o arquivo se escreve à mão ou por código. O do personagem que anda nas
  quatro direções sai pronto do [personagem por partes](personagem-por-partes.md).
