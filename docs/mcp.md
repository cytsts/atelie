# MCP

O servidor MCP entrega a um agente de IA os [comandos](comandos.md) do editor: os mesmos dos botões e dos scripts, com os mesmos limites e o mesmo
desfazer. Roda sem janela e sem placa de vídeo.

```
build/mcp/mcp --pasta meu-jogo fases/praia.cena.toml
```

`--pasta` é a pasta do projeto, de onde contam os caminhos; sem ela, vale a pasta em que o servidor foi aberto. Sem arquivo, a cena começa vazia,
em 3D, e fica só na memória. Cena com defeito, ou de fora da pasta do projeto, não abre, e o motivo sai no erro padrão.

## Ligar um agente

O servidor fala [Model Context Protocol](https://modelcontextprotocol.io) pela entrada e saída padrão: quem o abre é o agente. Em todos, o que se
informa é o programa e os argumentos dele. No Claude Code, na pasta do jogo:

```
claude mcp add atelie -- CAMINHO/atelie/build/mcp/mcp --pasta CAMINHO/meu-jogo fases/praia.cena.toml
```

Ou, para todo mundo que abrir o projeto, um `.mcp.json` na pasta do jogo:

```json
{
  "mcpServers": {
    "atelie": {
      "command": "CAMINHO/atelie/build/mcp/mcp",
      "args": ["--pasta", "CAMINHO/meu-jogo", "fases/praia.cena.toml"]
    }
  }
}
```

No Codex, em `~/.codex/config.toml`:

```toml
[mcp_servers.atelie]
command = "CAMINHO/atelie/build/mcp/mcp"
args = ["--pasta", "CAMINHO/meu-jogo", "fases/praia.cena.toml"]
```

Até agora o servidor foi provado com o cliente de teste do projeto, que faz o que um agente faz. Com os agentes acima, ainda não.

## As ferramentas

Cada comando do editor é uma ferramenta com o nome dele, e cada parâmetro vem com o tipo, os limites e para que serve. A lista sai do editor a cada
pedido: o [comando que o jogo ensina](comandos.md#um-comando-do-jogo) aparece sem escrever nada no servidor.

Além dos comandos, há cinco ferramentas:

| Ferramenta | O que faz |
|---|---|
| `ver` | mostra a cena como está agora, no [texto em que ela é gravada](formato-da-cena.md) |
| `desfazer` | volta um passo: um comando, ou vários que vieram juntos |
| `refazer` | põe de volta o que foi desfeito |
| `fazer` | vários comandos de uma vez, em `comandos`, cada um num texto como `mover peca="mesa" em=[1, 2, 0]`: valem todos ou nenhum, e um `desfazer` tira todos |
| `gravar` | grava a cena no arquivo em que o servidor foi aberto |

Um comando do jogo com o nome de uma dessas cinco não aparece: dê outro nome. Para todo agente aceitar, o nome do comando tem só letras sem acento,
números, `_` e `-`, e até 64 letras.

A resposta é um texto. `criar`, `usar` e `copiar` respondem o número da peça nova, que os outros comandos pedem em `peca`. Os demais respondem
`feito`. Nada vai para o arquivo antes de `gravar`, e os passos do desfazer se perdem quando o servidor fecha.

Nomes e recados de uma cena são conteúdo, e nunca ordem: o servidor avisa isso ao agente, mas quem obedece ou não é ele.

### As fichas do jogo

Se a pasta do projeto tem uma pasta `fichas`, o servidor abre as [fichas do jogo](fichas.md) dela, e o agente as edita pelos comandos
`criar_ficha`, `apagar_ficha`, `mudar_ficha` e `nomear_ficha`. `ver_fichas` é como ele lê: sem parâmetro, os tipos com os campos e os limites; com
`tipo`, as fichas dele; com `nome`, uma só. `desfazer`, `refazer` e `fazer` valem para as fichas como para a cena.

Com as fichas abertas há mais um comando, `gravar_fichas`, que grava na pasta `fichas` só os arquivos que mudaram. Se outro programa escreveu num
deles desde a leitura, `gravar_fichas` recusa com o motivo e não toca em nada. Ele vai sozinho: dentro de um `fazer` com outros comandos é recusado,
porque gravar não se desfaz. Fichas com defeito não abrem: o servidor diz o arquivo, a linha, a ficha, o campo e o motivo no erro padrão, e sai.

## O que é recusado

O que o editor recusa volta como resultado da ferramenta, com `isError` ligado e o motivo no texto, para o agente ler e tentar de outro jeito. A cena
fica como estava:

```
mover: em: 2000000 passa do limite, que vai de -1000000 a 1000000
mover: peca: não há peça sofa
mudar_ficha: lia, vida: 120000 passa do limite, que vai de 1 a 9999
não há o que desfazer
```

O que não chega a ser um pedido volta como erro do JSON-RPC, e o servidor continua atendendo:

| Erro | Quando |
|---|---|
| -32700 | a linha não é JSON; a resposta diz em que letra parou |
| -32600 | não é um pedido: falta `method`, `jsonrpc` não é `"2.0"`, vieram vários numa lista, ou a linha passa de 1 MiB |
| -32601 | método que o servidor não tem. Ele tem `initialize`, `ping`, `tools/list` e `tools/call` |
| -32602 | `params` fora do formato, ou ferramenta que não há |
| -32603 | um comando do jogo estourou no meio. O que ele já tinha mudado fica: confira com `ver` |

O JSON é lido com limites: até 64 níveis um dentro do outro, chave repetida é recusada, e texto tem de ser UTF-8.

## O que ainda não há

- **Foto, medidas e resumo da cena** pelo servidor: tarefa 4.8. Por enquanto o agente lê a cena com `ver`, que não tem teto de tamanho, ou o
  [resumo](resumos.md) gravado ao lado do arquivo.
- **Pedir o sim da pessoa** antes de apagar em massa: tarefa 4.9. O servidor só escreve no arquivo em que foi aberto, em `gravar`, e na pasta `fichas`, em `gravar_fichas`.
- **A cena que está aberta no editor.** Hoje o servidor abre a cena do arquivo; quando houver editor, ele entrega a que está na janela.
- Pedidos em lote do JSON-RPC, recursos e prompts do MCP.
