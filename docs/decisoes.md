# Decisões

Uma por parágrafo, com o motivo. A mais nova em cima.

**01/01/2027 — Formato só muda de versão quando quebra, e quem quebra deixa um conversor com teste.** Campo novo com padrão não pede versão: senão
ela sobe a cada tarefa e deixa de dizer alguma coisa. Quem cobra é um teste, e não a memória de quem revisa: os arquivos de exemplo de cada versão
ficam guardados, com o que o leitor entende deles ao lado, e as ferramentas do MCP, numa foto. No MCP a versão das ferramentas vai em `_meta`, porque
`serverInfo` só tem nome e versão, e o conversor é o servidor seguir atendendo as chamadas de antes. A foto reprova também a ferramenta nova, até ela
entrar: o que fica de fora dela pode mudar sem ninguém ver. [Formatos](formatos.md).

**01/01/2027 — A peça é conferida do nosso lado, e o contrato diz o que ela promete.** A conta mora no núcleo, em C++, e recebe quatro listas:
posições, normais, UV e índices. Assim vale para a peça do Blender, de um glTF ou de outro programa, sem placa de vídeo e sem GPL. O que não se vê
na malha vai na tabela `[peca]` do contrato: se a borda é de propósito, em que grade ela encaixa e se o UV fica de 0 a 1. Os pontos são juntados só
quando iguais bit a bit: com folga, duas frestas pequenas passariam por peça fechada. [Guia](conferencia-de-peca.md).

**01/01/2027 — A peça viaja em memória sem nome, e o Ateliê copia o bloco antes de conferir.** O bloco é um `memfd`, e o descritor vai pelo canal
que o programa ao lado já tem, junto com a resposta. Com nome em `/dev/shm`, sobraria arquivo depois de uma queda e outro programa poderia trocar
o bloco. Mapear o bloco pouparia a cópia, mas quem o escreveu pode encolhê-lo depois de conferido, e ler dali derrubaria o Ateliê: copiado, o que
se confere é o que vira peça. O bloco leva só o que o desenho usa hoje, lugares, normais, UV e índices; material, cor e ossos entram com uma versão
nova dele. O canal passou à versão 2, porque a resposta agora diz quantas peças traz. [Guia](peca-na-memoria.md).

**31/12/2026 — O canal com o Blender é um soquete herdado, sem nome, e quem chama não fala em Blender.** Com nome na pasta temporária, sobraria
arquivo depois de uma queda e outro programa poderia entrar na conversa. Herdado, ele fecha sozinho quando um dos lados acaba, e é por aí que o
Blender sabe que o Ateliê morreu. O pedido que derruba o Blender não é repetido, e três subidas seguidas sem resposta param a volta: script que trava
uma vez trava de novo. Quem chama fala com um "programa ao lado", e outro programa entra com outro script de espera. [Guia](programa-ao-lado.md).

**31/12/2026 — A partida guardada é texto com soma, e a de antes fica ao lado.** Texto, com os valores escritos como na cena, porque o leitor já
existia e um defeito se lê a olho. A soma vai na primeira linha porque texto cortado no fim de uma linha parece inteiro. Uma cópia de segurança só,
a gravação anterior: cobre a queda de luz e o disco cheio sem encher o celular. [Salvar](salvar.md).

**31/12/2026 — O contrato de ferramenta é TOML, como a cena, e não aceita medida sem limite.** O leitor é o mesmo, e o arquivo começa por
`[ferramenta]` com `formato = 1`, do jeito que a cena começa por `[cena]`. Controle, catálogo e agente tiram do limite o que podem pedir; sem ele,
cada um inventaria o seu. [Contrato](contrato-de-ferramenta.md).

**31/12/2026 — A física se pode trocar.** O Jolt e o Box2D ficam cada um num módulo, atrás de uma interface nossa. Biblioteca de fora pode parar,
mudar de licença ou não servir no celular, e o jogo não deve ser refeito por isso. [Arquitetura](arquitetura.md).

**31/12/2026 — A cena é TOML, com um campo por linha e as peças em ordem de número.** Todo programa e toda IA já leem TOML. A ordem fixa faz o
mesmo desenho dar sempre o mesmo arquivo, desfazer devolver letra por letra e o git juntar dois ramos sem briga. O preço é a peça não ficar perto
do pai no arquivo. [Formato](formato-da-cena.md).

**30/12/2026 — Teste de placa de vídeo reprova, mas não entra no recibo.** Nem toda máquina tem placa, e o hash precisa ser um só. Quem tem
placa pega o defeito antes de pedir a junção; quem não tem ainda confere o resto. A foto certificada vem na tarefa 1.13.

**30/12/2026 — O certificado fica pausado.** Ele funciona, mas o projeto ainda não abre uma janela: primeiro algo que se veja. Validador,
hash e revisão por outro modelo continuam. [Como religar](certificado.md).

