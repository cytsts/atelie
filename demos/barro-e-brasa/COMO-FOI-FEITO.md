# Como foi feito

O passo a passo para refazer Barro e Brasa do zero. Cada passo termina com algo que se confere antes de ir ao seguinte. O que é cada pasta está no
[README](README.md#mexer-no-jogo).

## 1. O mapa, antes de qualquer código

Desenhe as salas no papel e responda três perguntas: o que cada habilidade abre, em que ordem se pode pegá-las, e como se volta de cada lugar. Escreva as
respostas no README.

Passe o desenho para `regras/route.lua` como uma lista de lugares e ligações: "de b2 para o alto de b2, precisa do duplo". Uma sala com um pedaço que só se
alcança com uma habilidade é dois lugares. `explore` anda por todos os estados possíveis, e `stuck` diz de quais não se chega ao fim.

**Confere:** `testes/route.lua`. Apague uma ligação de volta, e o teste diz onde se fica preso.

## 2. As salas em texto

Uma tela tem 20 por 11 azulejos de 16 pontos: 320 por 176, que cabe quatro vezes certinho em 1280 por 720. Cada sala é um texto em `salas/`, e
`salas/mundo.txt` diz o lugar dela. Todas ficam no mesmo mundo, lado a lado. Por isso o lugar da Moringa não muda quando ela troca de sala.

`regras/rooms.lua` lê, recusa o que está errado e responde: é parede aqui? há perigo ali? que coisas há nesta sala? `boxes` junta as casas de parede em
retângulos, para o chão não ter emenda em que se tropece.

**Confere:** `testes/rooms.lua`: as bordas das salas vizinhas casam, e o desenho tem as mesmas passagens do passo 1.

## 3. O estado, que é o que se guarda

`regras/state.lua`: uma tabela só, com o último forninho, a vida, as habilidades, as portas, o que já se viu e o tempo. `guardar` e `recuperar` são do motor.
Bicho e jarro não entram: voltam quando se entra na sala.

**Confere:** `testes/state.lua`: guardar e recuperar devolve tudo; apagar-se volta ao que estava guardado.

## 4. A arte e o som

`arte/fazer.py` chama `pintura.py` e `toques.py`, em Python puro. O terreno tem 47 desenhos por área, um para cada jeito de ter vizinhos, como em
[mapa de azulejos](../../docs/mapa-de-azulejos.md). Faça primeiro a heroína, com a silhueta legível em 24 pontos, e escureça o fundo até ela saltar aos olhos.

**Confere:** `python3 arte/fazer.py conferir`, e os seus olhos, com a imagem ampliada quatro vezes.

## 5. Andar e pular

A física é do motor, que já tem a tolerância de borda, o pulo guardado e o corte ao soltar a tecla. `fisica.gravidade = 620` no projeto e a altura de 45
pontos na ficha dão um pulo de três quartos de segundo.

`regras/hero.lua` decide o resto: recebe o que a pessoa quer e o que há em volta, e devolve o que pedir à física. O pulo na parede trava o lado por 0,13 s;
sem isso a pessoa, que ainda segura para a parede, volta a ela e não sobe.

**Confere:** `testes/hero.lua`.

## 6. A sala na cena, e a troca de sala

`scripts/view.lua` cria as peças da sala como filhas de uma peça só. Apagar essa peça limpa tudo. `scripts/game.lua` percebe que a Moringa saiu, escurece,
monta a vizinha e devolve a velocidade que ela tinha. Quem sobe por um alçapão ganha um empurrão, para não cair de volta.

A câmera, em `regras/camera.lua`, olha um pouco à frente e não sobe a cada pulo: só quando ela pisa em outra altura, ou cai muito.

**Confere:** `testes/camera.lua`. Num jogo aberto, ande de b1 a b3 e volte.

## 7. Bichos e chefe

Cada um é uma função que dá um passo e devolve o que aconteceu. Os números ficam em `fichas/`. A regra de todos: nenhum golpe sem aviso. No chefe, a ordem
dos golpes é fixa em cada fase; quem aprende, ganha.

**Confere:** `testes/foes.lua` e `testes/boss.lua`. O do chefe mede o tempo entre cada aviso e o golpe, em 40 segundos de cada fase.

## 8. As telas

O placar não segura o jogo (`prende = false`); as outras seguram. A pausa é o mapa: `regras/chart.lua` diz qual desenho vai em cada casa. As dicas citam a
tecla que a pessoa escolheu, por `opcao("teclas.pular")`.

O menu não pode começar escurecido: enquanto uma tela segura o jogo, os efeitos param, e ele ficaria preto.

**Confere:** `build/nucleo/idiomas demos/barro-e-brasa` diz se falta texto em algum idioma.

## 9. O percurso

Só aqui se sabe se cada pulo cabe. `testes/apoio/player.lua` joga no lugar dos controles, e [barro.py](../../testes/jogador/barro.py) anota as teclas. Ele achou
uma alavanca boiando fora de alcance e um sopro em dobro que não deixava pousar entre um e outro.

Nenhuma regra espera por um efeito. O escuro da troca de sala dura 0,24 s num relógio nosso, e não quando o efeito avisa que acabou. É por isso que desligar
tudo nas Opções não muda o fim.

**Confere:** os comandos do [README](README.md#rodar-testar-e-exportar).
