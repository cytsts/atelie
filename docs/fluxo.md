# Fluxo de trabalho

O projeto segue o gitflow.

| Ramo | Para quê | Nasce de | Volta para |
|---|---|---|---|
| `main` | só versões publicadas, cada uma com etiqueta `vX.Y.Z` | — | — |
| `develop` | o trabalho pronto da próxima versão | `main` | — |
| `feature/<tarefa>-assunto` | uma tarefa do roteiro | `develop` | `pre-release/N` |
| `pre-release/N` | juntar, compilar e testar pelo menos dez tarefas de uma vez | `develop` | `develop` |
| `release/X.Y.0` | fechar o marco `X.Y`: só conserto e texto | `develop` | `main` e `develop` |
| `hotfix/X.Y.Z` | defeito grave numa versão publicada | `main` | `main` e `develop` |

`main` e `develop` só mudam por pedido de mudança. A junção guarda os commits (`--no-ff`): commit atômico que some na junção não serve.

## Uma tarefa

1. **Pegar.** Comentar na tarefa do GitHub. Dependências prontas, uma pessoa ou agente por vez.
2. **Copiar.** `python3 ferramentas/copia.py criar 1.5 agente-a` faz um clone separado, já no ramo certo. `ATELIE_COPIAS` ou `--em` escolhem
   a pasta, que pode ficar em outro disco. Nada é dividido entre agentes, nem o `.git`.
3. **Fazer.** Teste escrito junto e commits atômicos. Compile só o módulo em que mexeu e rode o teste dele: o resto é da pré-release. Mexeu no motor ou num exemplo, rode o [comparador](comparar.md).
4. **Ler.** Primeira revisão, só de leitura: outra pessoa, ou outro agente com **outro modelo**, lê a qualidade do código, sem compilar nem
   testar. Contrária, a tarefa volta para conserto e não segura as outras.
5. **Juntar na pré-release.** As tarefas aprovadas entram uma a uma em `pre-release/N`, pelo menos dez por vez. As que mexem nos mesmos
   arquivos vão na mesma, e cada conflito é resolvido ali, uma vez só.
6. **Compilar, testar e consertar.** Tudo junto, com `python3 ferramentas/validar.py rodar`. A tarefa que não tiver conserto rápido sai e
   espera a próxima.
7. **Revisar de novo.** Um revisor só, com um modelo que **não escreveu nada** da pré-release. Ele roda o validador do zero, com `--completa`,
   compara o hash e lê os consertos e os conflitos resolvidos. Todo ajuste volta para revisão, mesmo o de uma linha: ela vale para um hash só.
8. **Terceira é a última.** Se duas revisões da pré-release não aprovarem, vem uma terceira. Favorável, passa. Contrária, o trabalho para e
   espera uma pessoa da manutenção, que aprova como está, abre uma rodada nova com o que ajustar ou fecha o pedido.
9. **Pedir e juntar.** Um pedido só para `develop`, com o modelo preenchido, a lista das tarefas e um `Closes` para cada uma. Só a manutenção
   junta, com parecer favorável para o hash atual. Antes, ela passa o texto do pedido por `python3 ferramentas/conferir.py pr`, com o recibo
   que ela mesma gerou. Parecer contrário, revisor ou modelo repetido, hash diferente e ajuste sem nova revisão são recusados. Campo escondido
   em comentário ou bloco de código é proibido. A decisão de uma pessoa também vale para um hash só. Isso fica fora do `gate`, porque o texto
   do pedido mora no GitHub, não no commit.
10. **Limpar.** `python3 ferramentas/copia.py apagar 1.5 agente-a`.

Quem revisa não conserta. Um programa não sabe se foi mesmo uma pessoa que decidiu: a proibição está no `AGENTS.md`, e a assinatura da
manutenção vem com o validador do servidor.

## Uma versão

A versão cresce sempre em `0.x`: depois da `0.9.0` vem a `0.10.0`, sem limite. **A `1.0.0` só sai quando quem criou o projeto disser que está
maduro.** Terminar o roteiro, passar em todos os testes ou ter muita gente usando não basta, e nenhum agente propõe essa versão sozinho.

Cada marco do [roteiro](../ROTEIRO.md) vira uma versão. Ela só sai com o **teste de regressão** aprovado:

1. Criar `release/X.Y.0`, com `VERSAO` e `CHANGELOG.md` na versão nova.
2. `python3 ferramentas/validar.py certificar --versao --base main`: todas as etapas, mais as que só rodam em versão.
3. A **prova da versão**, escrita no marco. As provas dos marcos anteriores rodam de novo e têm de continuar passando.
4. Fotos e tempos comparados com os da versão anterior, quando o marco 0.1 trouxer o comparador.
5. Cenas e arquivos salvos na versão anterior abrem na nova.
6. Outro modelo revisa o resultado, e de novo a cada conserto. A manutenção junta em `main`, põe a etiqueta e leva de volta a `develop`
   por um pedido certificado como os outros: um ramo a partir da `develop`, que junta a `main`.

Regressão reprovada não vira nota de rodapé: ou conserta, ou a versão espera.
