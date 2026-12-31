# Compilar com Docker

Uma imagem traz compilador, bibliotecas e as ferramentas certas. Você instala só o Docker e escreve no editor que quiser.

```
docker compose build                                   # uma vez, e quando docker/Dockerfile mudar
docker compose run --rm atelie ferramentas/gate        # confere a pasta como está
docker compose run --rm atelie                         # terminal dentro da imagem
python3 ferramentas/isolado.py                         # valida o commit isolado de tudo, e grava o recibo
```

Com `docker compose`, a imagem usa no máximo **5 GB de memória e 2 threads**, para não travar o resto da máquina. Tem mais threads? Um quarto delas é
um bom número: `ATELIE_PROCESSADORES=4` na frente do comando. A memória é `ATELIE_MEMORIA=8g`. A validação isolada faz essa conta sozinha. O Docker Desktop tem ainda os tetos dele, em **Settings → Resources**: vale o menor.

## O que instalar

**Por enquanto, só Linux.** Use o Docker Engine (Apache 2.0) ou o Docker Desktop. Windows e Mac ficam para depois: a imagem talvez abra
neles, mas ninguém testa nem conserta.

O [Docker Desktop](https://docs.docker.com/subscription/desktop-license/) não é livre, mas é gratuito para uso pessoal, estudo, projeto
aberto não comercial e empresa com menos de 250 pessoas e menos de 10 milhões de dólares por ano. O projeto não depende dele.

Se aparecer `no such file or directory` ao rodar `ferramentas/gate`, o Docker Desktop não enxerga a sua pasta: no Linux ele só vê o que está
em `/home`. Acrescente a pasta em **Settings → Resources → File sharing**.

## O que já foi testado

| Onde | Situação |
|---|---|
| Linux com Docker Desktop | testado, com o motor junto: imagem, `gate` em 3min40, e validação isolada com o mesmo hash de fora, em 3 minutos |
| Foto e janela sem placa de vídeo | testado: `docker compose run --rm atelie ./build-docker/ola/ola --sem-janela foto.png`, depois do `gate`, grava a foto na sua pasta |
| Docker Engine e Podman | não testado |
| Placa de vídeo de verdade dentro do Docker Engine | não testado. O Docker Desktop no Linux não repassa a placa |

Testou em algum? Conte numa tarefa, ou mude esta tabela.

## O que o Docker não resolve

- **Abrir a janela do editor.** A imagem compila e testa, com uma placa imitada pelo processador. Para usar o editor é preciso Linux com Vulkan.
- **Windows e Mac.** O motor ainda não tem a parte deles. Quando tiver, dá para gerar o programa de Windows daqui mesmo, com compilador livre;
  o de Mac se faz num Mac, porque o kit da Apple tem termos próprios.

## Mudança de quem você não conhece

Validar roda o código da mudança. Se ela veio de um estranho, rode-a no isolamento, sem abrir a pasta dela:

```
git switch develop                                     # as regras do isolamento são as da sua cópia, não as da mudança
git fetch origin pull/<número>/head
python3 ferramentas/isolado.py FETCH_HEAD
```

Nenhuma pasta sua é montada na imagem. O commit entra por um cano, com o histórico dele e mais nada, e o recibo sai por outro. O hash é o mesmo
da validação direta. Lá dentro:

| O que a mudança tenta | O que acontece |
|---|---|
| usar a rede | não há rede |
| ler senha, chave ou arquivo seu | não estão lá: nem as variáveis do seu terminal, nem o endereço do seu repositório |
| gravar fora | só a pasta temporária e a memória dividida (`/dev/shm` e `/dev/mqueue`) aceitam escrita, e somem no fim |
| gastar memória demais | para em 5 GB, contando também o que grava. Muda-se com `ATELIE_MEMORIA=8g` |
| tomar o processador | usa um quarto das suas threads, e dá a vez aos seus programas. Muda-se com `ATELIE_PROCESSADORES=8` |
| abrir programas sem parar, ou não acabar nunca | para em 512 processos, e em 30 minutos. O relógio fica aqui fora, onde ela não o alcança |
| devolver um recibo inventado | aqui fora se confere se ele fala do commit pedido, com todas as etapas e nenhum campo a mais |
| apagar a sua tela, ou mexer no que você copiou | o que ela escreve chega sem os códigos de terminal |
| afrouxar o validador, também com arquivo novo em `ferramentas/` | passa, com um aviso para você ler antes de acreditar |

Para rede, senha, gravação, memória e recibo inventado há um teste que faz o ataque de verdade: `python3 ferramentas/testes.py isolado`, com o
Docker ligado. Onde não há Docker, os que precisam dele são pulados, com aviso.

**Isolar não é garantia.** Uma falha do próprio Docker ainda abriria a porta, e o hash não diz que o código é bom. Leia a mudança também.
