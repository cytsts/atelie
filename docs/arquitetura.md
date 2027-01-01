# Arquitetura

Desenho. Do que está aqui, já há código do motor, dos [modelos](modelos.md), da [animação](animacao.md), da cena em texto, dos comandos, da [janela do editor](paineis.md), do [servidor MCP](mcp.md) e do [Blender ao lado](programa-ao-lado.md), ainda sem a memória dividida. O que já foi medido está dito. Os alvos estão em [plataformas.md](plataformas.md), e a cena em [cenas.md](cenas.md).

```
 pessoa ──► painéis ─┐                       ┌─► motor ──► tela
 script Lua ─────────┼─► comandos ──► cena ──┤
 agente ──► MCP ─────┘   (desfazer)          └─► arquivos em texto e resumo para IA
                              │
                              ├─► Blender ao lado   (memória dividida)
                              ├─► Krita, GIMP, PhotoCraft   (arquivo vigiado, depois MCP)
                              └─► agentes   (ACP)
```

## Uma porta só: os comandos

Tudo o que muda a cena passa por um comando com nome, parâmetros com limites e jeito de desfazer. Botão, script e agente usam os mesmos.
Um comando novo aparece nos três sem código a mais, e o que um agente fez se desfaz como o que uma pessoa fez. A lista está em [comandos.md](comandos.md).

## Integração com outros programas

Quanto mais perto, melhor. A ordem de preferência é:

1. **Dentro:** biblioteca de licença permissiva, compilada junto.
2. **Ao lado, ligado de verdade:** outro processo, com memória dividida e comandos. É o caso do Blender.
3. **Arquivo vigiado:** o programa salva, o Ateliê relê. Serve para qualquer um, desde o primeiro dia.

### Biblioteca que se pode trocar

Biblioteca de fora que entra a partir de agora, como o Jolt, o Lua, o Box2D e o som, fica num módulo só, atrás de uma interface nossa. O jogo, a cena e os
comandos falam com a interface, e nada fora do módulo inclui o cabeçalho dela. Trocar é escrever outro módulo com a mesma interface e passar nos
mesmos testes.

A troca não sai de graça: dois motores de física nunca dão o mesmo pulo, e os jogos prontos pedem reajuste. O desenho não segue esta regra: o motor é
feito em cima do The Forge, que aparece nos nossos cabeçalhos.

### Blender

Todos os recursos dele ficam ao alcance do Ateliê: Python, Geometry Nodes, modificadores e render. Ele não entra no nosso processo por dois
motivos: a GPL dele passaria a valer para o Ateliê inteiro, e um erro nele derrubaria a cena.

- **Sem janela:** um Blender fica aberto esperando pedidos: [como usar](programa-ao-lado.md). Hoje o resultado do script volta em texto; a malha
  pela memória, sem gravar arquivo, vem em seguida.
- **Com janela:** abrir a peça, mexer à vontade e salvar. A cena atualiza e guarda posição e material.
- O código que usa `bpy` fica em `pontes/blender/`, com GPL 3.0 ou mais nova. O formato da memória dividida é simples e documentado, para
  que outro programa possa usá-lo.

Medido em 30/12/2026, só o lado do Blender 5.3.1, já aberto, ao mudar uma medida da peça:

| Triângulos | Pela memória | Gravando GLB |
|---|---|---|
| 12 mil | 5 ms | 80 ms |
| 786 mil | 0,19 s | 1,5 s |
| 3,1 milhões | 1,1 s | 8,9 s |

### Pintura

| Programa | Abre `.kra` | Camadas de volta ao Krita | Sem janela |
|---|---|---|---|
| Krita | sim | é o dono do formato | a testar |
| PhotoCraft 0.23.1 | sim, sem camada vetorial | grava `.ora`, que o Krita abre | sim, com MCP |
| GIMP 3 | a testar | por `.ora`, a testar | a testar |

Para mostrar um `.kra` na cena não é preciso nenhum deles: o arquivo é um zip e traz a imagem pronta em `mergedimage.png`. O `.ora` também, e o `.psd`
traz a dele no fim. Quem lê os três, e o `.png`, é o motor: [como usar](../motor/LEIA-ME.md#arquivos-de-pintura).

### Agentes

- **MCP:** o Ateliê oferece os comandos, a foto da cena e as medidas. Serve para qualquer agente. Os comandos já estão: [mcp.md](mcp.md).
- **ACP:** protocolo aberto para conversar com o agente dentro do editor. Ao abrir a conversa, o editor já entrega o MCP a ele.
- Ler é livre. Rodar script livre, apagar em massa e sair da pasta do projeto pedem o sim da pessoa.

## Pastas

| Pasta | O que tem | Licença |
|---|---|---|
| `motor/` | desenho, janela, som e arquivos | MIT |
| `jogador/` | o programa que abre a pasta de um projeto 2D e roda o jogo, com a lista dos módulos que se ligam a ele: [projeto.md](projeto.md); o primeiro é a [física na cena](fisica-na-cena.md) | MIT |
| `editor/` | a janela e os painéis que se encaixam: [paineis.md](paineis.md); a vista 3D em que se escolhe, move e alinha: [montar.md](montar.md) | MIT |
| `nucleo/` | cena, peça pronta, [mapa de azulejos](mapa-de-azulejos.md), comandos, desfazer, resumos para IA, [partida guardada](salvar.md), [scripts](scripts.md), com o Lua escondido num arquivo só, e o [programa ao lado](programa-ao-lado.md); roda sem placa de vídeo | MIT |
| `fisica/` | colisão, raios e consultas, com o Jolt escondido dentro, em 3D: [fisica.md](fisica.md), e o Box2D, em 2D: [fisica-2d.md](fisica-2d.md); e achar caminho: [caminhos.md](caminhos.md) | MIT |
| `animacao/` | ossos, movimentos, mistura e pé no chão; só conta, sem placa de vídeo: [animacao.md](animacao.md) | MIT |
| `mcp/` | servidor para agentes | MIT |
| `pontes/blender/` | o que roda dentro do Blender: o script que espera os pedidos, e os exemplos | GPL 3.0 ou mais nova |
| `pontes/pintura/` | vigia de arquivos e conversa com os programas de pintura; a leitura de `.kra`, `.ora` e `.psd` ficou no motor, junto das outras imagens | MIT |
| `demos/` | onze jogos pequenos, com testes e passo a passo: [demos.md](demos.md) | MIT; na arte, a licença de cada arquivo |
| `ferramentas/` | regras do repositório | MIT |

As pastas nascem com a primeira tarefa que precisar delas.
