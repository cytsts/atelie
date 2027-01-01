// SPDX-License-Identifier: MIT
// Lê as páginas e os três pacotes de cabeçalho na mesma ordem do stb_vorbis, e recusa o que faria ele errar uma conta de memória. O que ele mesmo confere
// não se repete aqui. Onde cada recusa se aplica lá está em som/externos/LEIA-ME.md.
#include "ogg.h"

#include <algorithm>
#include <bit>
#include <string_view>
#include <vector>

namespace atelie {
namespace {
using Bytes = std::span<const uint8_t>;
constexpr uint32_t MostEntries = 1 << 16, MostValues = 1 << 20;  // por livro, e somando todos. Os de verdade não chegam a um décimo disso
constexpr uint32_t MostDimensions = 30;                     // acima disto, a raiz que o stb_vorbis tira estoura um int, e cada processador dá um resultado
constexpr uint32_t MostChannels = 16, MostSubmaps = 15;

bool starts(Bytes b, std::string_view with) { return b.size() >= with.size() && std::equal(with.begin(), with.end(), b.begin(), [](char a, uint8_t c) { return uint8_t(a) == c; }); }

struct Pages {
    Bytes all;
    size_t at = 0, segment = 0, segments = 0, data = 0;     // `at` é a página seguinte; `data`, o próximo byte desta
    Bytes table = {};
    bool cut = false;                                       // acabou antes da hora

