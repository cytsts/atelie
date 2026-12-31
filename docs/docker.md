# Compilar com Docker

Uma imagem traz compilador, bibliotecas e as ferramentas certas. Você instala só o Docker e escreve no editor que quiser.

```
docker compose build                                   # uma vez, e quando docker/Dockerfile mudar
docker compose run --rm atelie ferramentas/gate        # confere a pasta como está
docker compose run --rm atelie                         # terminal dentro da imagem
docker compose run --rm validar                        # valida o commit, isolado, e grava o recibo
python3 ferramentas/validar.py certificar <recibo>     # assina o recibo, fora da imagem
```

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
| Linux com Docker Desktop | testado: imagem, `gate`, validação isolada com o mesmo hash de fora. Isso foi antes de o validador compilar o motor: com ele junto, ainda não foi repetido (tarefas 1.9 e 1.10) |
| Foto sem placa de vídeo | **não funciona ainda**: o The Forge recusa placa imitada pelo processador e quebra. Conserto na tarefa 1.10 |
| Docker Engine e Podman | não testado |
| Placa de vídeo de verdade dentro do Docker Engine | não testado. O Docker Desktop no Linux não repassa a placa |

Testou em algum? Conte numa tarefa, ou mude esta tabela.

## O que o Docker não resolve

- **Abrir a janela do editor.** A imagem compila e testa o que não precisa de placa de vídeo. Para usar o editor é preciso Linux com Vulkan.
- **Windows e Mac.** O motor ainda não tem a parte deles. Quando tiver, dá para gerar o programa de Windows daqui mesmo, com compilador livre;
  o de Mac se faz num Mac, porque o kit da Apple tem termos próprios.

## Validação isolada

O serviço `validar` roda sem rede, sem privilégio, com teto de memória e de processos, e com o projeto só para leitura. Isso reduz o
estrago que uma mudança mal-intencionada pode fazer, mas não é garantia: leia antes de rodar o que veio de alguém que você não conhece.
