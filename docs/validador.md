# Validador

Diz se um commit cumpre as regras e entrega um **hash** que qualquer pessoa pode conferir.

## Hoje

`python3 ferramentas/validar.py rodar` faz o seguinte:

1. Recusa pasta com mudança não guardada.
2. Extrai o commit numa pasta à parte. O que vale é o que está no git, não o que está na sua máquina.
3. Roda as etapas de [validador/etapas.toml](../validador/etapas.toml): regras do repositório, compilação do motor e dos exemplos, e os
   testes deles. [Só refaz o que mudou](#só-o-que-mudou); com `--completa`, faz tudo do zero.
4. Grava o recibo em `out/recibos/`, com commit, árvore de arquivos, base e o certificado dela, de onde vem a lista de quem
   assina, versão do validador, etapas, o que não é coberto e hash.

O recibo não guarda hora nem máquina. Por isso **o mesmo commit, com a mesma base, dá o mesmo hash em qualquer computador**, e quem revisa
confere rodando de novo:

```
python3 ferramentas/validar.py conferir recibo.json            # o recibo está inteiro e fala deste commit?
python3 ferramentas/validar.py conferir recibo.json --refazer  # e o resultado se repete aqui?
```

O ramo precisa trazer a ponta da `develop`: só assim o que foi testado é igual ao que fica depois da junção.

Se a mudança mexe no próprio validador, ou na lista de quem pode assinar, `conferir` avisa e para. Só a manutenção segue, com `--validador-novo`, depois de ler.

### Só o que mudou

O validador guarda, em `out/validador/`, o que compilou e a marca de cada teste que passou. A marca é o resumo do **conteúdo** que o teste usa: o
programa pronto, as sombras e letras ao lado dele, o roteiro, os dados e como o `CMakeLists.txt` o descreve. Na volta seguinte, o que tem a mesma marca não roda de novo.

- **Quem decide é o programa pronto.** Mudar um módulo refaz os testes de todos os programas em que ele entra, porque interface igual não garante
  comportamento igual. Os outros ficam.
- **O teste lê outro arquivo do projeto?** Diga qual no `CMakeLists.txt` dele, com `REQUIRED_FILES`.
- **Falhou ou foi pulado, não há marca:** roda de novo na próxima.
- **Os testes das ferramentas** rodam numa pasta que só tem o que a etapa declara em `olha`, e a marca deles é o conteúdo dela. Se um precisar de mais
  alguma coisa, falha na hora, e a lista se corrige.
- **Trocou o compilador, o driver ou o Python:** tudo recomeça.
- **Cada cópia tem a sua memória.** A de quem revisa não sabe o que a de quem escreveu já passou.

```
python3 ferramentas/validar.py rodar               # enquanto se trabalha: só o que mudou
python3 ferramentas/validar.py rodar --completa    # do zero, numa pasta nova. É a de quem revisa, e vale antes de juntar
```

O hash é o mesmo nos dois. Uma versão, um certificado e a validação isolada são sempre do zero.

O que a memória não vê: biblioteca do sistema ou imagem do Docker trocada por outra; sobra, na pasta compilada, de um programa que o projeto não faz mais;
e cabeçalho novo com o nome de outro que já existe noutra pasta. A completa pega todos. Desconfiou? Apague `out/validador/`.

### Placa de vídeo

Onde há placa e `Xvfb`, os testes de janela, teclado e foto rodam numa tela virtual, e se um falha não há recibo. Onde não há placa, como no Docker e
na caixa de alguns agentes, eles são pulados com um aviso. O recibo não conta esses testes, para o hash ser o mesmo nos dois casos.

Os de janela, teclado e painel rodam também numa **placa imitada pelo processador**, onde o Mesa a instalou. Assim quem não tem placa ainda vê se o
motor desenha. Se um falha, também não há recibo, e o recibo também não os conta.

Testes de programas diferentes rodam juntos, cada um na sua tela. Se outro programa estiver usando a placa, a etapa espera até dez minutos e depois
reprova: dois juntos nela atrasam os dois.

### Não travar a máquina

- **Um quarto das threads**, e no mínimo duas, para tudo o que o validador abre, com prioridade baixa: os seus programas passam na frente. Muda-se com
  `ATELIE_PROCESSADORES=8`.
- **Teto de 5 GB** para cada etapa, somando tudo o que ela abre. Passou, ela para e reprova. Muda-se com `ATELIE_MEMORIA=8g`.
- **Quantos arquivos compilar juntos** sai desses tetos e da memória livre na hora.
- **Uma compilação por vez na máquina.** Duas validações em cópias diferentes não se atropelam: a segunda avisa e espera. A isolada, no Docker,
  entra na mesma fila.
- **Dez minutos** por etapa. O que ela deixar aberto é fechado, também quando alguém manda o validador parar.
- **Limite:** morto à força, com `kill -9`, o validador não fecha nada e larga a vez. Pare o que sobrou antes de validar de novo.

O `ferramentas/gate` faz o mesmo na pasta como está, e guarda o compilado em `build-validador/`.

Compilar ou testar à mão entra nos mesmos tetos e na mesma fila com `ferramentas/pesado.py` na frente:

```
ferramentas/pesado.py cmake --build build
ferramentas/pesado.py ferramentas/ctest.py build -R input
```

### Tempo

Cada etapa diz quanto demorou, e a conta fica guardada nesta máquina, em `~/.local/state/atelie/tempos.csv`, uma linha por etapa. No recibo não
entra, porque o hash precisa ser igual em todo lugar. Para saber o que mais demora:

```
python3 ferramentas/validar.py tempos
```

A espera na fila conta à parte. O que roda dentro do Docker mostra o tempo na tela, mas não o guarda.

### O que o hash não prova

Ele prova que o recibo está inteiro. **Não prova que alguém rodou os testes**: quem conhece o formato consegue calcular um hash de aprovado
sem rodar nada. Quem responde pelo resultado assina: é o [certificado](certificado.md). Quem não quer confiar na assinatura refaz.

Rodado direto, o validador **não isola** o código. Para mudança de fora, use `python3 ferramentas/isolado.py`, que a roda no Docker sem rede,
sem senha e sem ver as suas pastas: [como funciona](docker.md#mudança-de-quem-você-não-conhece).

## Depois: a imagem

A imagem já existe, em [docker/Dockerfile](../docker/Dockerfile). Quando houver servidor, ela passa a rodar sozinha, sem depender de serviço
de fora.

| Parte | O que faz |
|---|---|
| Vigia | pergunta ao GitHub, de tempos em tempos, se há pedido novo. Não abre porta para a internet |
| Imagem | roda as etapas sem rede, sem senha, com arquivos só de leitura e teto de memória, processador e tempo |
| Assinador | fica **fora** da imagem, com a chave. Assina o hash e grava `atelie/validador` no commit |
| Porteiro | confere assinatura e revisão por outro modelo, grava `atelie/revisao` e libera a junção |

Regras do desenho:

- **Código de estranho nunca vê a chave.** A imagem só devolve o resultado; quem assina é outro processo.
- **As etapas vêm da base**, não do pedido. Um pedido que afrouxa o validador não se aprova sozinho.
- **A imagem tem versão fixa**, pelo resumo dela, e o recibo diz qual foi usada.
- **O GitHub cobra os dois avisos** antes de aceitar a junção em `develop` e `main`.
- **Primeiro pedido de alguém novo** espera a manutenção liberar, antes de rodar.
- Não usamos o executor do GitHub Actions no nosso servidor: em repositório público, qualquer pedido rodaria código nele.

## Quem cobra o quê

| Regra | Quem cobra hoje |
|---|---|
| teste, roteiro, licença, link, segredo e título de commit | o validador |
| o motor e os exemplos compilam sem aviso, e os testes deles passam | o validador; os que pedem placa de vídeo, só onde há uma |
| parecer favorável para o hash atual, de outro agente e outro modelo | `conferir.py pr`, rodado pela manutenção antes de juntar |
| formato da assinatura, e assinatura quando a IA está como coautora | o validador |
| modelo do pedido igual ao dos commits assinados | `conferir.py pr` |
| IA que não se declarou em lugar nenhum | quem revisa: um programa não tem como saber |
| ramo com a `develop` mais nova, e corrente de certificados inteira quando não está [pausada](certificado.md) | o validador |
| certificado de alguém da lista, em todo pedido | ninguém: [pausado](certificado.md) |
| envio direto a `main` e `develop` | a proteção de ramo do GitHub |

O GitHub não deixa uma conta aprovar o próprio pedido. Enquanto os agentes usarem a conta da manutenção, a revisão entra como comentário e
pelo aviso `atelie/revisao`, não pelo botão de aprovar.
