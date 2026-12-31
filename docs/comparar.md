# Comparar fotos e tempos

Diz na hora se a sua mudança mexeu na imagem ou no tempo dos exemplos. Precisa de placa de vídeo.

```
python3 ferramentas/comparar.py rodar                 # a pasta como está contra a develop
python3 ferramentas/comparar.py rodar --base HEAD~1   # contra outro commit
python3 ferramentas/comparar.py fotos a.png b.png     # duas fotos quaisquer
```

Cada exemplo tem **provas**: lugares e horas fixos. O comando compila os dois lados, roda as provas três vezes em cada um, alternando, e mostra:

```
FOTOS
  cenas/sala-tarde       iguais
  cenas/vale-manha       diferentes: 219774 ponto(s), 15.2621%; até 6 de 255, em 816,510; ...

TEMPOS, em ms na placa de vídeo: média das voltas e metade da variação entre elas
  cenas/vale-manha       fundo e cantos      0.75 ±0.00     1.92 ±0.34  mudou +156%
```

As fotos de antes, de agora e da diferença ficam em `out/comparacao/`. Na da diferença, o que mudou aparece claro sobre a foto escurecida.

## Como ler

- **Foto:** um ponto só, com o menor passo de cor que existe, já conta. Mudou sem você querer? Olhe a diferença antes de seguir.
- **Tempo:** só é mudança o que passa da variação das voltas somadas, de 5% e de 0,05 ms. Onde a variação é grande, use `--voltas 6`.
- Prova ou etapa que só há de um lado aparece como `nova` ou `sumiu`, e conta como mudança.
- Uma mudança que era para acontecer também aparece. O comando mostra; quem decide é você, e o revisor.
- Saída 0: nada mudou. 1: algo mudou. 2: não deu para comparar.

A foto depende da placa e do driver: compare sempre na mesma máquina. Ainda não há foto guardada no repositório, nem isto entra no recibo do
validador; é da tarefa 1.13.

## Pôr provas no seu programa

Em `check`, chame `prove`, de [proof.h](../motor/include/atelie/proof.h), com o nome de cada prova e o que põe o programa naquele estado, sempre
igual. Veja [exemplos/ola](../exemplos/ola/main.cpp). Depois, ponha o nome do programa em `PROGRAMS`, em `ferramentas/comparar.py`.
