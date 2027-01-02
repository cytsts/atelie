// SPDX-License-Identifier: MIT
// Blocos de peça feitos à mão, para os testes: um certo, e onde fica cada campo, para estragar um de cada vez.
#pragma once
#include <cstdint>
#include <cstring>
#include <vector>

#include <sys/mman.h>
#include <unistd.h>

#include "atelie/mesh_block.h"

namespace made {
using Bytes = std::vector<uint8_t>;
template <class T> inline void put(Bytes& to, size_t at, T value) { memcpy(to.data() + at, &value, sizeof value); }
enum : size_t { Version = 8, Points = 12, Indices = 16, Spare = 20, Total = 24 };  // onde começa cada campo do cabeçalho, depois da marca

// Um bloco certo com estas listas: três números por lugar e por normal, dois por UV, e os índices.
inline Bytes block(const std::vector<float>& places, const std::vector<float>& normals, const std::vector<float>& uvs, const std::vector<uint32_t>& faces) {
    const size_t points = places.size() / 3;
    Bytes out(atelie::block::Head + points * atelie::block::PerPoint + faces.size() * atelie::block::PerIndex);
    memcpy(out.data(), atelie::block::Mark, 8);
    put<uint32_t>(out, Version, atelie::block::Version), put<uint32_t>(out, Points, uint32_t(points)), put<uint32_t>(out, Indices, uint32_t(faces.size())), put<uint64_t>(out, Total, out.size());
    uint8_t* at = out.data() + atelie::block::Head;
    for (const auto* list : {&places, &normals, &uvs})
        if (!list->empty()) memcpy(at, list->data(), list->size() * 4), at += list->size() * 4;
    if (!faces.empty()) memcpy(at, faces.data(), faces.size() * 4);
    return out;
}

// Quadrados de um metro em fila no chão, a partir de x = 0, cada um com dois triângulos e seis pontos, como quem escreve sem juntar os cantos:
// na leitura, os repetidos viram um só. A normal aponta para cima, com tamanho dois, e o UV acompanha o lugar, com a origem em cima.
inline Bytes strip(int squares) {
    std::vector<float> places, normals, uvs;
    std::vector<uint32_t> faces;
    for (int s = 0; s < squares; s++)
        for (const auto& [x, y] : {std::pair{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}}) {
            faces.push_back(uint32_t(places.size() / 3));
            places.insert(places.end(), {float(s + x), float(y), 0}), normals.insert(normals.end(), {0, 0, 2}), uvs.insert(uvs.end(), {float(s + x), float(1 - y)});
        }
    return block(places, normals, uvs, faces);
}

// O bloco numa memória dividida sem nome, como o programa ao lado o entrega. Quem chama fecha o descritor.
inline int shared(const Bytes& bytes) {
    const int fd = memfd_create("atelie-peca", MFD_CLOEXEC);
    if (fd >= 0 && !bytes.empty() && write(fd, bytes.data(), bytes.size()) != ssize_t(bytes.size())) return close(fd), -1;
    return fd;
}
}  // namespace made
