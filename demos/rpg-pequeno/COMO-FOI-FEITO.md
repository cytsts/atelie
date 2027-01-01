# Como foi feito o RPG pequeno

O passo a passo, na ordem em que se fez, com o Ateliê compilado. A luta veio antes, e foi provada sem tela. Depois veio o caminho inteiro, simples, e só então o enfeite.

Os textos e as fichas são muitos para caber aqui: copie-os da pasta. O que este guia conta é o que cada passo junta, e como se vê que ele ficou certo.

## 1. As fichas e as regras da luta

Em `fichas/`, cada tipo tem um `.tipo.toml`, que diz os campos, e um `.fichas.toml`. Em `batalha/`, `cards.lua` as lê, `rules.lua` faz a conta da luta, `foes.lua` escolhe pelo
inimigo e `party.lua` cuida do grupo. Nenhum deles sabe que existe uma tela.

```
build/nucleo/testar demos/rpg-pequeno              # as contas e as lutas inteiras
build/nucleo/testar demos/rpg-pequeno --longos     # quem vence, e com que folga
```

## 2. O estado do jogo

Em `eventos/estado.toml`: as chaves que a história liga, com o que cada uma quer dizer, o dinheiro do começo, quem começa no grupo e os três scripts que o motor chama:
`regras` cria um herói, `batalha` mostra a luta, e as fichas de `item` e `equipamento` viram a bolsa.

Escreva as chaves antes dos eventos. Chave que nenhum evento usa, e evento que pede uma que não existe, a conferência acusa.

## 3. A arte

```
python3 demos/rpg-pequeno/arte/pintar.py            # tudo; ou com nomes, só aquelas
```

`gente.py` pinta os heróis e os moradores, andando e lutando; `bichos.py`, os inimigos; e `pintar.py`, o chão, as casas, os baús e os fundos. Azulejo tem 64 pontos.

## 4. Os mapas

```
python3 demos/rpg-pequeno/mapas/desenhar.py
build/nucleo/mapa demos/rpg-pequeno/mapas/*.mapa.toml
```

A vila, as casas e a mina são desenhos de letras dentro do programa: uma letra, um azulejo. A serra sai de uma lista de pontos, `PATH`, por onde passa a estrada, e das clareiras,
`GLADES`. O que não é caminho vira mata. Também dá para pintar tudo no editor de mapas.

## 5. As cenas

Uma por mapa, com o mesmo nome: `mapas/vila.mapa.toml` abre `cenas/vila.cena.toml`. Cada uma tem o mapa, a câmera que segue quem joga, `heroi`, e as peças. Peça que faz
alguma coisa tem `evento.nome`. Os números e nomes que mudam de uma para outra ficam em `valor.`:

```toml
[bau-1]
nome = "Baú"
evento.nome = "bau"
valor.item = "caldo"
valor.quantos = 2
```

Todos os baús usam o mesmo `eventos/bau.evento.toml`, e todos os inimigos à vista, o mesmo `inimigo.evento.toml`.

## 6. Os eventos

Nesta ordem, jogando a cada um:

1. `passagem`: as portas, de um mapa a outro. Com isso já se anda por tudo.
2. `acorda`, `amalia`, `tiao`, `nara`, `portao`: o começo, até a serra.
3. `inimigo` e `derrota`: a luta, e a volta ao último lugar guardado.
4. `fogueira`, `lampiao`, `cama`, `pouso`: descansar e guardar.
5. `bau`, `bau-da-chave`, `grade`, `zeca`, `bento`: achar, abrir e comprar.
6. `celeste`, `lanterna`, `farol`, `apaga-luz`: a missão, a escolha e o chefe.
7. `manha`, `fim`: o que mudou, e o fim.

```
build/nucleo/eventos demos/rpg-pequeno              # nome errado, chave sem uso, peça que não existe
build/nucleo/idiomas demos/rpg-pequeno              # texto que falta num idioma
```

A história também se testa sem janela, em `testes/historia.eventos.toml`: fale com quem for, e confira as chaves, a bolsa e as falas.

## 7. As telas da luta e do grupo

Desenhadas em `telas/`, e movidas por dois scripts:

- `batalha/tela.lua` recebe `batalha(nome, semente)`, põe o palco longe do mapa e leva a câmera até lá. Cada aviso das regras vira uma frase, um golpe e um som, um de cada vez.
  No fim, `fim_da_batalha` devolve o grupo, e o evento segue.
- `batalha/menu.lua` fica em todas as cenas, abre com **Esc** e mostra o grupo, a bolsa, as roupas e a partida.

## 8. O equilíbrio do caminho

`testes/longos/caminho.lua` joga trezentas vezes as lutas que estão no caminho, e diz em que nível se chega ao chefe. Mudou um inimigo de lugar? Mude a lista lá e rode de novo.

## 9. O percurso

`testes/percurso.txt` joga do menu ao fim, com as teclas de uma pessoa. Quem o escreve é um robô, que anda, conversa e luta sozinho:

```
build/testes/jogador/atelie_rpg_test demos/rpg-pequeno motor/fonts/NotoSans-Regular.ttf \
  demos/rpg-pequeno/testes/caminho.txt --gravar demos/rpg-pequeno/testes/percurso.txt
python3 ferramentas/conferir.py demo demos/rpg-pequeno
```

Aonde ele vai está em `testes/caminho.txt`. Mudou um mapa, um inimigo ou uma ficha? O percurso gravado deixa de servir, e o robô faz outro.