**30/12/2026 — O marco 0.5 são onze demos, não um jogo só.** Cada uma prova uma parte diferente, do toque ao mapa com história, e todas ficam
em `demos/` como exemplo e como teste. A documentação é em português do Brasil, como a do projeto. [Demos](demos.md).

**30/12/2026 — Fazer RPG sem escrever código faz parte do plano.** A [comparação com o RPG Maker](comparacao-rpg-maker.md) mostrou o que
faltava: mapa que o jogo entende, eventos, conversas e fichas. Tudo passa pelos mesmos comandos, então o agente também monta.

**30/12/2026 — Lua agora; a Seriema, só em requisitos.** Ela é em português e pode vir a ser a linguagem do projeto. As demos dizem o
que ela precisa ter, e as regras delas ficam separadas da tela para a troca não mexer no jogo. [Requisitos](seriema.md).

**30/12/2026 — Os jogos saem para Linux desktop e Android desde o começo.** Celular descoberto no fim obriga a refazer imagem, entrada e telas. Por isso
o Android vem logo depois da fundação, e os primeiros jogos completos são em 2D, pequenos, nos dois. O mínimo é Android 10 com Vulkan 1.1.
[Plataformas](plataformas.md).

**30/12/2026 — 2D e 3D são a mesma cena.** Um formato, um conjunto de comandos e um desfazer. O projeto novo abre com uma cena que já roda.
[Cenas](cenas.md).

**30/12/2026 — A versão final leva duas assinaturas, uma delas pós-quântica.** Ed25519 e ML-DSA-87, e as duas precisam conferir. Proteção contra
cópia existe, mas atrasa, não impede: segredo que importa fica num servidor. [Versão final](versao-final.md).

**30/12/2026 — A 1.0.0 é uma decisão, não um marco.** Ela diz que o projeto está maduro, e quem diz isso é quem o criou. Até lá a versão cresce
em `0.x`, quantas vezes for preciso.

**30/12/2026 — Cabelo e raios ficam por último.** Pedem placa que o celular não tem, e nenhum outro trabalho depende deles.

**30/12/2026 — Tudo roda antes de subir, e o resultado vai assinado.** Compilar e fazer a regressão no GitHub pede máquina com placa de vídeo,
que é paga. Quem entrega roda, assina e prende o certificado ao da base; quem baixa confere em segundos. Prova de conhecimento zero faria
isso sem precisar confiar em ninguém, mas [hoje](https://arxiv.org/abs/2602.11887) compilar assim é milhares de vezes mais lento.

**30/12/2026 — O editor roda só no Linux, por enquanto.** Um sistema que funciona de verdade vale mais que três pela metade.

**30/12/2026 — Um repositório só para motor, editor e pontes.** Uma mudança costuma tocar mais de uma parte. Com um repositório, ela é um
pedido só, com um hash e uma regressão. As pontes GPL ficam em pasta própria, com a licença no topo de cada arquivo.

**30/12/2026 — O Blender fica ao lado, com a integração mais completa que a licença permite.** Dentro do nosso processo, a GPL dele valeria
para o Ateliê inteiro. Ao lado, com memória dividida, uma peça de 12 mil triângulos sai em 5 ms.

**30/12/2026 — A licença é MIT, e não proíbe usos.** Os valores do projeto estão no código de conduta. Licença que proíbe uso, mesmo o que
condenamos, deixa de ser aberta e impediria de usar quase tudo de que dependemos.

**30/12/2026 — MCP e ACP são a base dos agentes.** São abertos e já falados por agentes de fabricantes diferentes. O Ateliê tem MCP próprio.

**30/12/2026 — Commit de IA leva assinatura: programa, modelo e esforço.** Mostra quem fez o quê, deixa comparar modelos com o tempo e faz
a regra de "revisor com outro modelo" ser conferida contra os commits, não só contra o que o pedido diz.

**30/12/2026 — A terceira revisão de IA é a última.** Se ela não aprovar, uma pessoa decide. Sem limite, dois agentes podem ficar trocando
ajustes sem chegar a lugar nenhum, e ninguém fica sabendo.

**30/12/2026 — Todo ajuste volta para revisão, sempre.** Conserto também traz defeito: logo no primeiro dia, um conserto pedido na revisão
deixou o `gate` vermelho. Por isso o parecer vale para um hash, e não para o pedido.

**30/12/2026 — Quem revisa usa outro modelo.** Dois agentes com o mesmo modelo tendem a errar igual.

**30/12/2026 — Validador próprio, com hash que se repete.** Ainda não há servidor. Um recibo sem hora nem máquina deixa qualquer pessoa
refazer a conta e comparar.

**30/12/2026 — Ferramentas do repositório só com a biblioteca padrão do Python.** Quem chega roda tudo sem instalar nada, e há menos código
de fora para confiar.
