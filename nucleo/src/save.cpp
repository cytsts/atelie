// SPDX-License-Identifier: MIT
#include "atelie/save.h"

#include <fcntl.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <charconv>
#include <cstdio>
#include <filesystem>
#include <set>

#include "atelie/image.h"

namespace atelie {
namespace fs = std::filesystem;
constexpr int Format = Saves::Format;
constexpr std::string_view Before = ".antes", Part = ".parte";
constexpr std::string_view About = "# Partida guardada pelo Ateliê. Mudada à mão, a soma deixa de bater e o jogo volta à cópia de segurança.\n";

// ---- o texto ----
// A soma é a CRC-32, a do zip e do PNG. Um bit trocado ela acusa sempre; um arquivo cortado, menos uma vez em quatro bilhões.
static uint32_t checksum(std::string_view text) {
    static constexpr auto Table = [] {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; i++) { t[i] = i; for (int k = 0; k < 8; k++) t[i] = t[i] & 1 ? 0xEDB88320u ^ t[i] >> 1 : t[i] >> 1; }
        return t;
    }();
    uint32_t c = ~0u;
    for (const char b : text) c = Table[(c ^ uint8_t(b)) & 0xFF] ^ c >> 8;
    return ~c;
}
static std::string seal(std::string_view rest) {            // a primeira linha, que fala de todas as outras
    char b[32];
    snprintf(b, sizeof b, "soma = \"%08x\"\n", checksum(rest));
    return b;
}

std::string game_flaw(const Piece& game) {
    if (!game.parent.empty()) return "a partida não tem pai";
    for (const auto& [field, text] : {std::pair{"nome", &game.name}, {"nota", &game.note}}) if (const std::string why = Value(*text).flaw(); !why.empty()) return std::string(field) + ": " + why;
    for (const auto& [field, value] : game.fields) {
        if (!good_field(field)) return field + ": o campo se escreve parte.campo, com minúsculas sem acento, números e _, como heroi.vida";
        if (const std::string why = value.flaw(); !why.empty()) return field + ": " + why;
    }
    return {};
}

std::string write_game(const Piece& game) {
    std::string s = "formato = " + std::to_string(Format) + "\n" + std::string(About) + "\n[partida]\n";
    if (!game.name.empty()) s += "nome = " + Value(game.name).write() + "\n";
    if (!game.note.empty()) s += "nota = " + Value(game.note).write() + "\n";
    s += "\n[dados]\n";
    for (const auto& [field, value] : game.fields) s += field + " = " + value.write() + "\n";
    return seal(s) + s;
}

// O que vem depois da linha do formato: um campo por linha, com o valor escrito como na cena. Quem escreve é programa; o que fugir disso é defeito.
//   formato 1   nome e os campos do jogo, todos juntos
//   formato 2   [partida] com nome e nota, e [dados] com os campos do jogo
static bool fill(std::string_view text, int format, int line, Piece& game, std::string& why) {
    std::string part;                                       // a [parte] em que estamos
    std::set<std::string> seen;
    const auto fail = [&](const std::string& what) { why = "linha " + std::to_string(line) + ": " + what; return false; };
    for (; !text.empty(); line++) {
        const size_t end = std::min(text.find('\n'), text.size());
        std::string_view s = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        if (s.empty() || s[0] == '#') continue;
        if (s[0] == '[') {
            part = s;
            if (format < 2 || (part != "[partida]" && part != "[dados]") || !seen.insert(part).second) return fail("não conheço a parte " + part + ", ou ela está duas vezes");
            continue;
        }
        const size_t cut = s.find(" = ");
        if (cut == s.npos) return fail("não entendi a linha: ela é campo = valor");
        const std::string field(s.substr(0, cut));
        std::string wrong;
        s.remove_prefix(cut + 3);
        const auto value = Value::read(s, wrong);
        if (!value || !s.empty()) return fail(field + ": " + (value ? "sobrou algo depois do valor" : wrong));
        if (!seen.insert(part + field).second) return fail("o campo " + field + " está duas vezes");
        const bool own = format < 2 ? field == "nome" : part == "[partida]" && (field == "nome" || field == "nota");
        const auto* words = value->as<std::string>();
        if (own && !words) return fail(field + ": é um \"texto\"");
        if (own) (field == "nome" ? game.name : game.note) = *words;
        else if ((format < 2 || part == "[dados]") && good_field(field)) game.fields.insert_or_assign(field, *value);
        else return fail("não conheço o campo " + field);
    }
    return true;
}

