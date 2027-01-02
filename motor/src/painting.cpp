// SPDX-License-Identifier: MIT
#include "atelie/painting.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstring>
#include <filesystem>
#include <map>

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

static Pixels png(const uint8_t* f, size_t n, size_t& blocks, std::string& why) {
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
    Pixels p = decode_image(f, n, 4, size_t(ceiling), &blocks);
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

// O .kra e o .ora são zip. Um arquivo de dentro só é procurado pelo nome exato, e nada é gravado: um nome como "../mergedimage.png" ou "/etc/…"
// não é o que se procura, e não vai para lugar nenhum.
namespace {
struct Zip {
    const uint8_t* f = nullptr;
    size_t list = 0, blocks = painting_blocks;              // `blocks`: quantos blocos do deflate ainda se pode abrir
    std::map<std::string_view, const uint8_t*> files;       // o nome de cada arquivo e o lugar dele na lista; do nome repetido, vale o primeiro
    bool broken = false;                                    // a lista está estragada depois do último de `files`
};
enum class Found { Yes, No, Broken };
}
static bool open_zip(const uint8_t* f, size_t n, Zip& z, std::string& why) {
    size_t end = n;                                         // o fim do zip diz onde está a lista de arquivos; depois dele só cabe um comentário, de até 65535 letras
    for (size_t back = 22; back <= n && back <= 22 + 65535; back++)
        if (little(f + n - back, 4) == 0x06054b50 && little(f + n - back + 20, 2) <= back - 22) { end = n - back; break; }
    if (end == n) return why = "o zip está cortado: falta o fim, onde fica a lista de arquivos", false;
    const size_t count = little(f + end + 10, 2), list_size = little(f + end + 12, 4), list = little(f + end + 16, 4);
    if (count == 0xFFFF || list_size == 0xFFFFFFFF || list == 0xFFFFFFFF) return why = "zip de mais de 4 GB (zip64) não é lido", false;
    if (list > end || list_size > end - list) return why = "a lista de arquivos do zip aponta para fora dele", false;
    // A lista é lida uma vez só: procurada de novo a cada camada, uma com 65 mil nomes custaria centenas de milhões de passos.
    z.f = f, z.list = list;
    for (size_t at = list, k = 0; k < count; k++) {
        const size_t left = list + list_size - at;
        const uint8_t* e = f + at;
        if ((z.broken = left < 46 || little(e, 4) != 0x02014b50)) break;
        const size_t name = little(e + 28, 2), size = 46 + name + little(e + 30, 2) + little(e + 32, 2);
        if ((z.broken = size > left)) break;
        z.files.emplace(std::string_view(reinterpret_cast<const char*>(e + 46), name), e), at += size;
    }
    return true;
}

// Um arquivo de dentro do zip, já desdobrado e com a soma conferida. `what` é como ele se chama nos motivos, no feminino: "a imagem juntada".
// Sem compressão, `out` aponta para dentro do zip; com ela, para `kept`. Achado o arquivo, `size` é o tamanho que a lista diz, mesmo se ele é recusado.
static Found entry(Zip& z, std::string_view wanted, const std::string& what, size_t ceiling, std::vector<uint8_t>& kept, const uint8_t*& out, size_t& size, std::string& why) {
    const uint8_t* f = z.f;
    const auto broken = [&](std::string reason) { why = std::move(reason); return Found::Broken; };
    const auto known = z.files.find(wanted);
    if (known == z.files.end()) return z.broken ? broken("a lista de arquivos do zip está estragada") : Found::No;
    const uint8_t* e = known->second;
    const uint32_t flags = little(e + 8, 2), method = little(e + 10, 2), sum = little(e + 16, 4);
    const size_t packed = little(e + 20, 4), full = little(e + 24, 4), local = little(e + 42, 4);
    size = full;
    if (flags & 1) return broken(what + " está protegida por senha");
    if (method != 0 && method != 8) return broken(what + " está comprimida de um jeito que não é lido");
    if (!full) return broken(what + " está vazia");
    if (full > ceiling) return broken(what + " diz que passa do teto de " + std::to_string(ceiling >> 20) + " MB");
    if (local > z.list || z.list - local < 30 || little(f + local, 4) != 0x04034b50) return broken(what + " aponta para fora do zip");
    const size_t data = local + 30 + little(f + local + 26, 2) + little(f + local + 28, 2);
    if (data > z.list || packed > z.list - data) return broken("o zip está cortado: " + what + " não cabe nele");
    if (method == 0) {
        if (packed != full) return broken(what + " mente o tamanho");
        out = f + data;
    } else {
        // O deflate rende no máximo 1032 por 1: quem promete mais é bomba, e nem a memória é pedida. A saída é do tamanho dito, e o que passar dele para.
        if (full / 1032 > packed) return broken(what + " mente o tamanho: não cabe tanto em tão pouco");
        // E nenhum programa que comprime gasta mais que 9 bits por byte, que é o pior do código fixo, e uns poucos no fim: o que passa disso é recheio,
        // blocos que não dão byte nenhum, e citado por mil camadas prenderia o programa.
        if (packed > full + full / 8 + 1024) return broken(what + " não se desdobra direito: é maior comprimida do que solta");
        kept = inflate_raw(f + data, packed, full, &z.blocks);
        if (kept.size() != full) return broken(what + " não se desdobra no tamanho que o zip diz");
        out = kept.data();
    }
    if (checksum(out, full) != sum) return broken(what + " está estragada: a soma do zip não confere");
    return Found::Yes;
}

// A imagem juntada do .kra e do .ora: um PNG na raiz do zip.
static Pixels zip(const uint8_t* f, size_t n, std::string& why) {
    Zip z;
    std::vector<uint8_t> kept;
    const uint8_t* data = nullptr;
    size_t size = 0;
    if (!open_zip(f, n, z, why)) return {};
    const Found found = entry(z, "mergedimage.png", "a imagem juntada", painting_bytes, kept, data, size, why);
    if (found == Found::Yes) return png(data, size, z.blocks, why);
    return found == Found::No ? refuse(why, "o zip não traz a imagem juntada (mergedimage.png): não é .kra nem .ora") : Pixels{};
}

Pixels decode_painting(const uint8_t* f, size_t n, std::string& why) {
    why.clear();
    size_t blocks = painting_blocks;
    if (n >= 4 && !memcmp(f, "\x89PNG", 4)) return png(f, n, blocks, why);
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
    if (n > painting_bytes) return refuse(why, "o JPEG passa do teto de 256 MB");
    if (!whole_jpeg(f, n)) return refuse(why, "o JPEG está cortado");
    const Pixels size = image_size(f, n);
    if (size.width <= 0 || size.height <= 0) return refuse(why, "o JPEG está estragado");
    if (!allowed(uint64_t(size.width), uint64_t(size.height), why)) return {};
    Pixels p = decode_image(f, n, 4);
    return p.data.empty() ? refuse(why, "o JPEG está estragado") : p;
}

// O arquivo inteiro na memória, dentro do teto; vazio, com o motivo, se não dá.
static std::vector<uint8_t> whole_file(const std::string& path, std::string& why) {
    std::error_code failed;
    const auto size = std::filesystem::file_size(path, failed);
    if (failed) return why = "o arquivo não existe ou não se deixa ler", std::vector<uint8_t>{};
    if (size > painting_file) return why = "o arquivo passa do teto de 1 GB", std::vector<uint8_t>{};
    auto file = load_file(path);
    if (file.size() != size) return why = "o arquivo não se deixa ler", std::vector<uint8_t>{};
    if (file.empty()) why = "o arquivo está vazio";
    return file;
}
Pixels load_painting(const std::string& path, std::string& why) {
    const auto file = whole_file(path, why);
    return file.empty() ? Pixels{} : decode_painting(file.data(), file.size(), why);
}
Pixels load_picture(const std::string& path, std::string& why) {
    const auto file = whole_file(path, why);
    return file.empty() ? Pixels{} : decode_picture(file.data(), file.size(), why);
}

// ---- as camadas do .ora ----
// O pedaço do XML que o stack.xml usa: marcas com atributos entre aspas. DOCTYPE, CDATA e entidade inventada não são lidos: o arquivo é recusado.
namespace {
struct Tag {
    std::string_view name;
    bool closes = false, alone = false;                     // </nome>, e <nome/>
    std::vector<std::pair<std::string_view, std::string>> said;
    const std::string* find(std::string_view key) const { for (const auto& [k, v] : said) if (k == key) return &v; return nullptr; }
};
}
static bool name_letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == ':' || c == '.' || uint8_t(c) >= 0x80; }
static void blanks(std::string_view& s) { while (!s.empty() && (s[0] == ' ' || s[0] == '\t' || s[0] == '\r' || s[0] == '\n')) s.remove_prefix(1); }
// O valor de um atributo, com &amp; e as outras já trocadas pela letra. Quebra de linha e tab viram espaço. Outra letra
// de controle, e byte que não é UTF-8, recusa o arquivo: o nome e os motivos levam estes textos até o terminal, e nada do arquivo mexe nele.
static bool plain(std::string_view s, std::string& out) {
    static constexpr std::pair<std::string_view, char> known[] = {{"amp", '&'}, {"lt", '<'}, {"gt", '>'}, {"quot", '"'}, {"apos", '\''}};
    while (!s.empty()) {
        if (s[0] != '&') { out += s[0], s.remove_prefix(1); continue; }
        const size_t end = s.find(';');
        if (end == s.npos || end < 2 || end > 10) return false;
        const std::string_view word = s.substr(1, end - 1);
        s.remove_prefix(end + 1);
        if (word[0] != '#') {
            const auto* k = std::find_if(std::begin(known), std::end(known), [&](const auto& e) { return e.first == word; });
            if (k == std::end(known)) return false;
            out += k->second;
            continue;
        }
        const bool hex = word.size() > 1 && word[1] == 'x';
        uint32_t u = 0;
        const char *from = word.data() + (hex ? 2 : 1), *to = word.data() + word.size();
        if (from == to || std::from_chars(from, to, u, hex ? 16 : 10).ptr != to || !u || u > 0x10FFFF || (u >= 0xD800 && u < 0xE000)) return false;
        if (u < 0x80) out += char(u);                       // em UTF-8
        else if (u < 0x800) out += char(0xC0 | u >> 6), out += char(0x80 | (u & 0x3F));
        else if (u < 0x10000) out += char(0xE0 | u >> 12), out += char(0x80 | (u >> 6 & 0x3F)), out += char(0x80 | (u & 0x3F));
        else out += char(0xF0 | u >> 18), out += char(0x80 | (u >> 12 & 0x3F)), out += char(0x80 | (u >> 6 & 0x3F)), out += char(0x80 | (u & 0x3F));
    }
    for (size_t i = 0; i < out.size();) {
        const uint8_t c = uint8_t(out[i]);
        if (c == '\t' || c == '\n' || c == '\r') out[i] = ' ';
        const size_t more = c < 0x80 ? 0 : c >= 0xC2 && c < 0xE0 ? 1 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : 4;  // 4: não começa letra nenhuma
        if (more == 4 || more >= out.size() - i) return false;
        uint32_t u = more ? c & (0x3F >> more) : uint8_t(out[i]);
        for (size_t k = 1; k <= more; k++) { if ((out[i + k] & 0xC0) != 0x80) return false; u = u << 6 | (out[i + k] & 0x3F); }
        if (u < 0x20 || (u >= 0x7F && u < 0xA0) || (more == 2 && u < 0x800) || (more == 3 && u < 0x10000) || u > 0x10FFFF || (u >= 0xD800 && u < 0xE000)) return false;
        i += more + 1;
    }
    return true;
}
// A próxima marca de `s`, que anda. 1: veio; 0: o texto acabou; -1: está estragado.
static int next_tag(std::string_view& s, Tag& t) {
    for (;;) {
        const size_t open = s.find('<');
        if (open == s.npos) return 0;
        s.remove_prefix(open);
        if (s.starts_with("<?") || s.starts_with("<!--")) {  // a primeira linha do XML, e comentário
            const std::string_view close = s[1] == '?' ? "?>" : "-->";
            const size_t end = s.find(close, 2);
            if (end == s.npos) return -1;
            s.remove_prefix(end + close.size());
            continue;
        }
        if (s.starts_with("<!")) return -1;
        s.remove_prefix(1), t = {};
        if ((t.closes = s.starts_with('/'))) s.remove_prefix(1);
        const auto word = [&] { size_t k = 0; while (k < s.size() && name_letter(s[k])) k++; const std::string_view w = s.substr(0, k); s.remove_prefix(k); return w; };
        if ((t.name = word()).empty()) return -1;
        for (;;) {
            blanks(s);
            if (s.starts_with('>')) return s.remove_prefix(1), 1;
            if (s.starts_with("/>") && !t.closes) return s.remove_prefix(2), t.alone = true, 1;
            const std::string_view key = word();
            blanks(s);
            if (key.empty() || t.closes || !s.starts_with('=')) return -1;
            s.remove_prefix(1), blanks(s);
            const size_t end = s.empty() || (s[0] != '"' && s[0] != '\'') ? s.npos : s.find(s[0], 1);
            std::string value;
            if (end == s.npos || !plain(s.substr(1, end - 1), value)) return -1;
            s.remove_prefix(end + 1), t.said.emplace_back(key, std::move(value));
        }
    }
}
// Um número inteiro de um atributo, de `least` a `most`; sem o atributo, vale `otherwise`.
static bool whole(const Tag& t, std::string_view key, int64_t least, int64_t most, int64_t otherwise, int64_t& out) {
    const std::string* v = t.find(key);
    if (!v) return out = otherwise, true;
    const auto [stop, bad] = std::from_chars(v->data(), v->data() + v->size(), out);  // o número que não cabe em `out` também anda até o fim, e só `bad` diz
    return bad == std::errc() && stop == v->data() + v->size() && out >= least && out <= most;
}

