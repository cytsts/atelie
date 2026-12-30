# Requisitos da Seriema

A Seriema é uma linguagem de programação em português, projeto à parte. A intenção é que um dia ela seja a linguagem do Ateliê. **Por enquanto
nada dela entra aqui:** este documento só diz o que ela precisa ter. As demos são feitas em Lua, e cada uma acrescenta ou corrige o que está
abaixo.

## Para que ela serviria

1. **Escrever os jogos**, no lugar do Lua. É o que os requisitos cobrem.
2. **Escrever ferramentas e painéis do Ateliê.** Pede o mesmo, mais os itens marcados com 2.
3. **Escrever partes do motor.** Sem plano: o motor segue em C++.

## Requisitos

### A linguagem

| Nº | Precisa ter | Quem pede | Prova |
|---|---|---|---|
| S1 | Mudar um campo de estrutura e um item de lista | todas | mudar uma casa do tabuleiro e a posição da bola muda só elas; se não puder mudar, é erro, nunca silêncio |
| S2 | Enumeração que carrega dados, com `caso` que cobra todas as opções | damas, truco | jogada com origem e destino; `caso` a que falta uma opção é recusado ao abrir |
| S3 | Sair do laço e pular uma volta | xadrez | busca que pula casa vazia e para no primeiro achado, com uma instrução para cada coisa, sem variável de controle |
| S4 | Vários arquivos, com módulos | todas | regras num arquivo, tela em outro; o mesmo nome nos dois não se mistura |
| S5 | Função presa a um tipo, e contrato entre tipos | metroidvania, RPG | três inimigos, cada um com a sua função, atendem ao mesmo contrato; quem não a tem é recusado |
| S6 | Devolver mais de um valor | pong | uma função devolve posição e velocidade, e quem chama recebe em duas variáveis, sem criar estrutura |
| S7 | Inteiro de 64 bits com operações de bits | xadrez, damas | e, ou, ou exclusivo, inverter e deslocar dão o resultado conhecido nos 64 bits, também no do sinal; com eles, o tabuleiro do xadrez, um bit por casa, e a contagem de sequências de lances até a profundidade 5: 4.865.609 |
| S8 | Lista, dicionário, função como valor, texto com acento | todas | lista de cartas com nome acentuado; dicionário que dá o valor de cada uma; filtrar e ordenar com funções passadas como valor |
| S9 | Tipo conferido antes de rodar | todas | texto no lugar de número é recusado ao abrir, com a linha |
| S10 | Função que para e continua no quadro seguinte | RPG, metroidvania | conversa com escolha escrita de cima para baixo, sem máquina de estados |

### A ligação com o motor

| Nº | Precisa ter | Quem pede | Prova |
|---|---|---|---|
| S11 | Chamar e ser chamada por C | todas | o motor registra uma função, a Seriema chama; e o contrário |
| S12 | Rodar dentro do motor, como biblioteca | todas | abrir e fechar mil vezes no mesmo processo, sem sobrar memória |
| S13 | Segurar uma peça do motor sem ser dona dela | todas | peça apagada vira erro claro, nunca queda |
| S14 | A mesma lista de funções que o Lua usa | todas | a lista fica num arquivo só, e as duas ligações saem dele: função nova aparece nas duas sem código a mais |
| S15 | Trocar o script com o jogo aberto | todas | muda-se a regra com a partida em curso: a nova vale na jogada seguinte, e o placar continua |
| S16 | Linux desktop x86-64 e Android arm64, com páginas de 16 KB | todas | a mesma partida gravada termina igual nos dois; o pacote passa na conferência de 16 KB |

### Segurança e velocidade

| Nº | Precisa ter | Quem pede | Prova |
|---|---|---|---|
| S17 | Limite de tempo e de memória | todas | laço sem fim e lista que cresce sem parar são interrompidos, cada um no seu limite, e a cena segue |
| S18 | Erro com arquivo, linha e caminho até ali, sem derrubar o motor | todas | item fora da lista aponta arquivo, linha e quem chamou, e a cena segue |
| S19 | Sem arquivo nem rede por conta própria | todas | script que tenta abrir arquivo ou rede é recusado, um teste para cada; só passa o que o motor oferecer |
| S20 | Velocidade perto da do Lua | xadrez, pong | duas contas, a de sequências do xadrez até a profundidade 5 e dez minutos de partida de pong só com a regra, no Linux e no celular de teste, pela mediana de dez voltas: até 10 vezes o tempo do Lua para começar a ligar, até 2 vezes para ser a principal |
| S21 | Sem parada longa para limpar memória | pong, metroidvania | nenhuma pausa acima de 1 ms em dez minutos, no celular |
| S22 | Sorteio com semente e conta igual nos dois sistemas | 2048, cartas | com o sorteio da própria linguagem, a mesma semente dá o mesmo baralho, e a mesma conta com vírgula dá o mesmo resultado, no Linux e no celular |
| S23 | Conta longa fora do quadro | xadrez | a máquina pensa três segundos e a tela não perde quadro |

### Em volta dela

| Nº | Precisa ter | Quem pede | Prova |
|---|---|---|---|
| S24 | Teste escrito na própria linguagem | todas | os testes das regras, escritos em Seriema, rodam sem tela, e uma regra errada de propósito reprova |
| S25 | Realce, erro na linha e completar nome no editor (2) | ferramentas | num editor de fora, pelo protocolo aberto LSP: palavra colorida, erro sublinhado na linha certa e nome completado |
| S26 | Parar numa linha e olhar os valores (2) | ferramentas | num editor de fora, pelo protocolo aberto DAP: parar, ver os valores e seguir |
| S27 | Ler e gravar tabela e texto estruturado (2) | RPG | ler as fichas do jogo e um JSON, e gravar de volta iguais |
| S28 | Script entregue compilado, com mapa de erros à parte | todas | o pacote final não leva o texto do script, e o mapa leva um erro de volta à linha |
| S29 | Guia, referência e exemplos em português, também em forma curta para IA | todas | os exemplos rodam em teste; uma pessoa escreve o jogo da velha só com o guia e a referência, e dois modelos, só com a forma curta |
| S30 | Versão com promessa: o que rodava continua rodando | todas | as provas e as três demos da versão anterior passam na nova sem edição |
| S31 | Licença que caiba num jogo fechado | todas | o que vai dentro do jogo é MIT, Apache-2.0 ou parecida, e passa na conferência de licenças do Ateliê |

## Quando ela entra

Quando S1 a S24, S28 e S31 estiverem provados. Aí três demos, jogo da velha, pong e Empurra-caixas, são reescritas em Seriema e precisam
passar nos **mesmos** testes e nas **mesmas** partidas gravadas do Lua. Passou, ela vira opção, ao lado do Lua. Ser a principal é outra
decisão: pede todos os requisitos, com o S20 no segundo número.

Por isso as regras das demos ficam separadas da tela, e a lista de funções do motor fica num arquivo só: a troca não mexe no jogo.
