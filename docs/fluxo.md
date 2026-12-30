# Fluxo de trabalho

O projeto segue o gitflow.

| Ramo | Para quê | Nasce de | Volta para |
|---|---|---|---|
| `main` | só versões publicadas, cada uma com etiqueta `vX.Y.Z` | — | — |
| `develop` | o trabalho pronto da próxima versão | `main` | — |
| `feature/<tarefa>-assunto` | uma tarefa do roteiro | `develop` | `develop` |
| `release/X.Y.0` | fechar o marco `X.Y`: só conserto e texto | `develop` | `main` e `develop` |
| `hotfix/X.Y.Z` | defeito grave numa versão publicada | `main` | `main` e `develop` |

`main` e `develop` só mudam por pedido de mudança. A junção guarda os commits (`--no-ff`): commit atômico que some na junção não serve.

## Uma tarefa

1. **Pegar.** Comentar na tarefa do GitHub. Dependências prontas, uma pessoa ou agente por vez.
2. **Copiar.** `python3 ferramentas/copia.py criar 1.5 agente-a` faz um clone separado, já no ramo certo. `ATELIE_COPIAS` ou `--em` escolhem
   a pasta, que pode ficar em outro disco. Nada é dividido entre agentes, nem o `.git`.
3. **Fazer.** Teste junto, `ferramentas/gate` verde, commits atômicos.
4. **Validar.** `python3 ferramentas/validar.py rodar` grava o recibo. O hash vai no pedido.
5. **Pedir.** Pedido para `develop`, com o modelo preenchido.
6. **Revisar.** Outro agente, com **outro modelo**, ou outra pessoa. Ele roda o validador de novo e compara o hash.
7. **Ajustar e revisar de novo.** Todo ajuste volta para revisão, sempre, mesmo o de uma linha e mesmo o que o revisor pediu. A revisão
   vale para um hash só: mudou o commit, ela deixou de valer.
8. **Juntar.** Só a manutenção, com parecer favorável para o hash atual. Antes, ela passa o texto do pedido por
   `python3 ferramentas/conferir.py pr`, com o recibo que ela mesma gerou. Parecer contrário, revisor ou modelo repetido, hash diferente e
   ajuste sem nova revisão são recusados. Isso fica fora do `gate`, porque o texto do pedido mora no GitHub, não no commit.
9. **Limpar.** `python3 ferramentas/copia.py apagar 1.5 agente-a`.

Quem revisa não conserta. Não há limite de voltas. Se os dois não concordarem sobre um ponto, a manutenção decide o ponto, e o ajuste que
sair daí também é revisado.

## Uma versão

Cada marco do [roteiro](../ROTEIRO.md) vira uma versão. Ela só sai com o **teste de regressão** aprovado:

1. Criar `release/X.Y.0`, com `VERSAO` e `CHANGELOG.md` na versão nova.
2. `python3 ferramentas/validar.py rodar --versao --base main`: todas as etapas, mais as que só rodam em versão.
3. A **prova da versão**, escrita no marco. As provas dos marcos anteriores rodam de novo e têm de continuar passando.
4. Fotos e tempos comparados com os da versão anterior, quando o marco 0.1 trouxer o comparador.
5. Cenas e arquivos salvos na versão anterior abrem na nova.
6. Outro modelo revisa o resultado, e de novo a cada conserto. A manutenção junta em `main`, põe a etiqueta e leva de volta a `develop`.

Regressão reprovada não vira nota de rodapé: ou conserta, ou a versão espera.
