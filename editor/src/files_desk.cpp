// SPDX-License-Identifier: MIT
#include "atelie/files_desk.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <tuple>

#include "atelie/map_tree.h"
#include "atelie/save.h"

namespace atelie {
namespace fs = std::filesystem;
static std::string name_of(const std::string& file) { return file.substr(file.rfind('/') + 1); }
static std::string folder_of(const std::string& file) { const size_t cut = file.rfind('/'); return cut == file.npos ? "" : file.substr(0, cut); }
static std::string in(const std::string& folder, const std::string& name) { return folder.empty() ? name : folder + "/" + name; }
static bool under(const std::string& file, const std::string& folder) { return file.starts_with(folder + "/"); }
static std::string lower(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32); return s; }

// ---- a lixeira ----
// O arquivo de informação nasce primeiro, e só se não havia um com esse nome: é ele que reserva o lugar. https://specifications.freedesktop.org/trash-spec
static std::string into(const fs::path& bin, const fs::path& file, const std::string& told) {
    std::error_code bad;
    for (const char* part : {"files", "info"}) if (fs::create_directories(bin / part, bad); bad) return "não consegui criar a lixeira em " + bin.string() + ": " + bad.message();
    char when[32];
    const time_t now = time(nullptr);
    struct tm here = {};
    strftime(when, sizeof when, "%Y-%m-%dT%H:%M:%S", localtime_r(&now, &here));
    std::string path;
    for (const unsigned char c : told) {
        char code[4];
        if (isalnum(c) || strchr("/-_.~", c)) path += char(c); else snprintf(code, sizeof code, "%%%02X", c), path += code;
    }
    const std::string text = "[Trash Info]\nPath=" + path + "\nDeletionDate=" + when + "\n", name = file.filename().string();
    for (int n = 1; n < 10000; n++) {
        const std::string as = n == 1 ? name : name + "." + std::to_string(n);
        const fs::path info = bin / "info" / (as + ".trashinfo");
        const int out = open(info.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
        if (out < 0 && errno == EEXIST) continue;
        if (out < 0) return "não consegui escrever na lixeira: " + std::string(strerror(errno));
        const bool whole = write(out, text.data(), text.size()) == ssize_t(text.size());
        close(out);
        const fs::path to = bin / "files" / as;
        if (whole && renameat2(AT_FDCWD, file.c_str(), AT_FDCWD, to.c_str(), RENAME_NOREPLACE) == 0) return {};
        const int why = errno;
        unlink(info.c_str());
        if (whole && why == EEXIST) continue;
        return "não consegui levar para a lixeira: " + std::string(strerror(why));
    }
    return "a lixeira já tem arquivos demais com esse nome";
}
std::string to_trash(const fs::path& asked) {
    const fs::path file = asked.parent_path() / asked.filename();
    struct stat what = {}, house = {};
    if (!file.is_absolute() || file.filename().empty() || lstat(file.c_str(), &what)) return "não há este arquivo";
    const char *given = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
    const fs::path data = given && given[0] == '/' ? fs::path(given) : home && home[0] == '/' ? fs::path(home) / ".local" / "share" : fs::path();
    std::error_code bad;
    if (!data.empty() && (fs::create_directories(data, bad), !stat(data.c_str(), &house)) && house.st_dev == what.st_dev) return into(data / "Trash", file, file.string());
    // Outro disco tem a lixeira dele, na raiz: copiar para a da pessoa podia parar no meio, ou encher o disco dela.
    fs::path disk = file.parent_path();
    struct stat above = {};
    while (disk != disk.parent_path() && !stat(disk.parent_path().c_str(), &above) && above.st_dev == what.st_dev) disk = disk.parent_path();
    const std::string me = std::to_string(getuid());
    const auto mine = [&](const fs::path& bin) { struct stat s = {}; return (!mkdir(bin.c_str(), 0700) || errno == EEXIST) && !lstat(bin.c_str(), &s) && S_ISDIR(s.st_mode) && s.st_uid == getuid(); };
    struct stat shared = {};
    fs::path bin = disk / ".Trash" / me;                    // a de todos só vale com o bit que impede um de apagar o do outro
    if (lstat((disk / ".Trash").c_str(), &shared) || !S_ISDIR(shared.st_mode) || !(shared.st_mode & S_ISVTX) || !mine(bin)) bin = disk / (".Trash-" + me);
    if (!mine(bin)) return "este disco não deixa criar a lixeira dele, em " + bin.string();
    return into(bin, file, file.lexically_relative(disk).string());
}

// ---- a árvore ----
FilesDesk::Kind FilesDesk::kind_of(std::string_view file) {
    const std::string name = lower(std::string(file));
    const auto ends = [&](std::initializer_list<const char*> all) { return std::any_of(all.begin(), all.end(), [&](const char* e) { return name.ends_with(e); }); };
    if (ends({".cena.toml"})) return Kind::Scene;
    if (ends({".mapa.toml"})) return Kind::Map;
    if (ends({".fichas.toml", ".tipo.toml"}) && file.starts_with("fichas/")) return Kind::Cards;
    if (ends({".evento.toml"}) && file.starts_with("eventos/")) return Kind::Event;
    if (ends({".lua", ".toml", ".txt", ".md", ".json", ".csv", ".py", ".fsl", ".h", ".cpp"})) return Kind::Text;
    if (ends({".png", ".jpg", ".jpeg", ".ora", ".kra", ".xcf", ".svg", ".psd"})) return Kind::Picture;
    if (ends({".ogg", ".wav", ".mp3", ".flac"})) return Kind::Sound;
    return Kind::Other;
}
void FilesDesk::show(const fs::path& folder) {
    if (folder == top) return;
    top = folder, opened.clear(), seen.clear(), chosen.clear();
    if (!top.empty()) opened[""] = list(""), build();
}
FilesDesk::Listed FilesDesk::list(const std::string& folder) const {
    Listed now;
    std::error_code bad;
    now.stamp = fs::last_write_time(top / folder, bad);     // antes de ler: o que entrar no meio muda a data de novo
    now.settled = fs::file_time_type::clock::now() - now.stamp > std::chrono::seconds(2);  // duas mudanças no mesmo instante do relógio do disco têm a mesma data
    for (fs::directory_iterator i(top / folder, bad), end; !bad && i != end; i.increment(bad)) {
        std::error_code none;
        if (std::string name = i->path().filename().string(); !name.starts_with('.')) now.all.push_back({std::move(name), i->is_directory(none)});
    }
    std::sort(now.all.begin(), now.all.end(), [](const Entry& a, const Entry& b) { return std::tuple(!a.folder, lower(a.name), a.name) < std::tuple(!b.folder, lower(b.name), b.name); });
    return now;
}
void FilesDesk::build(const std::string& folder, int depth) {
    for (const Entry& e : opened.at(folder).all) {
        const std::string file = in(folder, e.name);
        const bool open = e.folder && opened.contains(file);
        seen.push_back({file, depth, e.folder ? Kind::Folder : kind_of(file), open});
        if (open) build(file, depth + 1);
    }
}
void FilesDesk::build() {
    seen.clear(), build("", 0);
    if (!std::any_of(seen.begin(), seen.end(), [&](const Row& r) { return r.file == chosen; })) chosen.clear();
}
bool FilesDesk::refresh() {
    if (top.empty()) return false;
    bool changed = false;
    for (auto i = opened.begin(); i != opened.end();) {
        std::error_code bad;
        const auto stamp = fs::last_write_time(top / i->first, bad);
        if (bad && !i->first.empty()) { i = opened.erase(i), changed = true; continue; }
        if (!bad && (stamp != i->second.stamp || !i->second.settled)) {
            Listed now = list(i->first);
            changed |= !std::equal(now.all.begin(), now.all.end(), i->second.all.begin(), i->second.all.end(), [](const Entry& a, const Entry& b) { return a.name == b.name && a.folder == b.folder; });
            i->second = std::move(now);
        }
        ++i;
    }
    if (changed) build();
    return changed;
}
void FilesDesk::turn(const std::string& folder) {
    std::error_code none;
    if (folder.empty() || top.empty()) return;
    if (opened.contains(folder)) std::erase_if(opened, [&](const auto& o) { return o.first == folder || under(o.first, folder); });
    else if (fs::is_directory(top / folder, none) && stays_in(top / folder, top)) opened[folder] = list(folder);
    build();
}
void FilesDesk::reveal(const std::string& file) {
    for (size_t cut = file.find('/'); cut != file.npos; cut = file.find('/', cut + 1)) if (const std::string folder = file.substr(0, cut); !opened.contains(folder)) turn(folder);
    for (auto& [folder, l] : opened) l.settled = false;     // o arquivo pode ter acabado de nascer
    refresh(), chosen = file, build();
}
std::string FilesDesk::find(const fs::path& asked, std::string& why) const {
    if (top.empty()) return why = "não há projeto aberto", "";
    const fs::path full = (asked.is_absolute() ? asked : top / asked).lexically_normal();
    const std::string file = full.lexically_relative(top).generic_string();
    std::error_code none;
    if (file.empty() || file == "." || file == ".." || file.starts_with("../")) return why = asked.string() + " fica fora da pasta do projeto", "";
    if (!stays_in(full, top)) return why = file + " é um atalho para fora da pasta do projeto", "";
    if (!fs::exists(full, none)) return why = "não há " + file, "";
    return file;
}

// ---- criar e mudar o nome ----
std::string FilesDesk::bad_name(std::string_view name) {
    if (name.empty()) return "escreva um nome";
    if (name.find('/') != name.npos || name.find('\\') != name.npos) return "o nome não leva barra: o arquivo fica nesta pasta";
    if (name.front() == '.') return "o nome não começa por ponto: o arquivo ficaria escondido";
    if (name.front() == ' ' || name.back() == ' ') return "o nome não começa nem acaba com espaço";
    if (name.size() > 200) return "o nome é comprido demais";
    for (const char c : name) if (static_cast<unsigned char>(c) < 32 || c == 127 || c == '"' || c == '\'') return "o nome não leva aspas nem tecla de controle";
    return {};
}
std::string_view FilesDesk::ending(New what) {
    switch (what) {
        case New::Scene2D: case New::Scene3D: return ".cena.toml";
        case New::Map: return ".mapa.toml";
        case New::Event: return ".evento.toml";
        case New::Script: return ".lua";
        case New::Text: return ".txt";
        default: return "";
    }
}
static const char* beginning(FilesDesk::New what) {         // o que já abre sem defeito
    switch (what) {
        case FilesDesk::New::Scene2D: return "[cena]\nformato = 1\ntipo = \"2d\"\n\n[camera]\nnome = \"Câmera\"\ncamera.altura = 720\nlugar.em = [0, 0]\n";
        case FilesDesk::New::Scene3D: return "[cena]\nformato = 1\ntipo = \"3d\"\n";
        case FilesDesk::New::Map: return "[mapa]\nformato = 1\n\n[camada.chao]\nordem = 0\n";
        case FilesDesk::New::Event: return "[evento]\nformato = 1\n\n[pagina.primeira]\nfaz = '''\n'''\n";
        default: return "";
    }
}
std::string FilesDesk::create(New what, const std::string& folder, const std::string& asked, std::string& made) {
    const std::string_view end = ending(what);
    std::string name = asked;
    if (std::string why = bad_name(name); !why.empty()) return why;
    if (!end.empty() && !name.ends_with(end) && !(what == New::Text && name.find('.') != name.npos)) name += end;
    const fs::path home = top / folder;
    std::error_code none;
    if (top.empty() || !stays_in(home, top)) return "a pasta fica fora do projeto";
    if (what == New::Event) fs::create_directory(home, none);  // eventos/, no primeiro
    if (!fs::is_directory(home, none)) return "não há a pasta " + folder;
    const fs::path full = home / name;
    const auto taken = [&] { return errno == EEXIST ? "já há " + in(folder, name) : "não consegui criar: " + std::string(strerror(errno)); };
    if (what == New::Folder) { if (mkdir(full.c_str(), 0777)) return taken(); }
    else {
        const int out = open(full.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
        if (out < 0) return taken();
        const std::string text = beginning(what);
        const bool whole = write(out, text.data(), text.size()) == ssize_t(text.size());
        if (close(out) || !whole) return unlink(full.c_str()), "não consegui escrever: o disco está cheio?";
    }
    made = in(folder, name), reveal(made);
    return {};
}
std::string FilesDesk::renamed(const std::string& file, const std::string& name, std::string& to) const {
    if (std::string why = bad_name(name); !why.empty()) return why;
    if (file == "projeto.toml") return "projeto.toml é o que diz que esta pasta é um projeto: ele não muda de nome";
    to = in(folder_of(file), name);
    std::error_code none;
    if (to == file) return "é o nome que ele já tem";
    if (!stays_in((top / file).parent_path(), top)) return "fica fora da pasta do projeto";
    if (fs::exists(fs::symlink_status(top / to, none))) return "já há " + to;
    const Kind before = kind_of(file), after = kind_of(to);
    if (!fs::is_directory(top / file, none) && before != after) return "o fim do nome diz o que o arquivo é: mantenha " + name_of(file).substr(std::min(name_of(file).find('.'), name_of(file).size()));
    return {};
}
// Cada lugar em que `what` aparece em `text`, e se ali ele é o caminho inteiro entre aspas. Numa pasta, o que vem depois dela também conta.
template <class One> static void each(const std::string& text, const std::string& what, bool folder, const One& one) {
    const auto part_of_name = [](char c) { return isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-' || c == '/' || c == '.' || static_cast<unsigned char>(c) >= 128; };
    for (size_t at = text.find(what); at != text.npos; at = text.find(what, at + what.size())) {
        const size_t end = at + what.size();
        const char before = at ? text[at - 1] : '\n', after = end < text.size() ? text[end] : '\n';
        if (folder ? after != '/' && part_of_name(after) : part_of_name(after) && after != '.') continue;  // outro nome, que começa igual
        if (folder ? after != '/' : after == '.' && end + 1 < text.size() && part_of_name(text[end + 1])) continue;
        if (part_of_name(before)) continue;
        one(at, (before == '"' || before == '\'') && (folder || after == before));
    }
}
std::vector<FilesDesk::Cite> FilesDesk::cites(const std::string& file) const {
    std::vector<Cite> all;
    std::error_code bad, none;
    const bool folder = fs::is_directory(top / file, none);
    const std::string name = name_of(file), stem = name.substr(0, name.find('.'));
    int looked = 0;
    for (fs::recursive_directory_iterator i(top, fs::directory_options::skip_permission_denied, bad), end; !bad && i != end && looked++ < MostLooked; i.increment(bad)) {
        if (i->path().filename().native().starts_with('.')) { i.disable_recursion_pending(); continue; }
        const std::string at = i->path().lexically_relative(top).generic_string();
        const Kind kind = kind_of(at);
        if (kind > Kind::Text || i->is_symlink(none) || !i->is_regular_file(none)) continue;  // por um atalho, trocar mexeria noutro arquivo
        std::string why;
        const auto text = read_safely(i->path().string(), why);
        if (!text) continue;
        std::map<int, bool> lines;                          // um aviso por linha; com certeza só se tudo nela é
        const auto note = [&](size_t where, bool sure) { const int line = 1 + int(std::count(text->begin(), text->begin() + ptrdiff_t(where), '\n')); const auto [l, fresh] = lines.try_emplace(line, sure); if (!fresh) l->second &= sure; };
        each(*text, file, folder, note);
        if (!folder && name != file) each(*text, name, false, [&](size_t where, bool) { note(where, false); });  // só o nome, como numa ficha de arte da mesma pasta
        if (kind_of(file) == Kind::Event) for (const char quote : {'"', '\''}) each(*text, std::string(1, quote) + stem + quote, false, [&](size_t where, bool) { note(where, false); });
        if (file.ends_with(".lua")) each(*text, file.substr(0, file.size() - 4), false, [&](size_t where, bool) { note(where, false); });
        for (const auto& [line, sure] : lines) all.push_back({at, line, sure});
    }
    // A cena e o mapa de mesmo nome andam juntos sem que um cite o outro.
    const std::string pair = kind_of(file) == Kind::Map ? scene_of_map(file) : file.starts_with("cenas/") && kind_of(file) == Kind::Scene ? "mapas/" + file.substr(6, file.size() - 16) + ".mapa.toml" : "";
    if (!pair.empty() && fs::exists(top / pair, none)) all.push_back({pair, 0, false});
    std::sort(all.begin(), all.end(), [](const Cite& a, const Cite& b) { return std::tie(a.file, a.line) < std::tie(b.file, b.line); });
    return all;
}
std::string FilesDesk::rename(const std::string& file, const std::string& to, bool also, std::string& left) {
    std::string unused, why = renamed(file, name_of(to), unused);
    if (!why.empty() || unused != to) return why.empty() ? "o arquivo só muda de nome, e não de pasta" : why;
    std::error_code none;
    const bool folder = fs::is_directory(top / file, none);
    std::vector<std::string> where;
    if (also) for (const Cite& c : cites(file)) if (c.sure && (where.empty() || where.back() != c.file)) where.push_back(c.file);
    if (renameat2(AT_FDCWD, (top / file).c_str(), AT_FDCWD, (top / to).c_str(), RENAME_NOREPLACE)) return errno == EEXIST ? "já há " + to : "não consegui mudar o nome: " + std::string(strerror(errno));
    for (std::string citing : where) {
        if (citing == file) citing = to; else if (under(citing, file)) citing = to + citing.substr(file.size());  // o que cita também mudou de lugar
        const auto text = read_safely((top / citing).string(), why);
        std::string made;
        size_t done = 0;
        if (text) each(*text, file, folder, [&](size_t at, bool sure) { if (sure) made += text->substr(done, at - done) + to, done = at + file.size(); });
        if (!text || (done && !write_safely((top / citing).string(), made + text->substr(done)))) left += (left.empty() ? "" : ", ") + citing;
    }
    std::map<std::string, Listed> moved;                    // as pastas abertas continuam abertas, com o nome novo
    for (auto& [name, l] : opened) moved[name == file || under(name, file) ? to + name.substr(file.size()) : name] = std::move(l);
    opened = std::move(moved), reveal(to);
    return {};
}
std::string FilesDesk::trash(const std::string& file) {
    std::string why;
    if (file == "projeto.toml") return "projeto.toml é o que diz que esta pasta é um projeto: ele fica";
    if (file.empty() || top.empty() || fs::path(file).lexically_normal().generic_string() != file || file.starts_with("..") || file.starts_with("/") || !stays_in((top / file).parent_path(), top)) return "fica fora da pasta do projeto";
    if (why = to_trash(top / file); !why.empty()) return why;
    std::erase_if(opened, [&](const auto& o) { return o.first == file || under(o.first, file); });
    for (auto& [folder, l] : opened) l.settled = false;
    refresh(), build();
    return {};
}
}  // namespace atelie