Layered decode_layers(const uint8_t* f, size_t n, std::string& why) {
    why.clear();
    const auto no = [&](std::string reason) { why = std::move(reason); return Layered{}; };
    if (!n) return no("o arquivo está vazio");
    if (n < 4 || memcmp(f, "PK\x03\x04", 4)) return no("as camadas só são lidas do .ora (OpenRaster): no Krita e no GIMP, salve ou exporte com esse formato");
    Zip z;
    std::vector<uint8_t> kept;
    const uint8_t* data = nullptr;
    size_t size = 0;
    if (!open_zip(f, n, z, why)) return {};
    const Found listed = entry(z, "stack.xml", "a lista de camadas (stack.xml)", painting_stack, kept, data, size, why);
    if (listed == Found::No) return no("o zip não traz a lista de camadas (stack.xml): as camadas só são lidas do .ora; o .kra, salve como .ora no Krita");
    if (listed != Found::Yes) return {};

    const char* const Broken = "a lista de camadas (stack.xml) está estragada";
    struct Level { std::string_view tag; size_t path; double opacity; bool visible, stack; std::string blend; };  // o que está aberto: `path` é o tamanho do caminho antes dele
    std::vector<Level> open;
    std::string path;                                       // os nomes dos grupos abertos, juntados por /
    std::string_view s(reinterpret_cast<const char*>(data), size);
    Layered all;
    std::vector<std::string> sources;                       // o arquivo de cada camada, na ordem de `all.layers`
    std::vector<uint8_t> unpacked;
    const uint8_t* file = nullptr;
    size_t points = 0, bytes = 0, unfolded = 0;
    Tag t;
    int got = 0;
    while ((got = next_tag(s, t)) > 0) {
        if (t.closes) {
            if (open.empty() || open.back().tag != t.name) return no(Broken);
            path.resize(open.back().path), open.pop_back();
            continue;
        }
        const bool first = open.empty();
        if (first && !all.width && t.name != "image") return no("a lista de camadas (stack.xml) não começa por <image>");
        if (first ? all.width != 0 : t.name == "image" || open.size() >= 64) return no(Broken);  // uma imagem só, e grupos dentro de grupos até 64
        Level level{t.name, path.size(), first ? 1 : open.back().opacity, first || open.back().visible, t.name == "stack", first ? "" : open.back().blend};
        if (first) {
            int64_t w = 0, h = 0;
            if (!whole(t, "w", 0, INT32_MAX, 0, w) || !whole(t, "h", 0, INT32_MAX, 0, h)) return no(Broken);
            if (!allowed(uint64_t(w), uint64_t(h), why)) return {};
            all.width = int(w), all.height = int(h);
        }
        const bool layer = t.name == "layer";
        std::string name = path;
        if (layer || level.stack) {
            double opacity = 1;
            if (const std::string* v = t.find("opacity")) {
                const auto [stop, bad] = std::from_chars(v->data(), v->data() + v->size(), opacity);
                if (bad != std::errc() || stop != v->data() + v->size() || !(opacity >= 0 && opacity <= 1)) return no("uma camada diz uma opacidade que não é número de 0 a 1");
            }
            const std::string* seen = t.find("visibility");
            level.opacity *= opacity, level.visible = level.visible && !(seen && *seen == "hidden");
            // A mistura do grupo vale para as camadas de dentro: quem não sabe fazê-la tem de saber que ela existe. O nome é curto, porque cada camada leva o seu.
            if (const std::string* mode = t.find("composite-op"); mode && !mode->empty() && *mode != "svg:src-over") {
                if (mode->size() > 80) return no("uma camada diz uma mistura com nome de mais de 80 letras");
                level.blend = *mode;
            }
            // O nome do grupo de fora, o que fica direto em <image>, não conta: o Krita o chama de "root", e o GIMP não lhe dá nome.
            if (const std::string* own = t.find("name"); own && !own->empty() && (layer || open.back().stack)) name += (name.empty() ? "" : "/") + *own;
            if (name.size() > 4096) return no("o nome de uma camada, com os grupos, passa de 4096 letras");
        }
        if (layer) {
            const std::string* src = t.find("src");
            int64_t x = 0, y = 0;
            if (!src || src->empty()) return no("a camada " + name + " não diz o arquivo dela (src)");
            if (!whole(t, "x", -painting_side, painting_side, 0, x) || !whole(t, "y", -painting_side, painting_side, 0, y)) return no("a camada " + name + " diz um lugar que não é número inteiro, ou que passa de 16384 pontos");
            if (all.layers.size() >= painting_layers) return no("o arquivo tem mais de " + std::to_string(painting_layers) + " camadas");
            // Primeiro só o tamanho: a soma das camadas tem o mesmo teto de uma imagem, e os pontos só são abertos depois de a lista inteira caber nele.
            // Os bytes também somam, e antes de desdobrar: um PNG de um ponto com megabytes atrás, citado por mil camadas, prenderia o programa.
            const size_t left = painting_bytes - unfolded;
            bytes = 0;
            const Found found = entry(z, *src, "a camada " + *src, left, unpacked, file, bytes, why);
            if (bytes > left) return no("as camadas, desdobradas, somam mais que o teto de " + std::to_string(painting_bytes >> 20) + " MB");
            if (found == Found::No) return no("o zip não traz a camada " + *src + ", que a lista de camadas cita");
            if (found != Found::Yes) return {};
            unfolded += bytes;
            const Pixels said = image_size(file, bytes);
            if ((points += size_t(said.width) * size_t(said.height)) > painting_points) return no("as camadas somam mais pontos que o teto, de 8192 x 8192");
            PaintLayer& l = all.layers.emplace_back();
            l.name = std::move(name), l.x = int(x), l.y = int(y), l.opacity = int(level.opacity * 255 + .5), l.visible = level.visible, l.blend = level.blend;
            sources.push_back(*src);
        }
        if (!t.alone) {
            if (level.stack) path = std::move(name);
            open.push_back(std::move(level));
        }
    }
    if (got < 0 || !open.empty() || !all.width) return no(Broken);
    for (size_t i = 0; i < sources.size(); i++) {
        const std::string what = "a camada " + sources[i];
        if (entry(z, sources[i], what, painting_bytes, unpacked, file, bytes, why) != Found::Yes) return {};
        if (!(all.layers[i].image = png(file, bytes, z.blocks, why)).width) return no(what + ": " + why);
    }
    std::reverse(all.layers.begin(), all.layers.end());     // no arquivo a de cima vem primeiro
    return all;
}

Layered load_layers(const std::string& path, std::string& why) {
    const auto file = whole_file(path, why);
    return file.empty() ? Layered{} : decode_layers(file.data(), file.size(), why);
}

}  // namespace atelie
