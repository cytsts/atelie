# SPDX-License-Identifier: MIT
# Tudo o que é preciso para compilar, testar e validar o Ateliê, igual em qualquer máquina.
#
#   docker compose build
#   docker compose run --rm atelie ferramentas/gate
#
# A base é presa pelo resumo, não só pelo nome: "ubuntu:26.04" muda com o tempo, e o validador precisa ser sempre o mesmo.
FROM ubuntu:26.04@sha256:a8417def3fc37c2d8cf513fe69ef871d415a45a27847779fae461c5047710edd

# mesa-vulkan-drivers traz uma placa de vídeo imitada pelo processador (lavapipe): é nela que os testes de janela e de foto rodam aqui.
# O openssh-client confere a assinatura dos certificados. A chave de quem assina nunca entra aqui.
# As bibliotecas são só as de rodar: o motor não usa os pacotes de desenvolvimento do X11 e do GTK.
RUN apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      ca-certificates git openssh-client python3 \
      cmake ninja-build g++ ccache \
      libx11-6 libxrandr2 libgtk-3-0t64 libglib2.0-0t64 libudev1 libvulkan1 libdbus-1-3 \
      mesa-vulkan-drivers xvfb xauth \
 && rm -rf /var/lib/apt/lists/*

# O que só os testes usam: apertar teclas e mexer o mouse na tela virtual.
RUN apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends libxtst6 \
 && rm -rf /var/lib/apt/lists/*

# A pasta do projeto vem de fora, com outro dono. O git recusa isso por padrão; aqui só existe ela.
RUN git config --system --add safe.directory /projeto

# 1000 é o número do primeiro usuário na maioria dos Linux: assim os arquivos criados aqui ficam com o dono certo lá fora.
RUN userdel --remove ubuntu 2>/dev/null; useradd --create-home --uid 1000 --user-group --shell /bin/bash atelie \
 && mkdir -p /cache && chown atelie:atelie /cache
ENV LANG=C.UTF-8 PYTHONDONTWRITEBYTECODE=1 CCACHE_DIR=/cache CMAKE_GENERATOR=Ninja \
    CMAKE_C_COMPILER_LAUNCHER=ccache CMAKE_CXX_COMPILER_LAUNCHER=ccache
USER atelie
WORKDIR /projeto
CMD ["bash"]
