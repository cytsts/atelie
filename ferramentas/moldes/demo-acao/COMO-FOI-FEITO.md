# Como foi feito

Passo a passo para refazer este jogo do zero, com o Ateliê compilado.

## 1. Criar a pasta

```
python3 ferramentas/novo.py "NOME DO JOGO" --demo acao
```

Ela já vem com este mesmo jogo. Para refazer, apague `regras/jogo.lua`, `testes/jogo.lua`, `scripts/` e as peças de `cenas/jogo.cena.toml`.

## 2. As regras

Em `regras/jogo.lua`: o estado é `{moedas = {}, tempo = 0}`; `pega` não conta a mesma duas vezes, e `fim` diz `"ganhou"`, `"perdeu"` ou nada.

## 3. Os testes das regras

Em `testes/jogo.lua`: pegar as três, e deixar o tempo acabar. Rode `build/nucleo/testar`.

## 4. A cena

Em `cenas/jogo.cena.toml`: o céu, as serras, o chão de azulejos de `mapas/fase.mapa.toml`, o personagem, com `corpo.tipo = "personagem"`, e três moedas, que são
sensores. A câmera segue o personagem e não sai do mapa. A peça `pausa` leva `comum/pausa.lua`.

## 5. Os scripts

1. `heroi.lua` anda e pula. A física cuida do chão e das paredes.
2. `moeda.lua`, ao ser tocada, toca o som, some e avisa `moeda_pega`.
3. `jogo.lua` recupera a partida, tira as moedas já pegas, conta o tempo, guarda a cada moeda e abre a tela `fim`.

## 6. Os textos

Todos em `idiomas/`, em português e em inglês. Na tela vai `@jogo.pausar`, e não a palavra.

## 7. O percurso

Em `testes/percurso.txt`, as teclas de uma partida inteira, com uma saída no meio. `python3 ferramentas/conferir.py demo PASTA` a joga duas vezes.
