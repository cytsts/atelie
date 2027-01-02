# Versão final do jogo

Vale para o jogo que sai do Ateliê e para as versões do próprio Ateliê. É outro certificado, mais forte que o do [dia a dia](certificado.md).

**Ainda é plano.** O certificado e as duas assinaturas chegam com a tarefa 5.28, a conferência da loja com a 5.29, e a proteção com a 5.30 e a
9.5. Até a 5.28 entrar, as versões do Ateliê saem com o certificado do dia a dia, feito com `--versao`, e isso basta para elas.

## O certificado

Cada pacote sai com um certificado **ao lado**, não dentro: um arquivo não pode trazer o próprio hash. O certificado diz:

- o SHA-512 do pacote pronto e o de cada arquivo que vai dentro dele;
- o commit de onde saiu e o hash do certificado dele;
- as versões do Ateliê e das ferramentas, e as licenças do que vai dentro.

As duas assinaturas são do certificado, e ficam ao lado também. Arquivo trocado, a mais ou a menos no pacote é recusado.

Gerar duas vezes o mesmo commit dá o mesmo pacote, antes de assinar. Quem recebe confere tudo com um comando, sem o Ateliê instalado.

**Pela Play é diferente:** a loja remonta o pacote e assina com a chave que ela guarda. Ali o certificado vale para o que foi enviado, não para o
que chega ao aparelho.

## Duas assinaturas, sempre

| Assinatura | Por quê |
|---|---|
| Ed25519 | usada e atacada há mais de dez anos |
| ML-DSA-87 | padrão do governo americano (FIPS 204) contra computador quântico, no nível mais alto; ainda nova |

**As duas precisam conferir.** Se um dia uma cair, a outra segura. Em teste nosso, com o OpenSSL 3.5, as duas juntas saem em um centésimo de
segundo e recusam arquivo mexido.

**No Android** quem manda no formato é o sistema. Em aplicativo novo, a Play já assina com [RSA 4096 e ML-DSA-65](https://support.google.com/googleplay/android-developer/answer/9842756)
para o Android 17 em diante, e com a clássica para os anteriores. Fora da Play, a assinatura clássica funciona aqui; a dupla ainda não: o
`apksigner` 37 falhou nos nossos dois testes.

O certificado do dia a dia usa o `ssh-keygen`. Ele ganha chave pós-quântica quando o OpenSSH 10.6 ou mais novo chegar às distribuições.

## A chave

- É da pessoa, nunca de um agente. Não é a mesma do dia a dia.
- Fica fora do computador, num aparelho ou pen drive cifrado, com senha de seis palavras sorteadas ou mais. Duas cópias, em lugares diferentes.
- Nunca entra no repositório, na imagem Docker, num servidor nem numa conversa com IA.
- O ensaio de chave perdida se faz **antes** da primeira publicação com ela. Na Play, a chave de envio perdida se troca; a do aplicativo, se for você
  quem guarda, não.

## De quem é a chave

Assinatura certa só diz que o pacote saiu de quem tem aquela chave. Falta saber de quem ela é, e **isso o pacote não pode dizer sobre si mesmo**.

- **Impressão digital.** As duas chaves públicas juntas dão uma só, curta o bastante para ler em voz alta. Ela é publicada em pelo menos dois
  lugares fora do pacote: no repositório e na página de quem fez.
- **O comando pede essa impressão.** Sem ela, ele responde "inteiro, de chave desconhecida", e nunca "confere". Depois da primeira vez ele
  guarda, e avisa se mudar.
- **A chave seguinte é anunciada desde o começo.** Ela nasce junto com a primeira, fica guardada em outro lugar, e a impressão dela sai no
  mesmo anúncio, assinado pelas duas. Se a de hoje vazar ou se perder, só a anunciada vale: quem roubou não consegue indicar outra.
- **Na troca,** a chave nova assina a lista dos pacotes antigos que continuam valendo e o anúncio da próxima. Pacote da chave velha fora dessa
  lista é recusado.

Dois limites: quem só tem o pacote não tem como saber de quem ele é, e quem não recebeu o aviso da troca continua aceitando a chave velha.

## Proteção contra cópia

**Não existe proteção à prova de engenharia reversa.** O jogo roda no aparelho de outra pessoa, e quem tem o aparelho tem o código. Os modelos de
IA já [desembaralham código compilado](https://arxiv.org/abs/2604.08083), e melhoram a cada ano. O que dá para fazer é custar mais caro.

| Nível | O que faz | Custo |
|---|---|---|
| nenhum | para jogo aberto | — |
| básico, o padrão | tira nomes e mensagens de depuração, compila os scripts | quase nada |
| forte, só Android | embaralha funções escolhidas com o O-MVLL e cifra os arquivos com AES-256 | mais lento e maior; mede-se cada função |

- **Segredo que importa não vai no jogo.** Placar, compra e moeda se conferem num servidor. A chave que abre os arquivos cifrados vai junto com o
  jogo, então isso atrasa, não impede.
- O mapa que traduz os erros fica guardado fora do pacote; sem ele não há como consertar defeito de jogador.
- A proteção nunca esconde os créditos nem as licenças.
- O Ateliê é aberto: a proteção é para o jogo de quem quiser, não para ele.

**O que a assinatura dá, e a proteção não:** prova de que o pacote é o original e saiu de quem tem a chave anunciada.
Isso não depende de esconder nada, e é o que continua valendo com IA e com computador quântico.
