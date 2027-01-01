// SPDX-License-Identifier: MIT
// O bloco de uma peça na memória: o certo vira malha, e o estragado ou mentiroso é recusado com o motivo, um defeito por vez, sem nunca ler fora dele.
#include <cstdio>
#include <fstream>
#include <functional>

#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

#include "blocks.h"

using namespace atelie;
using made::Bytes;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool has(const std::string& text, const std::string& part) { return text.find(part) != text.npos; }
static bool near(Vec3 a, Vec3 b) { return length(a - b) < 1e-5f; }

// Lê o bloco posto no fim de uma página de memória, com a página seguinte proibida: um byte lido além dele derruba o teste.
static std::optional<Mesh> read_fenced(const Bytes& bytes, std::string& why) {
    const size_t page = size_t(sysconf(_SC_PAGESIZE)), room = (bytes.size() + page - 1) / page * page + page;
    auto* const base = static_cast<uint8_t*>(mmap(nullptr, room, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0));
    if (base == MAP_FAILED || mprotect(base + room - page, page, PROT_NONE)) return why = "o teste não conseguiu cercar o bloco", std::nullopt;
    uint8_t* const at = base + room - page - bytes.size();
    if (!bytes.empty()) memcpy(at, bytes.data(), bytes.size());
    auto mesh = read_block(std::span<const uint8_t>(at, bytes.size()), why);
    munmap(base, room);
    return mesh;
}
// O bloco é recusado, e o motivo diz o que se espera.
static void refused(const Bytes& bytes, const std::string& reason, const std::string& what) {
    std::string why;
    const auto mesh = read_fenced(bytes, why);
    check(!mesh && has(why, reason), what + ": " + (mesh ? "foi aceito" : why));
}
// O bloco como o guia o mostra: o endereço e dezesseis bytes por linha.
static std::string dump(const Bytes& bytes) {
    std::string out;
    char text[40];
    for (size_t i = 0; i < bytes.size(); i++) {
        if (i % 16 == 0) snprintf(text, sizeof text, "%s%04zx ", i ? "\n" : "", i), out += text;
        snprintf(text, sizeof text, " %02x", bytes[i]), out += text;
    }
    return out + "\n";
}

static void good() {
    std::string why = "antes";
    const Bytes two = made::strip(2);
    const auto mesh = read_fenced(two, why);
    check(mesh.has_value(), "o bloco certo é aceito: " + why);
    if (!mesh) return;
    check(mesh->points.size() == 6 && mesh->indices.size() == 12, "dois quadrados escritos com doze pontos chegam com seis: os repetidos se juntam");
    check(mesh->levels.size() == 1 && mesh->levels[0].parts.size() == 1 && mesh->levels[0].parts[0].first == 0 && mesh->levels[0].parts[0].count == 12 && mesh->levels[0].parts[0].material == 0 && mesh->materials.size() == 1, "num trecho só, de um material, sem as versões de longe");
    check(near(mesh->middle, {1, .5f, 0}) && std::abs(mesh->radius - std::sqrt(1.25f)) < 1e-5f, "o meio e o raio são os da peça, em metros");
    bool up = true, flat = true, mapped = true;
    for (const Point& p : mesh->points) {
        flat = flat && p.n[0] == 0 && p.n[1] == 0 && p.n[2] == 127;  // a normal chegou com tamanho dois
        mapped = mapped && std::abs(p.uv.x - p.p.x) < 1e-5f && std::abs(p.uv.y - (1 - p.p.y)) < 1e-5f;
    }
    float area = 0;
    for (size_t i = 0; i < mesh->indices.size(); i += 3) {
        const Vec3 a = mesh->points[mesh->indices[i]].p, n = cross(mesh->points[mesh->indices[i + 1]].p - a, mesh->points[mesh->indices[i + 2]].p - a);
        up = up && n.z > 0, area += n.z / 2;
    }
    check(flat, "a normal de qualquer tamanho sai com tamanho um");
    check(up && std::abs(area - 2) < 1e-5f, "as faces chegam todas, viradas para o mesmo lado em que foram escritas");
    check(mapped, "cada ponto guarda o UV com que foi escrito");

    const int fd = made::shared(two);
    const auto again = read_block(fd, why);
    check(again && again->points.size() == 6 && again->indices == mesh->indices, "de um descritor de memória dividida sai a mesma malha: " + why);
    check(lseek(fd, 40, SEEK_SET) == 40 && read_block(fd, why).has_value(), "de onde quer que o descritor esteja parado");
    check(fcntl(fd, F_GETFD) != -1, "e quem lê não fecha o descritor");
    close(fd);
    const Bytes one = made::block({0, 0, 0, 1, 0, 0, 0, 1, 0}, {0, 0, 1, 0, 0, 1, 0, 0, 1}, {0, 1, 1, 1, 0, 0}, {0, 1, 2});
    check(one.size() == 140 && read_fenced(one, why).has_value(), "a menor peça é um triângulo, em 140 bytes");
}

