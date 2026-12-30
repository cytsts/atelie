# Compilar com Docker

Uma imagem traz compilador, bibliotecas e as ferramentas certas. Você instala só o Docker e escreve no editor que quiser.

```
docker compose build                                   # uma vez, e quando docker/Dockerfile mudar
docker compose run --rm atelie ferramentas/gate        # confere a pasta como está
docker compose run --rm atelie                         # terminal dentro da imagem
docker compose run --rm validar                        # valida o commit, isolado, e grava o recibo
```

## O que instalar

| Sistema | Opções livres | Também serve |
|---|---|---|
| Linux | Docker Engine (Apache 2.0) | Docker Desktop |
| Windows | Rancher Desktop ou Podman Desktop (Apache 2.0) | Docker Desktop |
| Mac | Colima (MIT), Rancher Desktop ou Podman Desktop (Apache 2.0) | Docker Desktop |

O [Docker Desktop](https://docs.docker.com/subscription/desktop-license/) não é livre, mas é gratuito para uso pessoal, estudo, projeto
aberto não comercial e empresa com menos de 250 pessoas e menos de 10 milhões de dólares por ano. O projeto não depende dele.

No Windows, deixe a pasta do projeto dentro do WSL: fica bem mais rápido.

Se aparecer `no such file or directory` ao rodar `ferramentas/gate`, o Docker Desktop não enxerga a sua pasta: no Linux ele só vê o que está
em `/home`. Acrescente a pasta em **Settings → Resources → File sharing**.

## O que já foi testado

| Onde | Situação |
|---|---|
| Linux com Docker Desktop | testado: imagem, `gate`, validação isolada com o mesmo hash de fora. O motor também compilou, com as sombras, em um minuto; ele ainda não está neste repositório (tarefa 1.3) |
| Foto sem placa de vídeo | **não funciona ainda**: o The Forge recusa placa imitada pelo processador e quebra. Conserto na tarefa 1.10 |
| Docker Engine, Podman, Rancher e Colima | não testado |
| Windows e Mac | não testado |
| Mac com processador Apple | não testado; a imagem é de Intel e AMD, e o Docker imita esse processador, o que é lento |

Testou em algum? Conte numa tarefa, ou mude esta tabela.

## O que o Docker não resolve

- **Abrir a janela do editor.** A imagem compila e testa o que não precisa de placa de vídeo. Para usar o editor é preciso Linux com Vulkan. Windows e Mac dependem de levar o motor até lá, o que ainda não está no roteiro.
- **Gerar programa para Windows.** Dá para fazer dentro do Docker com compilador livre, como o
  [llvm-mingw](https://github.com/mstorsjo/llvm-mingw), quando o motor tiver a parte do Windows.
- **Gerar programa para Mac.** O kit da Apple é dela e tem termos próprios. Não vai dentro da nossa imagem; esse pacote se faz num Mac.

## Validação isolada

O serviço `validar` roda sem rede, sem privilégio, com teto de memória e de processos, e com o projeto só para leitura. Isso reduz o
estrago que uma mudança mal-intencionada pode fazer, mas não é garantia: leia antes de rodar o que veio de alguém que você não conhece.
