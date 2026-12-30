# Certificado

> **Pausado desde 30/12/2026**, até o Ateliê ter algo para mostrar. Nenhum pedido precisa de certificado: basta `validar.py rodar`, e o hash
> dele vai no pedido, como sempre. O que já foi assinado continua valendo. Quem decide a pausa é a `develop`, não o pedido. Para religar,
> um pedido certificado troca `certificado` para `"obrigatorio"` em [etapas.toml](../validador/etapas.toml), e a corrente recomeça dele.

Compilar e fazer a regressão é pesado demais para rodar a cada pedido no GitHub. Aqui isso roda **antes de subir**, na máquina de quem
entrega, e o resultado vai assinado junto com o código. Quem baixa confere em segundos, sem repetir nada.

## Para quem baixa

```
python3 ferramentas/validar.py confiar            # o commit em que você está
python3 ferramentas/validar.py confiar develop    # a ponta de um ramo
```

A resposta diz quem assinou, o que passou, **o que não é coberto** e quantos certificados há na corrente até o começo do projeto. Quem não
quer confiar em ninguém acrescenta `--refazer`: roda tudo de novo e compara o hash. Para isso é preciso estar naquele commit, com a pasta
limpa, porque quem julga é o validador de lá: `git switch --detach <commit>`.

## Para quem entrega

1. Uma vez só, crie a sua chave, **com senha**, e diga ao git onde ela está:

   ```
   ssh-keygen -t ed25519 -f ~/.ssh/atelie
   git config user.signingkey ~/.ssh/atelie
   ```

2. Alguém que já está em [validador/assinantes](../validador/assinantes) inclui a sua chave pública, por um pedido. Até lá, essa pessoa
   refaz a validação e assina por você.
3. Traga a `develop` mais nova para o seu ramo e certifique:

   ```
   git fetch origin
   git merge origin/develop
   python3 ferramentas/validar.py certificar
   ```

O certificado fica num commit vazio, no fim do ramo. Ele não muda arquivo nenhum. Trabalhou mais? Certifique de novo.

A parte pesada pode rodar na imagem, que nunca vê a chave: `docker compose run --rm validar` grava o recibo, e
`python3 ferramentas/validar.py certificar out/recibos/<commit>.json` só assina.

## Como um se prende ao outro

Cada certificado traz o commit da `develop` usado como base **e o hash do certificado dela**. Mexer em qualquer um quebra todos os que vêm
depois.

- **O ramo precisa trazer a base.** Assim, o que foi testado é igual ao que fica depois da junção. Se a `develop` andou, traga e certifique
  de novo.
- **Vários pedidos de uma vez.** Para a regressão não rodar a cada junção, a manutenção junta num ramo os pedidos feitos sobre a mesma base
  e certifica a soma. Pedido sem certificado, ou feito sobre outra base, é recusado. Se a soma quebra, o culpado sai e volta com a base nova.
- **A soma vira a base seguinte.** Commit direto na `develop`, sem certificado, trava todo o trabalho seguinte até alguém certificar.

A junção guarda os commits, sempre com commit de junção (`--no-ff`). Juntar com "squash" ou "rebase" joga o certificado fora.

## O que ele garante, e o que não

- Garante **quem** responde pelo resultado, e que nada mudou depois da assinatura.
- Não prova que a máquina rodou mesmo as etapas: quem tem a chave pode mentir. Por isso a lista é curta, a mudança nela pede leitura da
  manutenção, e qualquer um pode refazer.
- "Passou" quer dizer que tudo o que testamos passou, não que não há defeito. O que não é testado está escrito no próprio certificado.
- Vale a lista de assinantes que está na `develop` na hora de assinar, em pedido, versão ou conserto urgente. Ninguém se inclui pela própria
  mudança. A primeira lista é a única que se apresenta a si mesma.
- Trocar a lista vale na hora. O certificado que já entrou na `develop` ou na `main` continua valendo; o que ainda não entrou precisa ser feito
  de novo, por alguém da lista nova. Quem saiu não assina mais nada, nem de novo um trabalho que já entrou.
- Um certificado que ficou velho no meio de um ramo entra na história junto com ele, e passa a valer como os da época. Quem responde pelo ramo
  é o último, feito com a lista de agora: é esse que `confiar --pedido` cobra.
- `confiar` acredita na `develop` do repositório que você clonou. Quem consegue escrever nela à força muda até o próprio comando; por isso
  o ramo é protegido.
- Chave sem senha é de quem alcançar o arquivo, inclusive um agente na mesma máquina.