static void bad() {
    const Bytes right = made::strip(1);                     // 6 pontos, 6 índices, 248 bytes
    const auto with = [&](const std::function<void(Bytes&)>& spoil) { Bytes b = right; spoil(b); return b; };
    const auto at = [&](size_t where, uint32_t value) { return with([&](Bytes& b) { made::put(b, where, value); }); };
    const float nan = std::nanf(""), inf = INFINITY;
    const size_t places = block::Head, normals = places + 6 * 12, uvs = normals + 6 * 12, faces = uvs + 6 * 8;

    refused({}, "só o cabeçalho tem 32", "o bloco sem nada");
    refused(with([](Bytes& b) { b.resize(31); }), "o bloco tem 31 bytes, e só o cabeçalho tem 32", "o que acaba antes do fim do cabeçalho");
    refused(with([](Bytes& b) { b[0] = 'a'; }), "não começa pela marca ATELPECA", "a marca com uma letra trocada");
    refused(with([](Bytes& b) { b[7] = 0; }), "marca", "a marca cortada");
    refused(at(made::Version, 2), "é da versão 2 do formato, e este Ateliê lê a 1", "a versão de um formato mais novo");
    refused(at(made::Version, 0), "versão 0", "a versão zero");
    refused(at(made::Version, 1u << 24), "versão", "a versão escrita com o byte maior primeiro");
    refused(at(made::Spare, 1), "reservado", "o campo reservado que não é zero");
    refused(at(made::Points, block::MostPoints + 1), "a peça tem 8388609 pontos, e o teto é 8388608", "um ponto acima do teto");
    refused(at(made::Points, ~0u), "teto", "a maior conta de pontos que cabe no campo");
    refused(at(made::Indices, block::MostIndices + 3), "a peça tem 8388609 triângulos, e o teto é 8388608", "um triângulo acima do teto");
    refused(at(made::Indices, ~0u), "teto", "a maior conta de índices que cabe no campo");
    refused(at(made::Indices, 0), "a peça está vazia", "a peça sem nenhum índice");
    refused(at(made::Points, 0), "a peça está vazia", "a peça sem nenhum ponto");
    refused(made::block({}, {}, {}, {}), "a peça está vazia: não tem nenhum triângulo", "a peça vazia, com o cabeçalho certo");
    refused(at(made::Indices, 5), "5 índices não fecham triângulos", "a conta de índices que não é múltipla de três");
    refused(with([](Bytes& b) { made::put<uint64_t>(b, made::Total, 252); }), "o cabeçalho diz que o bloco tem 252 bytes, e as listas que ele conta pedem 248", "o tamanho que não bate com as contagens");
    refused(at(made::Points, 7), "e as listas que ele conta pedem 280", "um ponto a mais na conta, sem mudar o tamanho");
    refused(at(made::Indices, 9), "e as listas que ele conta pedem 260", "um triângulo a mais na conta, sem mudar o tamanho");
    refused(with([](Bytes& b) { made::put<uint64_t>(b, made::Total, ~uint64_t(0)); }), "as listas que ele conta pedem 248", "o maior tamanho que cabe no campo");
    // O cabeçalho mente de um jeito que fecha a conta: só o tamanho do bloco de verdade o desmente. Sem essa conferência, leria além dele.
    refused(with([](Bytes& b) { made::put<uint32_t>(b, made::Indices, 9), made::put<uint64_t>(b, made::Total, 260); }), "o cabeçalho diz que o bloco tem 260 bytes, e ele tem 248", "o cabeçalho que promete mais índices do que o bloco traz");
    refused(with([](Bytes& b) { made::put<uint32_t>(b, made::Points, 4096), made::put<uint64_t>(b, made::Total, 32 + 4096 * 32 + 24); }), "e ele tem 248", "o cabeçalho que promete mais pontos do que o bloco traz");
    refused(with([](Bytes& b) { b.resize(b.size() - 1); }), "o cabeçalho diz que o bloco tem 248 bytes, e ele tem 247", "o bloco com um byte a menos");
    refused(with([](Bytes& b) { b.resize(block::Head); }), "e ele tem 32", "o bloco só com o cabeçalho");
    refused(with([](Bytes& b) { b.resize(b.size() + 4); }), "e ele tem 252", "o bloco com sobra no fim");
    refused(with([&](Bytes& b) { made::put(b, places + 2 * 12 + 4, nan); }), "o lugar do ponto 2 não é número", "um lugar que não é número");
    refused(with([&](Bytes& b) { made::put(b, places + 5 * 12 + 8, -inf); }), "o lugar do ponto 5 não é número", "um lugar infinito, no último ponto");
    refused(with([&](Bytes& b) { made::put(b, normals + 0, inf); }), "a normal do ponto 0 não é número", "uma normal infinita");
    refused(with([&](Bytes& b) { made::put(b, normals + 3 * 12 + 8, nan); }), "a normal do ponto 3 não é número", "uma normal que não é número");
    refused(with([&](Bytes& b) { made::put(b, uvs + 4 * 8 + 4, nan); }), "o UV do ponto 4 não é número", "um UV que não é número");
    refused(at(faces + 4 * 4, 6), "o índice 4 aponta para o ponto 6, e a peça tem 6", "um índice logo depois do último ponto");
    refused(at(faces, ~0u), "o índice 0 aponta para o ponto 4294967295", "o maior índice que cabe no campo");

    std::string why;
    check(read_fenced(with([&](Bytes& b) { made::put(b, normals, 0.f), made::put(b, normals + 4, 0.f), made::put(b, normals + 8, 0.f); }), why).has_value(), "a normal zero é número: a qualidade da peça é outra conferência");
    check(read_fenced(with([&](Bytes& b) { made::put(b, faces, 1u), made::put(b, faces + 4, 1u); }), why).has_value(), "o triângulo sem área também");

    // Cortado em qualquer ponto, é recusado. E com um byte qualquer trocado, é aceito ou recusado, sem ler fora: a cerca derrubaria o teste.
    size_t cut = 0, changed = 0, taken = 0;
    for (size_t size = 0; size < right.size(); size++) cut += !read_fenced(Bytes(right.begin(), right.begin() + long(size)), why);
    check(cut == right.size(), "cortado em qualquer tamanho, o bloco é recusado");
    uint32_t dice = 12345;
    const auto roll = [&] { return dice = dice * 1664525u + 1013904223u, dice >> 8; };
    for (int i = 0; i < 4000; i++) {
        Bytes b = right;
        const size_t where = i < 2000 ? roll() % block::Head : roll() % b.size();
        b[where] = uint8_t(roll());
        changed += b != right, taken += read_fenced(b, why).has_value();
    }
    check(changed > 3000 && taken > 100 && taken < changed, "quatro mil blocos com um byte trocado: " + std::to_string(taken) + " ainda são peça, e os outros são recusados");
}

