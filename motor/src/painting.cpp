// SPDX-License-Identifier: MIT
#include "atelie/painting.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>

namespace atelie {

// Todo número lido do arquivo é suspeito: antes de usar um como posição ou tamanho, confere-se com o que o arquivo tem de verdade.
static uint32_t little(const uint8_t* p, int bytes) { uint32_t v = 0; for (int i = bytes; i--;) v = v << 8 | p[i]; return v; }
static uint32_t big(const uint8_t* p, int bytes) { uint32_t v = 0; for (int i = 0; i < bytes; i++) v = v << 8 | p[i]; return v; }
static Pixels refuse(std::string& why, const char* reason) { why = reason; return {}; }

static bool allowed(uint64_t width, uint64_t height, std::string& why) {
    if (!width || !height) return why = "a imagem diz que não tem tamanho", false;
    if (width > uint64_t(painting_side) || height > uint64_t(painting_side) || width * height > painting_points)
        return why = "a imagem diz " + std::to_string(width) + " x " + std::to_string(height) + ", e o teto é 16384 de lado e 8192 x 8192 pontos", false;
    return true;
}

static Pixels png(const uint8_t* f, size_t n, std::string& why) {
    if (n > painting_bytes) return refuse(why, "o PNG passa do teto de 256 MB");
    if (n < 33 || memcmp(f, "\x89PNG\r\n\x1a\n", 8) || big(f + 8, 4) != 13 || memcmp(f + 12, "IHDR", 4)) return refuse(why, "o PNG está cortado ou não começa pelo tamanho da imagem");
    const uint64_t width = big(f + 16, 4), height = big(f + 20, 4), depth = f[24], kind = f[25];
    if (!allowed(width, height, why)) return {};
    // Só os pares de tipo de cor e bits que o PNG define: cinza com 1 a 16, paleta com 1 a 8, e os outros com 8 ou 16. O stb_image que temos se perde nos outros.
    const bool few = depth == 1 || depth == 2 || depth == 4, whole = depth == 8 || depth == 16;
    if (!(kind == 0 ? few || whole : kind == 3 ? few || depth == 8 : (kind == 2 || kind == 4 || kind == 6) && whole)) return refuse(why, "o PNG tem um tipo de cor que não existe");
    // O deflate rende no máximo 1032 por 1: quem promete mais pontos do que cabem no arquivo mente, e nem a memória é pedida.
    const uint64_t channels = kind == 2 ? 3 : kind == 4 ? 2 : kind == 6 ? 4 : 1, plain = (width * depth + 7) / 8 * channels * height + height;
    if (plain / 1032 > n) return refuse(why, "o PNG mente o tamanho: não cabe tanto em tão pouco");
    // O que a leitura pode pedir de memória de uma vez: o dobro do que chegou comprimido e o dobro dos pontos sem compressão, que é como ela cresce,
    // e a imagem em RGBA, que com 16 bits ela monta antes de baixar para 8. Com isso, um PNG pequeno que se desdobra em gigabytes para cedo.
    // Abaixo de 1 GB sempre: o stb_image faz essa conta em int.
    const uint64_t ceiling = std::min<uint64_t>(std::max<uint64_t>({2 * n, 2 * plain, width * height * (depth == 16 ? 8 : 4)}) + 65536, (uint64_t(1) << 30) - 1);
    Pixels p = decode_image(f, n, 4, size_t(ceiling));
    if (!p.width) return refuse(why, "o PNG está estragado: os pontos não saem do tamanho que ele diz");
    return p;
}

// Uma linha do PSD comprimida (PackBits), para um canal só da saída. Tem de dar exatamente a largura, sem ler nem escrever além.
static bool unpack_row(const uint8_t* from, size_t length, uint8_t* to, size_t count) {
    size_t i = 0, o = 0;
    while (i < length) {
        const int head = int8_t(from[i++]);
        if (head == -128) continue;
        const size_t run = size_t(head < 0 ? 1 - head : head + 1);
        if (run > count - o || (head < 0 ? 1 : run) > length - i) return false;
        if (head < 0) { for (size_t k = 0; k < run; k++) to[4 * o++] = from[i]; i++; }
        else for (size_t k = 0; k < run; k++) to[4 * o++] = from[i++];
    }
    return o == count;
}

static Pixels psd(const uint8_t* f, size_t n, std::string& why) {
    if (n < 26) return refuse(why, "o PSD está cortado no cabeçalho");
    const uint32_t version = big(f + 4, 2), channels = big(f + 12, 2), height = big(f + 14, 4), width = big(f + 18, 4), depth = big(f + 22, 2), mode = big(f + 24, 2);
    if (version != 1) return refuse(why, "só o PSD comum é lido; este é de outra versão (o PSB, dos arquivos enormes, é a 2)");
    if (depth != 8 || mode != 3 || channels < 3 || channels > 56) return refuse(why, "só é lido o PSD em RGB com 8 bits por canal");
    if (!allowed(width, height, why)) return {};
    size_t at = 26;
    for (int part = 0; part < 3; part++) {                  // tabela de cores, recursos e camadas: cada parte diz o próprio tamanho, e nenhuma interessa aqui
        if (n - at < 4) return refuse(why, "o PSD está cortado antes da imagem juntada");
        const size_t skip = big(f + at, 4);
        at += 4;
        if (skip > n - at) return refuse(why, "uma parte do PSD diz um tamanho maior que o arquivo");
        at += skip;
    }
    if (n - at < 2) return refuse(why, "o PSD está cortado antes da imagem juntada");
    const uint32_t packing = big(f + at, 2);
    at += 2;
    if (packing > 1) return refuse(why, "a imagem juntada do PSD está comprimida de um jeito que não é lido");
    const size_t points = size_t(width) * size_t(height), used = std::min<size_t>(channels, 4), rows = size_t(channels) * size_t(height);
    if (packing == 0 ? (n - at) / channels < points : (n - at) / 2 < rows) return refuse(why, "o PSD está cortado: faltam pontos da imagem juntada");
    // Na comprimida, cada linha diz antes quantos bytes ocupa. A menor possível gasta 2 bytes a cada 128 pontos: quem diz menos, mente.
    size_t lines = at + rows * 2;
    if (packing == 1) for (size_t row = 0, left = n - lines; row < rows; row++) {
        const size_t length = big(f + at + row * 2, 2);
        if (length > left || length < (width + 127) / 128 * 2) return refuse(why, "o PSD está cortado ou mente o tamanho de uma linha");
        left -= length;
    }
    Pixels p{int(width), int(height), 4, std::vector<uint8_t>(points * 4, 255)};  // sem o quarto canal, a imagem é opaca
    for (size_t c = 0; c < used; c++) {                     // os canais vêm um depois do outro: vermelho, verde, azul e, se houver, a transparência
        if (packing == 0) { for (size_t i = 0; i < points; i++) p.data[4 * i + c] = f[at + c * points + i]; continue; }
        for (size_t y = 0; y < height; y++) {
            const size_t length = big(f + at + (c * height + y) * 2, 2);
            if (!unpack_row(f + lines, length, &p.data[y * width * 4 + c], width)) return refuse(why, "uma linha do PSD não tem a largura da imagem");
            lines += length;
        }
    }
    return p;
}

static uint32_t checksum(const uint8_t* p, size_t n) {      // o CRC-32 do zip
    static const auto table = [] {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; t[i] = c; }
        return t;
    }();
    uint32_t c = ~0u;
    while (n--) c = table[(c ^ *p++) & 255] ^ (c >> 8);
    return ~c;
}