std::optional<Piece> read_game(std::string_view text, std::string& why, int* format) {
    constexpr std::string_view Key = "formato = ";
    const auto fail = [&](std::string what) { why = std::move(what); return std::nullopt; };
    int line = 1, found = 0;
    const bool sealed = text.starts_with("soma = ");
    if (sealed) {
        const std::string_view rest = text.substr(std::min(text.find('\n'), text.size() - 1) + 1);
        if (text.substr(0, text.size() - rest.size()) != seal(rest)) return fail("a soma não bate: o arquivo está estragado ou cortado");
        text = rest, line = 2;
    }
    const size_t end = text.starts_with(Key) ? text.find('\n') : text.npos;
    if (end != text.npos) if (const auto number = std::from_chars(text.data() + Key.size(), text.data() + end, found); number.ec != std::errc() || number.ptr != text.data() + end) found = 0;
    if (found < 1) return fail(sealed ? "linha 2: falta o formato" : "não é uma partida do Ateliê, ou perdeu o começo");
    if (format) *format = found;
    if (found > Format) return fail("foi gravada por um Ateliê mais novo do que este, que lê até o formato " + std::to_string(Format));
    if (sealed != (found >= 2)) return fail(sealed ? "o formato 1 não tinha soma" : "falta a soma: o arquivo perdeu o começo");
    Piece game;
    if (!fill(text.substr(end + 1), found, line + 1, game, why)) return std::nullopt;
    if (why = game_flaw(game); !why.empty()) return std::nullopt;  // o que se lê pode sempre ser gravado de novo
    return game;
}

