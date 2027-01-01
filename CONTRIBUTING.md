# Como cooperar

Toda ajuda conta: código, arte, tradução, documentação, teste e relato de defeito. Leia antes o [código de conduta](CODE_OF_CONDUCT.md).

## Por onde começar

1. Escolha no [roteiro](ROTEIRO.md) uma tarefa marcada "qualquer" cujas dependências já estejam prontas.
2. Comente na tarefa do GitHub que vai fazê-la. Uma pessoa ou agente por tarefa.
3. Ideia fora do roteiro: abra uma tarefa antes do código, para não gastar seu tempo à toa.

**Por enquanto, só Linux.** É nele que tudo precisa funcionar primeiro. Windows e Mac vêm depois, quando houver tempo e gente para cuidar.

## O caminho de uma mudança

O projeto segue o gitflow. Detalhes em [docs/fluxo.md](docs/fluxo.md).

1. Crie o ramo `feature/<tarefa>-assunto` a partir de `develop`.
2. Faça commits atômicos: um assunto por commit, e o projeto funciona em todos eles.
3. Escreva o teste junto. Conserto de defeito leva um teste que falhava antes.
4. Compile o módulo em que mexeu e rode o teste dele.
5. Outra pessoa, ou outro agente **com outro modelo**, lê o código, sem compilar. Quem escreveu nunca aprova o próprio trabalho.
6. Aprovada, a tarefa entra no ramo `pre-release/N`, com pelo menos dez. Ali se compila, se testa e se conserta tudo junto, com
   `python3 ferramentas/validar.py rodar`. O [certificado](docs/certificado.md) está pausado: ninguém precisa assinar.
7. A pré-release inteira é revisada por quem não escreveu nada dela, com o validador do zero, e vira um pedido só para `develop`.
8. Ajustou? Valide de novo e volte para revisão, sempre, por menor que seja o ajuste. Só entra o que foi aprovado do jeito que está.
9. São até três revisões. Se a terceira for contrária, o pedido espera a decisão de uma pessoa da manutenção.

Título de commit: `tipo(escopo): o que muda`, até 100 letras. Tipos: `feat`, `fix`, `docs`, `style`, `refactor`, `perf`, `test`, `build`,
`chore`, `revert`.

Texto em português do Brasil, no projeto e nas demos; nomes no código em inglês. Se português não for a sua língua, escreva em inglês ou
espanhol, e a gente traduz.

## Código feito com IA

É aceito, com quatro regras:

1. **Diga.** Cada commit feito com IA leva no rodapé o programa, o modelo e, se ele disser, o esforço:
   `Implementado-por: Codex (gpt-6.1-terra, esforço high)`. O modelo vai em minúsculas e sem espaço, e o pedido de mudança repete o
   mesmo nome. Commit feito por pessoa não precisa de assinatura: o git já diz de quem é. Código de IA não é julgado com mais dureza;
   esconder é que é problema.
2. **Você responde por ele.** Leia tudo e saiba explicar cada linha.
3. **Nada copiado.** Se o agente trouxe trecho de outro projeto, diga de onde e confira a licença.
4. **Um pedido por vez.** Pedidos em massa, sem leitura, são fechados.

Regras para o próprio agente: [AGENTS.md](AGENTS.md).

## Licenças

- Sua contribuição entra com a licença do arquivo: MIT, ou GPL 3.0 ou mais nova em `pontes/blender/`. Você continua dono do que fez.
- Peça de fora só entra com uma linha em [licencas.toml](licencas.toml). O `gate` recusa licença que não pode.
- Imagem, som, letra ou modelo, nosso ou de fora, só entra com a [ficha](arte/LEIA-ME.md#ficha-de-cada-arquivo): autor, origem e licença.

| Como entra | Licenças aceitas |
|---|---|
| Dentro do programa | MIT, MIT-0, Apache 2.0, BSD, Zlib, ISC, Boost (BSL-1.0), CC0 e Unlicense |
| Programa ao lado, em outro processo | as de cima, MPL, LGPL e GPL |
| Arte | CC0, CC BY e CC BY-SA, sempre com crédito. Letras, também na SIL Open Font 1.1 |
| Texto | as de arte e as de dentro do programa |

Não entram: licença que proíbe uso comercial ou obra derivada, licença "só para pesquisa" e arte de origem desconhecida.

## Relatar um defeito

Conte o que fez, o que esperava e o que aconteceu, com versão, sistema e placa de vídeo. Falha de segurança não vai em tarefa pública:
veja [SECURITY.md](SECURITY.md).