// O .kra e o .ora: um zip com a imagem juntada num PNG da raiz. Só ele é procurado, pelo nome exato, e nada é gravado:
// um nome como "../mergedimage.png" ou "/etc/…" não é ele, e não vai para lugar nenhum.
static Pixels zip(const uint8_t* f, size_t n, std::string& why) {
    static const char wanted[] = "mergedimage.png";
    const size_t wanted_size = sizeof wanted - 1;
    size_t end = n;                                         // o fim do zip diz onde está a lista de arquivos; depois dele só cabe um comentário, de até 65535 letras
    for (size_t back = 22; back <= n && back <= 22 + 65535; back++)
        if (little(f + n - back, 4) == 0x06054b50 && little(f + n - back + 20, 2) <= back - 22) { end = n - back; break; }
    if (end == n) return refuse(why, "o zip está cortado: falta o fim, onde fica a lista de arquivos");
    const size_t count = little(f + end + 10, 2), list_size = little(f + end + 12, 4), list = little(f + end + 16, 4);
    if (count == 0xFFFF || list_size == 0xFFFFFFFF || list == 0xFFFFFFFF) return refuse(why, "zip de mais de 4 GB (zip64) não é lido");
    if (list > end || list_size > end - list) return refuse(why, "a lista de arquivos do zip aponta para fora dele");
    const size_t list_end = list + list_size;
    for (size_t at = list, k = 0; k < count; k++) {
        if (list_end - at < 46 || little(f + at, 4) != 0x02014b50) return refuse(why, "a lista de arquivos do zip está estragada");
        const uint8_t* e = f + at;
        const size_t name = little(e + 28, 2), tail = size_t(little(e + 30, 2)) + little(e + 32, 2);
        if (list_end - at - 46 < name + tail) return refuse(why, "a lista de arquivos do zip está estragada");
        at += 46 + name + tail;
        if (name != wanted_size || memcmp(e + 46, wanted, wanted_size)) continue;

        const uint32_t flags = little(e + 8, 2), method = little(e + 10, 2), sum = little(e + 16, 4);
        const size_t packed = little(e + 20, 4), full = little(e + 24, 4), local = little(e + 42, 4);
        if (flags & 1) return refuse(why, "a imagem juntada está protegida por senha");
        if (method != 0 && method != 8) return refuse(why, "a imagem juntada está comprimida de um jeito que não é lido");
        if (!full) return refuse(why, "a imagem juntada está vazia");
        if (full > painting_bytes) return refuse(why, "a imagem juntada diz que passa do teto de 256 MB");
        if (local > list || list - local < 30 || little(f + local, 4) != 0x04034b50) return refuse(why, "a imagem juntada aponta para fora do zip");
        const size_t data = local + 30 + little(f + local + 26, 2) + little(f + local + 28, 2);
        if (data > list || packed > list - data) return refuse(why, "o zip está cortado: a imagem juntada não cabe nele");
        if (method == 0) {
            if (packed != full) return refuse(why, "a imagem juntada mente o tamanho");
            if (checksum(f + data, full) != sum) return refuse(why, "a imagem juntada está estragada: a soma do zip não confere");
            return png(f + data, full, why);
        }
        // O deflate rende no máximo 1032 por 1: quem promete mais é bomba, e nem a memória é pedida. A saída é do tamanho dito, e o que passar dele para.
        if (full / 1032 > packed) return refuse(why, "a imagem juntada mente o tamanho: não cabe tanto em tão pouco");
        const std::vector<uint8_t> open = inflate_raw(f + data, packed, full);
        if (open.size() != full) return refuse(why, "a imagem juntada não se desdobra no tamanho que o zip diz");
        if (checksum(open.data(), full) != sum) return refuse(why, "a imagem juntada está estragada: a soma do zip não confere");
        return png(open.data(), full, why);
    }
    return refuse(why, "o zip não traz a imagem juntada (mergedimage.png): não é .kra nem .ora");
}