// ---- o disco ----
static bool put(const std::string& path, std::string_view text) {  // só volta com tudo no disco: a troca de nome não pode valer antes dos bytes
    const int file = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0666);
    if (file < 0) return false;
    bool ok = true;
    while (ok && !text.empty()) {
        const ssize_t n = write(file, text.data(), text.size());
        if (n < 0 && errno == EINTR) continue;
        if (ok = n > 0; ok) text.remove_prefix(size_t(n));
    }
    ok = ok && fsync(file) == 0;
    return close(file) == 0 && ok;
}
static void settle(const std::string& folder) {             // a troca de nome também vai para o disco; se não der, a partida de antes continua lá
    if (const int f = open(folder.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC); f >= 0) fsync(f), close(f);
}
bool write_safely(const std::string& path, std::string_view text) {
    const std::string part = path + std::string(Part), folder = fs::path(path).parent_path().string();
    std::error_code none;
    if (!folder.empty()) fs::create_directories(folder, none);
    if (fs::is_symlink(part, none)) fs::remove(part, none);  // por um atalho, a gravação iria parar noutro arquivo
    if (!put(part, text) || rename(part.c_str(), path.c_str()) != 0) { remove(part.c_str()); return false; }
    settle(folder.empty() ? "." : folder);
    return true;
}
std::optional<std::string> read_safely(const std::string& path, std::string& why, uintmax_t most) {
    std::error_code none;                                   // tudo se confere antes de abrir
    if (!fs::is_regular_file(path, none)) { why = fs::exists(path, none) ? "não é um arquivo comum" : "não há este arquivo"; return std::nullopt; }
    const auto size = fs::file_size(path, none);
    if (none || size > most) { why = none ? "não consegui ler o arquivo" : "o arquivo é grande demais: cabem " + std::to_string(most >> 20) + " MB"; return std::nullopt; }
    const auto bytes = load_file(path);
    if (bytes.empty() && size) { why = "não consegui ler o arquivo"; return std::nullopt; }
    return std::string(bytes.begin(), bytes.end());
}
// Um arquivo do disco, se servir. Que não abre, vazio ou grande demais é defeito como outro qualquer, e não queda.
static std::optional<Piece> fetch(const std::string& file, std::string& why, int* format = nullptr) {
    std::error_code none;
    const auto size = fs::file_size(file, none);
    if (none || size > Saves::MostBytes) { why = none ? "não há o arquivo, ou não consegui ler" : "é grande demais para ser uma partida"; return std::nullopt; }
    const std::vector<uint8_t> bytes = load_file(file);
    if (!bytes.empty()) return read_game({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, why, format);
    why = "está vazio, ou não consegui ler";
    return std::nullopt;
}
static bool valid(int slot) { return slot >= Saves::Auto && slot <= Saves::Last; }

std::string Saves::path(int slot) const {
    return (root.empty() ? "" : root + "/") + (slot == Auto ? "automatico" : "espaco-" + std::to_string(slot)) + ".partida.toml";
}

bool Saves::save(int slot, const Piece& game, std::string& why) {
    why = valid(slot) ? game_flaw(game) : "os espaços vão de " + std::to_string(Auto) + ", o automático, a " + std::to_string(Last);
    if (!why.empty()) return false;
    const std::string text = write_game(game), file = path(slot), part = file + std::string(Part), before = file + std::string(Before);
    if (text.size() > MostBytes) { why = "a partida é grande demais para um arquivo"; return false; }
    std::error_code none;
    std::string old;
    fs::create_directories(root, none);
    if (!put(part, text)) { remove(part.c_str()); why = "não consegui gravar em " + file; return false; }  // o arquivo de antes fica como estava
    // Só a partida boa vira cópia de segurança: a estragada não apaga a boa de antes. Se a boa não pôde ser guardada, a nova não passa por cima dela.
    if (fetch(file, old) && rename(file.c_str(), before.c_str()) != 0) { remove(part.c_str()); why = "não consegui guardar a partida de antes em " + before; return false; }
    if (rename(part.c_str(), file.c_str()) != 0) { remove(part.c_str()); why = "não consegui trocar " + file; return false; }  // vale a cópia de segurança
    settle(root.empty() ? "." : root);
    if (slot == Auto) waited = 0;
    return true;
}

Saved Saves::load(int slot) const {
    Saved s{.slot = slot};
    if (!valid(slot)) { s.why = "não há o espaço " + std::to_string(slot); return s; }
    const std::string file = path(slot), before = file + std::string(Before);
    std::error_code none;
    std::string older;
    if (auto game = fetch(file, s.why, &s.format)) s.state = Saved::Good, s.game = std::move(*game);
    else if (auto was = fetch(before, older, &s.format)) s.state = Saved::Restored, s.game = std::move(*was);
    else if (!fs::exists(file, none) && !fs::exists(before, none)) s.format = 0, s.why = "não há partida neste espaço";
    else s.state = Saved::Broken, s.format = 0, s.why += "; a cópia de segurança: " + older;
    return s;
}

std::vector<Saved> Saves::list() const {
    std::vector<Saved> found;
    for (int slot = Auto; slot <= Last; slot++) if (Saved s = load(slot); s.state != Saved::Empty) found.push_back(std::move(s));
    return found;
}

bool Saves::erase(int slot) {
    std::error_code none;
    if (!valid(slot)) return false;
    // A cópia de segurança sai primeiro, e o que não sai para tudo: parando no meio, fica a partida inteira, e não a de antes, que voltaria como recuperada.
    for (const std::string_view tail : {Before, std::string_view(), Part}) if (fs::remove(path(slot) + std::string(tail), none); none) break;
    return load(slot).state == Saved::Empty;
}

bool Saves::due(double seconds) {
    if (!(every > 0) || !(seconds > 0)) return false;       // também quando um dos dois não é número
    waited += seconds;
    if (waited < every) return false;
    waited = 0;
    return true;
}

}  // namespace atelie
