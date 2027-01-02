// SPDX-License-Identifier: MIT
// A malha de uma peça que chega num bloco de memória dividida, sem arquivo: confere o bloco inteiro e a entrega pronta para desenhar. O formato está em docs/peca-na-memoria.md.
#pragma once
#include <optional>
#include <span>
#include <string>

#include "atelie/mesh.h"

namespace atelie {

// O bloco: um cabeçalho de 32 bytes e quatro listas, de lugares, normais, UV e índices, com o byte menor primeiro. Qualquer programa pode
// escrever um: cada campo está no guia.
namespace block {
constexpr char Mark[] = "ATELPECA";                         // os oito primeiros bytes
constexpr uint32_t Version = 1;                             // muda quando o bloco muda de formato
constexpr size_t Head = 32, PerPoint = 32, PerIndex = 4;    // bytes do cabeçalho, de um ponto nas três listas dele e de um índice
constexpr uint32_t MostPoints = 1u << 23, MostIndices = 3u << 23;  // o teto de uma peça: 8.388.608 pontos e outros tantos triângulos
constexpr size_t Most = Head + size_t(MostPoints) * PerPoint + size_t(MostIndices) * PerIndex;  // e o do bloco: 352 MiB
}  // namespace block

// A malha de um bloco, em metros e com z para cima, num material só e sem as versões de longe. Confere tudo antes de ler: a marca, a versão,
// as contagens contra o teto, o tamanho que o cabeçalho diz contra o das listas e o do bloco, cada número e cada índice. Nada, e o motivo em
// `why`, se o bloco tem defeito; nunca lê fora dele.
std::optional<Mesh> read_block(std::span<const uint8_t> bytes, std::string& why);

// O mesmo, de um descritor de memória dividida, como o de memfd_create ou shm_open. Copia o bloco antes de conferir: quem o escreveu pode
// mudá-lo ou encolhê-lo depois, e nada acontece aqui. Não fecha o descritor.
std::optional<Mesh> read_block(int fd, std::string& why);

}  // namespace atelie