Pixels decode_painting(const uint8_t* f, size_t n, std::string& why) {
    why.clear();
    if (n >= 4 && !memcmp(f, "\x89PNG", 4)) return png(f, n, why);
    if (n >= 4 && !memcmp(f, "8BPS", 4)) return psd(f, n, why);
    if (n >= 4 && !memcmp(f, "PK\x03\x04", 4)) return zip(f, n, why);
    return refuse(why, n ? "não é PNG, PSD, KRA nem ORA" : "o arquivo está vazio");
}

// Vai de trecho em trecho até o começo dos pontos, e dali procura a marca do fim. A miniatura que a câmera guarda no cabeçalho tem a dela, e não conta.
static bool whole_jpeg(const uint8_t* f, size_t n) {
    size_t at = 2;
    while (n - at >= 4 && f[at] == 0xFF && f[at + 1] != 0xDA) {
        if (f[at + 1] == 0xFF) { at++; continue; }          // enchimento
        const size_t length = big(f + at + 2, 2);
        if (length < 2 || length > n - at - 2) return false;
        at += 2 + length;
    }
    static const uint8_t last[] = {0xFF, 0xD9};
    return std::search(f + at, f + n, last, last + 2) != f + n;
}
Pixels decode_picture(const uint8_t* f, size_t n, std::string& why) {
    if (n < 4 || memcmp(f, "\xFF\xD8\xFF", 3)) return decode_painting(f, n, why);
    why.clear();
    if (!whole_jpeg(f, n)) return refuse(why, "o JPEG está cortado");
    const Pixels size = image_size(f, n);
    if (size.width <= 0 || size.height <= 0) return refuse(why, "o JPEG está estragado");
    if (!allowed(uint64_t(size.width), uint64_t(size.height), why)) return {};
    Pixels p = decode_image(f, n, 4);
    return p.data.empty() ? refuse(why, "o JPEG está estragado") : p;
}

static Pixels load(const std::string& path, std::string& why, Pixels (*decode)(const uint8_t*, size_t, std::string&)) {
    std::error_code failed;
    const auto size = std::filesystem::file_size(path, failed);
    if (failed) return refuse(why, "o arquivo não existe ou não se deixa ler");
    if (size > painting_file) return refuse(why, "o arquivo passa do teto de 1 GB");
    const auto file = load_file(path);
    if (file.size() != size) return refuse(why, "o arquivo não se deixa ler");
    return decode(file.data(), file.size(), why);
}
Pixels load_painting(const std::string& path, std::string& why) { return load(path, why, decode_painting); }
Pixels load_picture(const std::string& path, std::string& why) { return load(path, why, decode_picture); }

}  // namespace atelie