static void descriptors() {
    std::string why;
    const Bytes right = made::strip(1);
    int fd = made::shared(right);
    check(ftruncate(fd, 244) == 0 && !read_block(fd, why) && has(why, "o cabeçalho diz que o bloco tem 248 bytes, e ele tem 244"), "a memória encolhida depois de escrita é recusada: " + why);
    check(ftruncate(fd, 0) == 0 && !read_block(fd, why) && has(why, "só o cabeçalho tem 32"), "e a memória vazia: " + why);
    close(fd);
    fd = made::shared(right);
    check(ftruncate(fd, off_t(block::Most) + 4096) == 0 && !read_block(fd, why) && has(why, "e ele tem " + std::to_string(block::Most + 4096)), "a memória maior que o teto é recusada pelo cabeçalho, sem ser lida: " + why);
    close(fd);
    int ends[2];
    check(pipe(ends) == 0 && !read_block(ends[0], why) && why == "o que chegou não é um bloco de memória", "um cano não é bloco: " + why);
    close(ends[0]), close(ends[1]);
    fd = open("/dev/null", O_RDONLY);
    check(!read_block(fd, why) && why == "o que chegou não é um bloco de memória", "nem /dev/null");
    close(fd);
    check(!read_block(-1, why) && why == "o que chegou não é um bloco de memória", "nem um descritor que não existe");
    fd = memfd_create("atelie-peca", MFD_CLOEXEC);          // só de escrita: o tamanho se vê, e o conteúdo não se lê
    const int blind = fd < 0 || write(fd, right.data(), right.size()) != ssize_t(right.size()) ? -1 : open(("/proc/self/fd/" + std::to_string(fd)).c_str(), O_WRONLY);
    check(blind >= 0 && !read_block(blind, why) && why == "o bloco não se deixou ler", "o bloco que não se deixa ler é recusado: " + why);
    close(blind), close(fd);
}

// O guia mostra o bloco de um triângulo, e os tetos: têm de ser os do código.
static void guide(const std::string& path) {
    std::ifstream file(path);
    const std::string told{std::istreambuf_iterator<char>(file), {}};
    const Bytes one = made::block({0, 0, 0, 1, 0, 0, 0, 1, 0}, {0, 0, 1, 0, 0, 1, 0, 0, 1}, {0, 1, 1, 1, 0, 0}, {0, 1, 2});
    check(has(told, "```\n" + dump(one) + "```"), "o bloco de exemplo do guia é o que o código lê:\n" + dump(one));
    const auto dotted = [](uint64_t v) { std::string s = std::to_string(v); for (long i = long(s.size()) - 3; i > 0; i -= 3) s.insert(size_t(i), "."); return s; };
    check(has(told, dotted(block::MostPoints) + " pontos") && has(told, dotted(block::MostIndices / 3) + " triângulos") && has(told, std::to_string(block::Most >> 20) + " MiB"), "os tetos do guia são os do código");
    check(has(told, std::string("`") + block::Mark + "`"), "e a marca");
}

int main(int argc, char** argv) {
    good(), bad(), descriptors();
    if (argc > 1) guide(argv[1]);
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
