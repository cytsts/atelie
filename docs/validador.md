# Validador

Diz se um commit cumpre as regras e entrega um **hash** que qualquer pessoa pode conferir.

## Hoje

`python3 ferramentas/validar.py rodar` faz o seguinte:

1. Recusa pasta com mudança não guardada.
2. Extrai o commit numa pasta limpa e temporária. O que vale é o que está no git, não o que está na sua máquina.
3. Roda as etapas de [validador/etapas.toml](../validador/etapas.toml).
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

### O que o hash não prova

Ele prova que o recibo está inteiro. **Não prova que alguém rodou os testes**: quem conhece o formato consegue calcular um hash de aprovado
sem rodar nada. Quem responde pelo resultado assina: é o [certificado](certificado.md). Quem não quer confiar na assinatura refaz.

Rodado direto, o validador **não isola** o código. Para mudança de fora, use `docker compose run --rm validar`: sem rede, com o projeto só
para leitura e com teto de memória. Mesmo assim, leia antes a mudança de quem você não conhece.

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
| parecer favorável para o hash atual, de outro agente e outro modelo | `conferir.py pr`, rodado pela manutenção antes de juntar |
| formato da assinatura, e assinatura quando a IA está como coautora | o validador |
| modelo do pedido igual ao dos commits assinados | `conferir.py pr` |
| IA que não se declarou em lugar nenhum | quem revisa: um programa não tem como saber |
| ramo com a `develop` mais nova, e corrente de certificados inteira | o validador |
| certificado de alguém da lista, em todo pedido | `validar.py confiar --pedido`, rodado pela manutenção; o GitHub, na tarefa 1.12 |
| envio direto a `main` e `develop` | a proteção de ramo do GitHub |

O GitHub não deixa uma conta aprovar o próprio pedido. Enquanto os agentes usarem a conta da manutenção, a revisão entra como comentário e
pelo aviso `atelie/revisao`, não pelo botão de aprovar.
