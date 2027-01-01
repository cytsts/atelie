// SPDX-License-Identifier: MIT
// Arquivos que mentem sobre o próprio tamanho: o som recusa, ou toca só o que há, e nunca reserva nem escreve além. São todos montados aqui, e pequenos.
#include "atelie/sound.h"

#include <bit>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>

using namespace atelie;
namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); fflush(stdout); }
static bool has(const std::string& text, const std::string& part) { return text.find(part) != text.npos; }
static fs::path folder;

static std::string save(const std::string& name, const Bytes& b) {
    std::ofstream(folder / name, std::ios::binary).write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size()));
    return (folder / name).string();
}
static Bytes read(const fs::path& path) { std::ifstream in(path, std::ios::binary); return {std::istreambuf_iterator<char>(in), {}}; }
static double peak(const std::vector<float>& s, double from, double to) {
    double most = 0;
    for (size_t i = size_t(from * Sound::Rate) * 2; i < std::min(s.size(), size_t(to * Sound::Rate) * 2); i++) most = std::max(most, std::fabs(double(s[i])));
    return most;
}
static void refused(const std::string& what, const std::string& path, const std::string& why = "não é um WAV") {
    for (const Bus bus : {Bus::Effect, Bus::Music}) {
        Sound sound(Output::Memory);
        check(!sound.play(path, {.bus = bus}) && has(sound.error(), why), what + (bus == Bus::Music ? ", do disco: " : ", na memória: ") + sound.error());
    }
}

struct Bits {
    Bytes out;
    int used = 0;
    void put(uint32_t v, int n) { for (int i = 0; i < n; i++, used++) { if (used % 8 == 0) out.push_back(0); out.back() |= uint8_t((v >> i & 1) << (used % 8)); } }
};
static void text(Bytes& b, const char* s) { while (*s) b.push_back(uint8_t(*s++)); }
static void number(Bytes& b, uint32_t v) { for (int i = 0; i < 4; i++) b.push_back(uint8_t(v >> (8 * i))); }

// Um pacote em quantas páginas precisar. O stb_vorbis não confere a soma das páginas do cabeçalho.
static void packet(Bytes& out, const Bytes& p, bool first = false) {
    std::vector<uint8_t> sizes(p.size() / 255, 255);
    sizes.push_back(uint8_t(p.size() % 255));
    size_t at = 0;
    for (size_t s = 0; s < sizes.size(); s += 255) {
        const size_t n = std::min<size_t>(255, sizes.size() - s);
        text(out, "OggS"), out.push_back(0), out.push_back(uint8_t((s ? 1 : 0) | (first ? 2 : 0)));
        out.insert(out.end(), 20, 0), out.push_back(uint8_t(n));
        size_t size = 0;
        for (size_t i = s; i < s + n; i++) out.push_back(sizes[i]), size += sizes[i];
        out.insert(out.end(), p.begin() + std::ptrdiff_t(at), p.begin() + std::ptrdiff_t(at + size)), at += size;
    }
}
struct Comments { uint32_t maker = 0, count = 0, first = 0; size_t zeros = 0; };  // os tamanhos que ele diz ter, e quantos bytes vêm de verdade
struct Setup { uint32_t entries = 4, dimensions = 2, kind = 1, part = 2, submaps = 1; bool ordered = false, empty = false; };
static Bytes ogg(const Comments& c, const Setup& s = {}) {
    Bytes out, one, two;
    one.push_back(1), text(one, "vorbis"), number(one, 0), one.push_back(1), number(one, 44100), number(one, 0), number(one, 0), number(one, 0), one.push_back(0xB8), one.push_back(1);
    packet(out, one, true);
    two.push_back(3), text(two, "vorbis"), number(two, c.maker), number(two, c.count);
    if (c.first) number(two, c.first);
    two.insert(two.end(), c.zeros, 0), two.push_back(1);
    packet(out, two);
    Bits b;
    for (const char x : std::string("\5vorbis")) b.put(uint8_t(x), 8);
    b.put(0, 8), b.put(0x564342, 24), b.put(s.dimensions, 16), b.put(s.entries, 24), b.put(s.ordered, 1);
    if (s.ordered) b.put(uint32_t(std::bit_width(s.entries)) - 2, 5), b.put(s.entries, int(std::bit_width(s.entries)));
    else { b.put(s.empty, 1); for (uint32_t i = 0; i < s.entries; i++) if (s.empty) b.put(0, 1); else b.put(1, 5); }
    b.put(s.kind, 4), b.put(0, 32), b.put(0, 32), b.put(0, 4), b.put(0, 1);
    uint32_t values = 1;
    while (std::pow(values + 1., s.dimensions) <= s.entries) values++;
    if (s.dimensions > 30) values++;                        // o que dá no stb_vorbis, neste processador
    for (uint32_t i = 0; i < (s.kind == 1 ? values : 8); i++) b.put(0, 1);
    b.put(0, 6), b.put(0, 16);
    b.put(0, 6), b.put(1, 16), b.put(0, 5), b.put(0, 2), b.put(4, 4);
    b.put(0, 6), b.put(2, 16), b.put(0, 24), b.put(64, 24), b.put(s.part - 1, 24), b.put(0, 6), b.put(0, 8), b.put(1, 3), b.put(0, 1), b.put(0, 8);
    b.put(0, 6), b.put(0, 16), b.put(s.submaps > 1, 1);
    if (s.submaps > 1) b.put(s.submaps - 1, 4);
    b.put(0, 1), b.put(0, 2);
    if (s.submaps > 1) b.put(0, 4);
    for (uint32_t i = 0; i < s.submaps; i++) b.put(0, 24);
    b.put(0, 6), b.put(0, 1), b.put(0, 32), b.put(0, 8), b.put(1, 1);
    packet(out, b.out);
    return out;
}

