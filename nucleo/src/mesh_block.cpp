// SPDX-License-Identifier: MIT
#include "atelie/mesh_block.h"

#include <bit>
#include <cerrno>

#include <sys/stat.h>
#include <unistd.h>

namespace atelie {
static_assert(std::endian::native == std::endian::little, "o bloco guarda o byte menor primeiro, e aqui ele é lido como está");

static std::string n(uint64_t v) { return std::to_string(v); }
template <class T> static T get(const uint8_t* at) { T v; memcpy(&v, at, sizeof v); return v; }

struct Counts { uint32_t points = 0, indices = 0; };
// Confere o cabeçalho contra o tamanho do bloco inteiro, que pode ainda não ter sido lido. Daqui em diante as listas cabem no bloco.
static std::optional<Counts> head(std::span<const uint8_t> bytes, uint64_t whole, std::string& why) {
    const auto no = [&](const std::string& reason) { return why = reason, std::nullopt; };
    if (bytes.size() < block::Head) return no("o bloco tem " + n(whole) + " bytes, e só o cabeçalho tem " + n(block::Head));
    const uint8_t* at = bytes.data();
    if (memcmp(at, block::Mark, 8)) return no(std::string("o bloco não começa pela marca ") + block::Mark);
    const auto version = get<uint32_t>(at + 8), points = get<uint32_t>(at + 12), indices = get<uint32_t>(at + 16), spare = get<uint32_t>(at + 20);
    const auto told = get<uint64_t>(at + 24);
    if (version != block::Version) return no("o bloco é da versão " + n(version) + " do formato, e este Ateliê lê a " + n(block::Version));
    if (spare) return no("o campo reservado do cabeçalho tem de ser zero, e é " + n(spare));
    if (points > block::MostPoints) return no("a peça tem " + n(points) + " pontos, e o teto é " + n(block::MostPoints));
    if (indices > block::MostIndices) return no("a peça tem " + n(indices / 3) + " triângulos, e o teto é " + n(block::MostIndices / 3));
    if (!points || !indices) return no("a peça está vazia: não tem nenhum triângulo");
    if (indices % 3) return no(n(indices) + " índices não fecham triângulos: a conta tem de ser múltipla de três");
    const uint64_t needed = block::Head + uint64_t(points) * block::PerPoint + uint64_t(indices) * block::PerIndex;
    if (told != needed) return no("o cabeçalho diz que o bloco tem " + n(told) + " bytes, e as listas que ele conta pedem " + n(needed));
    if (whole != told) return no("o cabeçalho diz que o bloco tem " + n(told) + " bytes, e ele tem " + n(whole));
    return Counts{points, indices};
}

std::optional<Mesh> read_block(std::span<const uint8_t> bytes, std::string& why) {
    const auto counts = head(bytes, bytes.size(), why);
    if (!counts) return std::nullopt;
    const size_t points = counts->points, indices = counts->indices;
    const uint8_t *places = bytes.data() + block::Head, *normals = places + points * 12, *uvs = normals + points * 12, *faces = uvs + points * 8;
    Mesh mesh;
    mesh.points.resize(points);
    for (size_t i = 0; i < points; i++) {
        float v[8];                                         // o lugar, a normal e o UV de um ponto
        memcpy(v, places + i * 12, 12), memcpy(v + 3, normals + i * 12, 12), memcpy(v + 6, uvs + i * 8, 8);
        for (int k = 0; k < 8; k++)
            if (!std::isfinite(v[k])) return why = std::string(k < 3 ? "o lugar" : k < 6 ? "a normal" : "o UV") + " do ponto " + n(i) + " não é número", std::nullopt;
        Point& q = mesh.points[i];
        q.p = {v[0], v[1], v[2]}, q.uv = {v[6], v[7]};
        const double l = std::sqrt(double(v[3]) * v[3] + double(v[4]) * v[4] + double(v[5]) * v[5]);  // a normal chega com o tamanho que tiver, e sai com um
        for (int k = 0; k < 3; k++) q.n[k] = int8_t(std::lround(v[3 + k] / (l > 0 ? l : 1) * 127));
    }
    mesh.indices.resize(indices);
    memcpy(mesh.indices.data(), faces, indices * block::PerIndex);
    for (size_t i = 0; i < indices; i++)
        if (mesh.indices[i] >= points) return why = "o índice " + n(i) + " aponta para o ponto " + n(mesh.indices[i]) + ", e a peça tem " + n(points), std::nullopt;
    mesh.materials.push_back({.name = "sem material"});
    mesh.levels.push_back({.parts = {{0, 0, uint32_t(indices)}}});
    finish(mesh);                                           // junta os pontos iguais e mede: é o que falta para desenhar
    return mesh;
}

std::optional<Mesh> read_block(int fd, std::string& why) {
    struct stat found;
    if (fstat(fd, &found) || !S_ISREG(found.st_mode)) return why = "o que chegou não é um bloco de memória", std::nullopt;
    const auto whole = uint64_t(found.st_size);
    const auto fill = [&](std::vector<uint8_t>& to) {       // do começo do bloco; falso se ele acabou antes, ou não se deixa ler
        for (size_t got = 0; got < to.size();) {
            const ssize_t part = pread(fd, to.data() + got, to.size() - got, off_t(got));
            if (part > 0) got += size_t(part);
            else if (part == 0 || errno != EINTR) return false;
        }
        return true;
    };
    // Primeiro só o cabeçalho: um bloco enorme que mente é recusado antes de se pedir memória para ele.
    std::vector<uint8_t> bytes(size_t(std::min<uint64_t>(whole, block::Head)));
    if (!fill(bytes)) return why = "o bloco não se deixou ler", std::nullopt;
    if (!head(bytes, whole, why)) return std::nullopt;
    bytes.resize(size_t(whole));
    if (!fill(bytes)) return why = "o bloco encolheu enquanto era lido", std::nullopt;
    return read_block(bytes, why);
}

}  // namespace atelie