    bool page(bool continued) {
        const Bytes b = all.subspan(at);
        if (b.size() < 27 || b.size() < size_t(27) + b[26]) return cut = true, false;
        if (!starts(b, "OggS") || b[4] || !b[26] || bool(b[5] & 1) != continued) return false;
        segments = b[26], segment = 0, table = b.subspan(27, segments), data = at + 27 + segments;
        size_t size = 0;
        for (const uint8_t s : table) size += s;
        if (all.size() - data < size) return cut = true, false;
        at = data + size;
        return true;
    }
    bool packet(std::vector<uint8_t>& out) {
        out.clear();
        for (bool begun = false;; begun = true) {
            if (segment == segments && !page(begun)) return false;
            const size_t size = table[segment++];
            out.insert(out.end(), all.begin() + std::ptrdiff_t(data), all.begin() + std::ptrdiff_t(data + size));
            data += size;
            if (size < 255) return true;
        }
    }
};

bool comments(Bytes b) {
    size_t at = 7;
    const auto number = [&](uint32_t& n) {
        if (b.size() - at < 4) return false;
        n = uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 | uint32_t(b[at + 2]) << 16 | uint32_t(b[at + 3]) << 24, at += 4;
        return true;
    };
    const auto text = [&] { uint32_t n = 0; if (!number(n) || n > b.size() - at) return false; at += n; return true; };
    uint32_t count = 0;
    if (!starts(b, "\3vorbis") || !text() || !number(count) || count > (b.size() - at) / 4) return false;
    while (count--) if (!text()) return false;
    return at < b.size();
}

struct Bits {
    Bytes b;
    size_t at = 0;
    bool over = false;                                      // pediu mais do que há. Daí em diante, só zeros
    uint32_t take(uint32_t n) {
        if (over || b.size() * 8 - at < n) return over = true, 0;
        uint32_t v = 0;
        for (uint32_t i = 0; i < n; i++, at++) v |= uint32_t(b[at / 8] >> (at % 8) & 1) << i;
        return v;
    }
    void skip(size_t n) { if (over || b.size() * 8 - at < n) over = true; else at += n; }
};
uint32_t width(uint32_t n) { return uint32_t(std::bit_width(n)); }
uint32_t root(uint32_t entries, uint32_t dimensions) {      // o maior r em que r elevado a `dimensions` não passa de `entries`
    for (uint32_t r = 1;; r++) {
        uint64_t power = 1;
        for (uint32_t i = 0; i < dimensions && power <= entries; i++) power *= r + 1;
        if (power > entries) return r;
    }
}

bool setup(Bytes packet, uint32_t channels) {
    if (!starts(packet, "\5vorbis")) return false;
    Bits b{packet.subspan(7)};
    std::vector<uint32_t> books(b.take(8) + 1);             // de cada livro, só as dimensões importam depois
    uint32_t values = 0;
    for (uint32_t& dimensions : books) {
        if (b.take(24) != 0x564342) return false;
        dimensions = b.take(16);
        const uint32_t entries = b.take(24);
        if (!dimensions || dimensions > MostDimensions || !entries || entries > MostEntries || (values += entries * dimensions) > MostValues) return false;
        uint32_t used = 0;
        if (b.take(1)) {
            b.take(5);
            for (int length = 0; used < entries; length++) {
                const uint32_t n = b.take(width(entries - used));
                if (b.over || length > 32 || n > entries - used) return false;
                used += n;
            }
        } else {
            const bool sparse = b.take(1);
            for (uint32_t i = 0; i < entries; i++) if (!sparse || b.take(1)) b.take(5), used++;
        }
        if (!used) return false;
        const uint32_t kind = b.take(4);
        if (kind > 2) return false;
        if (kind) {
            b.skip(64);
            const uint32_t each = b.take(4) + 1;
            b.skip(1 + size_t(each) * (kind == 1 ? root(entries, dimensions) : entries * dimensions));
        }
        if (b.over) return false;
    }
    b.skip(16 * size_t(b.take(6) + 1));
    for (uint32_t floors = b.take(6) + 1; floors--;) {
        if (b.take(16) != 1) return false;                  // o outro jeito o stb_vorbis não lê
        uint8_t list[31], sizes[16]{};
        const uint32_t parts = b.take(5);
        uint32_t classes = 0, points = 0;
        for (uint32_t i = 0; i < parts; i++) list[i] = uint8_t(b.take(4)), classes = std::max(classes, list[i] + 1u);
        for (uint32_t i = 0; i < classes; i++) {
            sizes[i] = uint8_t(b.take(3) + 1);
            const uint32_t sub = b.take(2);
            b.skip((sub ? 8 : 0) + (size_t(8) << sub));
        }
        b.skip(2);
        const uint32_t range = b.take(4);
        for (uint32_t i = 0; i < parts; i++) points += sizes[list[i]];
        b.skip(size_t(points) * range);
    }
    for (uint32_t residues = b.take(6) + 1; residues--;) {
        const uint32_t kind = b.take(16);
        b.skip(48);
        const uint32_t size = b.take(24) + 1, classes = b.take(6) + 1;
        b.skip(8);
        int used = 0;
        for (uint32_t i = 0; i < classes; i++) { const uint32_t low = b.take(3); used += std::popcount(low) + std::popcount(b.take(1) ? b.take(5) : 0); }
        while (used--) {
            const uint32_t book = b.take(8);
            if (book >= books.size() || (kind == 2 && size % books[book])) return false;
        }
    }
    for (uint32_t mappings = b.take(6) + 1; mappings--;) {
        b.skip(16);
        const uint32_t submaps = b.take(1) ? b.take(4) + 1 : 1;
        if (submaps > MostSubmaps) return false;
        if (b.take(1)) b.skip(size_t(b.take(8) + 1) * 2 * width(channels - 1));
        b.skip(2 + (submaps > 1 ? 4 * size_t(channels) : 0) + 24 * size_t(submaps));
    }
    return !b.over;
}
}  // namespace

Ogg ogg_start(Bytes bytes) {
    Pages pages{bytes};
    std::vector<uint8_t> packet;
    const auto bad = [&] { return pages.cut && bytes.size() >= OggMost ? Ogg::Long : Ogg::Broken; };
    if (!pages.packet(packet)) return bad();
    if (pages.segments != 1 || packet.size() != 30 || !starts(packet, "\1vorbis")) return Ogg::Broken;
    const uint32_t channels = packet[11];
    if (!channels || channels > MostChannels) return Ogg::Broken;
    if (!pages.packet(packet)) return bad();
    if (!comments(packet)) return Ogg::Broken;
    if (!pages.packet(packet)) return bad();
    return setup(packet, channels) ? Ogg::Fits : Ogg::Broken;
}
}  // namespace atelie
