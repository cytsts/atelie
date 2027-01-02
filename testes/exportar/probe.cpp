// SPDX-License-Identifier: MIT
// O programa que o teste de exportar põe num pacote: lê um arquivo da pasta do jogo e chama a biblioteca dele.
#include <cstdio>
#include <fstream>
#include <string>

extern "C" const char* atelie_probe_says();

int main(int argc, char** argv) {
    std::string line;
    if (argc < 2 || !std::getline(std::ifstream(std::string(argv[1]) + "/fala.txt"), line)) return fprintf(stderr, "não achei a pasta do jogo\n"), 1;
    printf("%s; %s\n", line.c_str(), atelie_probe_says());
    for (int i = 2; i < argc; i++) printf("pedido: %s\n", argv[i]);
}
