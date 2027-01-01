// SPDX-License-Identifier: MIT
#include "atelie/language.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <set>

#include "atelie/image.h"
#include "atelie/project.h"
#include "reader.h"

namespace atelie {
namespace fs = std::filesystem;

std::optional<Language> Language::read(std::string_view text, Flaws& out) {
    const auto fields = toml::read_table(text, "idioma", Format, out);
    if (!fields) return std::nullopt;
    Language o;
    for (const auto& [field, e] : *fields) {
        const auto* words = e.value.as<std::string>();
        const auto wrong = [&](std::string what) { out.push_back({"idioma", field, std::move(what), e.line}); };
        if (field != "nome" && !good_field(field)) wrong("a chave se escreve parte.nome, com minúsculas sem acento, números e _, como menu.jogar");
        else if (!words || words->empty()) wrong("é um \"texto\"");
        else if (words->size() > 8000) wrong("o texto é longo demais: cabem 8000 bytes");
        else if (field == "nome") o.name = *words;
        else o.texts.emplace(field, *words);
    }
    if (o.name.empty() && out.empty()) out.push_back({"idioma", "nome", "falta: é como o idioma se chama nele mesmo, como \"English\""});
    return out.empty() ? std::optional(std::move(o)) : std::nullopt;
}

// O idioma pedido ou, sem ele, outro da mesma língua: "pt-PT" serve-se de "pt-BR".
static std::string_view tongue(std::string_view code) { return code.substr(0, code.find('-')); }
static const Language* closest(const std::vector<Language>& all, std::string_view code) {
    for (const Language& l : all) if (l.code == code) return &l;
    for (const Language& l : all) if (tongue(l.code) == tongue(code)) return &l;
    return nullptr;
}
void Languages::use(std::string_view wanted) {
    const Language* l = wanted.empty() ? nullptr : closest(all, wanted);
    now = l ? l->code : base;                               // sem textos do jogo não há o que trocar: as Opções ficam na língua dele
}
const std::string* Languages::look(std::string_view key) const {
    for (const std::string_view code : {std::string_view(now), std::string_view(base)}) for (const auto* list : {&all, &engine_languages()})
        if (const Language* l = closest(*list, code)) if (const auto t = l->texts.find(key); t != l->texts.end()) return &t->second;
    const auto& last = engine_languages()[0].texts;
    const auto t = last.find(key);
    return t == last.end() ? nullptr : &t->second;
}
std::string Languages::text(std::string_view key, const std::vector<std::string>& with) const {
    const std::string* found = look(key);
    if (!found) return std::string(key);
    std::string o;
    for (size_t i = 0; i < found->size(); i++) {
        const std::string& t = *found;
        const size_t which = i + 2 < t.size() && t[i] == '{' && t[i + 2] == '}' ? size_t(t[i + 1] - '1') : t.npos;
        if (which < with.size()) o += with[which], i += 2; else o += t[i];
    }
    return o;
}
std::string Languages::number(double n) const {
    std::string s = Value(n).write();
    if (const size_t dot = s.find('.'); dot != s.npos) s.replace(dot, 1, text("numero.virgula"));
    return s;
}
std::string Languages::say(std::string_view written) const {
    if (!written.starts_with('@')) return std::string(written);
    written.remove_prefix(1);
    if (written.starts_with('@')) return std::string(written);
    std::vector<std::string> parts;
    for (;;) {
        const size_t cut = written.find('|');
        parts.emplace_back(written.substr(0, cut));
        if (cut == written.npos) break;
        written.remove_prefix(cut + 1);
    }
    const std::string key = std::move(parts.front());
    parts.erase(parts.begin());
    return text(key, parts);
}

static std::set<char> blanks(const std::string& t) { std::set<char> o; for (size_t i = 0; i + 2 < t.size(); i++) if (t[i] == '{' && t[i + 1] >= '1' && t[i + 1] <= '9' && t[i + 2] == '}') o.insert(t[i + 1]); return o; }
std::vector<std::string> Languages::wrong() const {
    std::vector<std::string> out;
    if (all.empty()) return out;
    const auto from = std::find_if(all.begin(), all.end(), [&](const Language& l) { return l.code == base; });
    if (from == all.end()) return {"falta o idioma de base, " + base + ": faça idiomas/" + base + std::string(Language::Ending) + ", ou diga outro em idioma.base, no projeto.toml"};
    for (const Language& l : all) {
        const std::string file = "idiomas/" + l.code + std::string(Language::Ending) + ": ";
        const Language* ours = closest(engine_languages(), l.code);
        if (&l != &*from) {
            for (const auto& [key, t] : from->texts) {
                const auto mine = l.texts.find(key);
                if (mine == l.texts.end() && ours && ours->texts.contains(key)) continue;  // o jogo trocou um texto do Ateliê só no de base: aqui fica o do Ateliê
                if (mine == l.texts.end()) out.push_back(file + "falta " + key + ", que em " + base + " é " + Value(t).write());
                else if (blanks(mine->second) != blanks(t)) out.push_back(file + key + ": os lugares como {1} não são os mesmos de " + base + ", onde é " + Value(t).write());
            }
            for (const auto& [key, t] : l.texts) if (!from->texts.contains(key) && !engine_languages()[0].texts.contains(key)) out.push_back(file + key + " não existe em " + base);
        }
        if (ours) continue;
        size_t missing = 0;
        std::string first;
        for (const auto& [key, t] : engine_languages()[0].texts) if (!l.texts.contains(key) && !missing++) first = key;
        if (missing) out.push_back(file + "o Ateliê não traz a tela de Opções neste idioma, e faltam " + std::to_string(missing) + " textos dela, como " + first + ": a lista está em docs/opcoes-e-idiomas.md");
    }
    return out;
}

static std::string slurp(const fs::path& p) { const auto b = load_file(p.string()); return {b.begin(), b.end()}; }
std::vector<std::string> Languages::load(const std::string& project, const std::function<bool(const std::string&)>& may) {
    std::vector<std::string> names, out;
    std::error_code none;
    all.clear();
    for (const auto& f : fs::directory_iterator(fs::path(project) / "idiomas", none)) if (f.path().string().ends_with(Language::Ending)) names.push_back(f.path().filename().string());
    std::sort(names.begin(), names.end());
    for (const std::string& name : names) {
        const std::string code = name.substr(0, name.size() - Language::Ending.size());
        if (code.empty() || code.size() > 35 || std::any_of(code.begin(), code.end(), [](char c) { return c != '-' && !std::isalnum(uint8_t(c)); })) { out.push_back("idiomas/" + name + ": o arquivo tem o código do idioma, como pt-BR" + std::string(Language::Ending)); continue; }
        if (may && !may("idiomas/" + name)) continue;
        const fs::path file = fs::path(project) / "idiomas" / name;
        if (!fs::is_regular_file(file, none)) { out.push_back("idiomas/" + name + ": não é um arquivo comum"); continue; }  // de um cano, a leitura não voltaria
        if (const auto size = fs::file_size(file, none); none || size > Language::Most) { out.push_back("idiomas/" + name + ": o arquivo é grande demais: cabem " + std::to_string(Language::Most >> 20) + " MB"); continue; }
        Flaws flaws;
        auto l = Language::read(slurp(file), flaws);
        for (const Flaw& one : flaws) out.push_back("idiomas/" + name + ": " + one.say());
        if (l) l->code = code, all.push_back(std::move(*l));
    }
    return out;
}

std::string computer_language() {
    for (const char* name : {"LC_ALL", "LC_MESSAGES", "LANG"}) {  // a primeira que diz algo manda, como em todo programa
        const char* v = std::getenv(name);
        if (!v || !*v) continue;
        std::string s(v);
        s = s.substr(0, s.find_first_of(".@"));
        std::replace(s.begin(), s.end(), '_', '-');
        return s == "C" || s == "POSIX" ? "" : s;
    }
    return "";
}

// ---- a conferência ----
std::vector<std::string> language_flaws(const std::string& folder) {
    Flaws flaws;
    std::vector<std::string> out;
    const auto project = Project::load(folder, flaws);
    for (const Flaw& f : flaws) out.push_back("projeto.toml: " + f.say());
    if (!project) return out;
    Languages words;
    if (const auto b = project->fields.find("idioma.base"); b != project->fields.end()) if (const auto* t = b->second.as<std::string>()) words.base = *t;
    for (std::string& wrong : words.load(folder)) out.push_back(std::move(wrong));
    if (out.empty()) out = words.wrong();                   // com um arquivo que não abre, tudo o que está nele faltaria
    words.use("");
    // Quem pede uma chave: "@chave" nas telas e nos scripts, e texto("chave"). A que o script monta aos pedaços não dá para ver daqui.
    std::error_code none;
    std::vector<fs::path> users;
    for (auto i = fs::recursive_directory_iterator(folder, fs::directory_options::skip_permission_denied, none); !none && i != fs::end(i); i.increment(none)) if (const std::string p = i->path().string(); p.ends_with(".lua") || p.ends_with(".tela.toml")) users.push_back(i->path());
    std::sort(users.begin(), users.end());
    for (const fs::path& f : users) {
        const std::string text = slurp(f), name = fs::relative(f, folder, none).string();
        int line = 1;
        for (size_t i = 0; i < text.size(); i++) {
            if (text[i] == '\n') { line++; continue; }
            if (text[i] != '"' && text[i] != '\'') continue;
            size_t before = i, from = i + 1;
            while (before > 0 && (text[before - 1] == ' ' || text[before - 1] == '(' || text[before - 1] == '{')) before--;
            const bool asks = before != i && before >= 5 && text.compare(before - 5, 5, "texto") == 0 && f.extension() == ".lua" && (before == 5 || !(std::isalnum(uint8_t(text[before - 6])) || text[before - 6] == '_'));
            if (text[from] == '@') from++; else if (!asks) continue;
            const size_t to = std::min(text.find_first_of("\"'|\n", from), text.size());
            const std::string key = text.substr(from, to - from);
            size_t next = to + 1;
            while (next < text.size() && text[next] == ' ') next++;
            const bool pieces = to < text.size() && text[to] != '|' && text.compare(std::min(next, text.size()), 2, "..") == 0;
            if (good_field(key) && !pieces && !words.has(key)) out.push_back(name + ", linha " + std::to_string(line) + ": não há o texto " + key);
        }
    }
    return out;
}
}  // namespace atelie