static void liars(const fs::path& samples) {
    Bytes flac = read(samples / "la.flac");
    for (const int top : {0, 15}) {                         // 2^28 quadros, que ainda se reservariam, e 2^36, que não
        flac[21] = uint8_t((flac[21] & 0xF0) | top), flac[22] = top ? 0xFF : 0x10, flac[23] = flac[24] = flac[25] = top ? 0xFF : 0;
        const std::string path = save("mente.flac", flac);
        for (const Bus bus : {Bus::Effect, Bus::Music}) {
            Sound sound(Output::Memory);
            const Voice v = sound.play(path, {.bus = bus});
            const auto s = sound.mix(1);
            check(v && peak(s, .1, .4) > .45 && peak(s, .6, 1) == 0 && !sound.playing(v), "o FLAC que diz durar horas toca o que há, e acaba: " + sound.error());
        }
    }
    refused("WAV em que um segundo são 390 MB", save("largo.wav", wav(std::vector<float>(254 * 100, .5f), 384000, 254)), "memória demais");
}

static void vorbis(const fs::path& samples) {
    for (const Bus bus : {Bus::Effect, Bus::Music}) {
        Sound sound(Output::Memory);
        check(bool(sound.play(save("certo.ogg", ogg({})), {.bus = bus})), "o Ogg montado aqui, sem mentira, é aceito: " + sound.error());
        check(bool(sound.play(save("notas.ogg", ogg({.count = 100, .zeros = 400})), {.bus = bus})), "e com cem anotações vazias também: " + sound.error());
        check(bool(sound.play(save("quinze.ogg", ogg({}, {.submaps = 15})), {.bus = bus})), "e com quinze partes: " + sound.error());
    }
    refused("mais anotações do que cabem num int, de 8 em 8 bytes", save("conta.ogg", ogg({.count = 0x20000001, .zeros = 16000})));
    refused("uma anotação a mais do que há", save("conta.ogg", ogg({.count = 101, .zeros = 400})));
    refused("nome de quem fez maior que o arquivo", save("nome.ogg", ogg({.maker = 0x7FFFFFF0})));
    refused("anotação maior que o arquivo", save("nota.ogg", ogg({.count = 1, .first = 0x7FFFFFF0, .zeros = 100})));
    refused("livro cuja tabela dá a volta num int", save("livro.ogg", ogg({}, {.entries = 1 << 24, .dimensions = 65, .ordered = true})));
    refused("livro cujo tamanho dá a volta", save("livro.ogg", ogg({}, {.entries = 1 << 16, .dimensions = 65535, .kind = 2, .ordered = true})));
    refused("livro com entradas demais", save("livro.ogg", ogg({}, {.entries = 1 << 17, .dimensions = 4, .part = 4, .ordered = true})));
    refused("livro com valores demais", save("livro.ogg", ogg({}, {.entries = 1 << 16, .dimensions = 30, .part = 30, .ordered = true})));
    refused("livro vazio", save("vazio.ogg", ogg({}, {.empty = true})));
    refused("dezesseis partes, onde cabem quinze", save("partes.ogg", ogg({}, {.submaps = 16})));
    refused("pedaço que não fecha com o livro", save("pedaco.ogg", ogg({}, {.part = 3})));
    refused("cabeçalho de mais de 1 MB", save("longo.ogg", ogg({.count = 1, .first = 1100000, .zeros = 1100000})), "mais de 1 MB");
    const Bytes la = read(samples / "la.ogg");
    for (const size_t size : {size_t(4), size_t(40), size_t(70), size_t(1000)}) refused("Ogg cortado no cabeçalho", save("cortado.ogg", {la.begin(), la.begin() + std::ptrdiff_t(size)}));
}

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    folder = fs::path(argv[2]) / "mentiras";
    fs::remove_all(folder), fs::create_directories(folder);
    liars(argv[1]), vorbis(argv[1]);
    fs::remove_all(folder);
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
