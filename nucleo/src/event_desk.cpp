// SPDX-License-Identifier: MIT
#include "atelie/event_desk.h"

#include <algorithm>
#include <sstream>

#include "atelie/project.h"
#include "atelie/save.h"
#include "event_words.h"
#include "reader.h"

namespace atelie {
namespace fs = std::filesystem;
using F = EventField;
static const std::string State = std::string("eventos/") + StateFile::Name;
constexpr const char* Own = "testes/janela.eventos.toml";   // onde entra o caso que não diz arquivo

bool good_event(std::string_view name) {
    for (;;) {
        const size_t cut = name.find('/');
        if (!toml::good_id(name.substr(0, cut))) return false;
        if (cut == name.npos) return true;
        name.remove_prefix(cut + 1);
    }
}
static bool is_event(std::string_view f) { return f.starts_with("eventos/") && f.ends_with(EventFile::Ending); }
static bool is_language(std::string_view f) { return f.starts_with("idiomas/") && f.ends_with(Language::Ending); }
static std::string event_of(const std::string& file) { return file.substr(8, file.size() - 8 - EventFile::Ending.size()); }
static std::vector<std::string> split(const std::string& text) { std::vector<std::string> all; std::istringstream in(text); for (std::string l; std::getline(in, l);) all.push_back(l); return all; }
static std::string join(const std::vector<std::string>& all) { std::string o; for (const std::string& l : all) o += l + "\n"; return o; }
static size_t replace(std::string& s, const std::string& a, const std::string& b, size_t from = 0) { size_t n = 0; for (size_t i = from; (i = s.find(a, i)) != s.npos; i += b.size()) s.replace(i, a.size(), b), n++; return n; }

// ---- abrir ----
EventDesk::EventDesk(Editor& e, std::string f, std::string s, bool now, Forbids no) : folder(std::move(f)), scene(std::move(s)), editor(e), at_once(now), forbids(std::move(no)) {
    Flaws none;
    if (const auto project = Project::load(folder, none)) if (const auto b = project->fields.find("idioma.base"); b != project->fields.end()) if (const auto* code = b->second.as<std::string>()) book.languages.base = *code;
    book.folder = folder;
    if (forbids) book.may = [this](const std::string& file) { return forbids(path(file)).empty(); };
    for (const std::string& file : owned()) take(file), parse(file);
    book.compile(), book.languages.use("");
}
std::vector<std::string> EventDesk::on_disk(const std::vector<std::string>& endings, const std::string& under) const {
    std::vector<std::string> out;
    std::error_code none;
    constexpr size_t Most = 20000;                          // de arquivos olhados: uma pasta enorme não trava a janela
    size_t seen = 0;
    for (auto i = fs::recursive_directory_iterator(fs::path(folder) / under, fs::directory_options::skip_permission_denied, none); !none && i != fs::recursive_directory_iterator() && seen++ < Most; i.increment(none)) {
        const std::string name = i->path().filename().string();
        if (name.starts_with('.')) { if (i->is_directory(none)) i.disable_recursion_pending(); continue; }
        if (std::any_of(endings.begin(), endings.end(), [&](const std::string& e) { return name.ends_with(e); }) && i->is_regular_file(none)) out.push_back(fs::relative(i->path(), folder, none).generic_string());
    }
    std::sort(out.begin(), out.end());
    return out;
}
std::vector<std::string> EventDesk::files(const std::vector<std::string>& endings, const std::string& under) const {
    std::vector<std::string> out = on_disk(endings, under);
    for (const auto& [file, h] : held) {
        const auto i = std::lower_bound(out.begin(), out.end(), file);
        const bool there = i != out.end() && *i == file;
        if (there && !h.now && h.broken.empty()) out.erase(i);
        else if (!there && h.now && (under.empty() || file.starts_with(under + "/")) && std::any_of(endings.begin(), endings.end(), [&](const std::string& e) { return file.ends_with(e); })) out.insert(i, file);
    }
    return out;
}
std::vector<std::string> EventDesk::owned() const {
    std::vector<std::string> all = on_disk({std::string(EventFile::Ending)}, "eventos");
    for (const std::string& f : on_disk({std::string(Language::Ending)}, "idiomas")) if (f.find('/', 8) == f.npos) all.push_back(f);
    std::error_code none;
    if (fs::exists(path(State), none)) all.push_back(State);
    return all;
}
bool EventDesk::begun() const { const auto i = held.find(State); return i != held.end() && i->second.now; }
std::string EventDesk::take(const std::string& file) {
    Held& h = held[file];
    std::error_code none;
    std::string why;
    h.stamp = fs::last_write_time(path(file), none), h.size = none ? 0 : fs::file_size(path(file), none);
    if (!fs::exists(path(file), none)) return h.disk = h.now = std::nullopt, "";
    if (forbids && !(why = forbids(path(file))).empty()) return h.broken = why;
    const auto text = read_safely(path(file), why, uintmax_t(16) << 20);
    if (!text) return h.broken = why;
    h.disk = h.now = text;
    return "";
}
EventDesk::Text EventDesk::text(const std::string& file) const {
    if (const auto i = held.find(file); i != held.end()) return i->second.now;
    std::string why;
    if (std::error_code none; !fs::exists(path(file), none) || (forbids && !forbids(path(file)).empty())) return std::nullopt;
    return read_safely(path(file), why, uintmax_t(16) << 20);
}
void EventDesk::parse(const std::string& file) {
    const auto i = held.find(file);
    if (i == held.end()) return;
    Held& h = i->second;
    Flaws wrong;
    version++, flawed.erase(file);
    if (is_event(file)) {
        book.events.erase(event_of(file)), book.any = true;
        if (h.now) { if (auto e = EventFile::read(*h.now, wrong)) book.events.emplace(event_of(file), std::move(*e)); }
    } else if (file == State) {
        book.state = {};
        if (h.now) { book.any = true; if (auto s = StateFile::read(*h.now, wrong)) book.state = std::move(*s); }
    } else if (is_language(file)) {
        const std::string code = file.substr(8, file.size() - 8 - Language::Ending.size());
        std::erase_if(book.languages.all, [&](const Language& l) { return l.code == code; });
        if (h.now) if (auto l = Language::read(*h.now, wrong)) { l->code = code; auto& all = book.languages.all; all.insert(std::find_if(all.begin(), all.end(), [&](const Language& o) { return o.code > code; }), std::move(*l)); }
    } else if (h.now) book.at_hand[file] = *h.now; else book.at_hand.erase(file);  // um caso de teste, um script ou outra cena
    if (!h.broken.empty() && wrong.empty() && !h.now) wrong.push_back({"", "", h.broken, 0});
    h.broken = wrong.empty() ? "" : wrong[0].say();
    for (Flaw& f : wrong) if (f.file.empty()) f.file = file;
    if (!wrong.empty()) flawed[file] = std::move(wrong);
}
const Tales& EventDesk::tales() {
    if (cards_at != editor.changes()) {
        cards_at = editor.changes(), version++;
        if (!(book.cards == editor.cards())) book.cards = editor.cards();
        if (!scene.empty()) book.at_hand[scene] = editor.scene().write();
    }
    return book;
}

// ---- mudar ----
struct EventDesk::Work {
    std::map<std::string, Text> texts;                      // os que mudaram
    std::optional<StateEditor> state;
    struct One { std::string event; EventFile file; std::vector<std::string> lines; };
    std::vector<One> events;
    int at = -1;                                            // de quem são os comandos que vêm
};
const std::vector<Command>& EventDesk::commands() {
    static const std::vector<Command> all = [] {
        const Rule name{"nome", "o nome dela", Rule::Text, 1, 80}, event{"nome", "o nome do arquivo, sem o fim: minúsculas sem acento, números, - e _, como bau ou vila/bau", Rule::Text, 1, 200};
        const Rule key{"chave", "a chave, como bau.achou", Rule::Text, 3, 200};
        std::vector<Command> list{
            {"evento", "Diz de que evento são os comandos de baixo. Cria se não há, com uma página vazia.", {event, {"titulo", "como a pessoa o vê na lista", Rule::Text, 0, 200, false}, {"pagina", "o nome da primeira página, ao criar; sem isto, sempre", Rule::Text, 1, 80, false}}, {}},
            {"apagar_evento", "Apaga o arquivo de um evento.", {event}, {}},
            {"texto", "Cria ou muda um texto nos idiomas do projeto. Sem idioma, muda o de base, e entra também nos outros que ainda não o têm.", {key, {"valor", "o texto", Rule::Text, 1, 8000}, {"idioma", "o código de um só, como en", Rule::Text, 2, 40, false}}, {}},
            {"tirar_texto", "Tira um texto de todos os idiomas.", {key}, {}},
            {"caso", "Cria ou troca um caso de teste.", {{"nome", "o nome do caso", Rule::Text, 1, 80}, {"texto", "os comandos dele, como no arquivo; \\n separa dois", Rule::Text, 1, 100000}, {"arquivo", "em testes/; sem isto, o que já o tem, ou janela.eventos.toml", Rule::Text, 1, 400, false}}, {}},
            {"tirar_caso", "Tira um caso de teste.", {{"nome", "o nome do caso", Rule::Text, 1, 80}}, {}},
        };
        for (Command c : StateEditor::commands()) { if (c.name == "mudar") c.name = "estado"; list.push_back(std::move(c)); }
        return list;
    }();
    return all;
}
std::string change_language(std::string text, const std::string& key, const std::string* value) {
    std::vector<std::string> lines = split(text);
    size_t after = lines.size();
    const std::string family = key.substr(0, key.find('.') + 1);
    for (size_t i = 0; i < lines.size(); i++) {
        const size_t from = lines[i].find_first_not_of(" \t");
        if (from == std::string::npos) continue;
        const std::string_view s = std::string_view(lines[i]).substr(from);
        if (s.starts_with(family)) after = i + 1;
        if (!s.starts_with(key) || s.size() == key.size() || (s[key.size()] != ' ' && s[key.size()] != '\t' && s[key.size()] != '=')) continue;
        if (!value) return lines.erase(lines.begin() + long(i)), join(lines);
        toml::Reader r{.rest = {}, .s = s.substr(s.find('=') + 1)};
        r.space(), r.value();
        return lines[i] = key + " = " + Value(*value).write() + std::string(r.s), join(lines);  // o comentário do fim da linha fica
    }
    if (value) lines.insert(lines.begin() + long(after), key + " = " + Value(*value).write());
    return join(lines);
}
std::string EventDesk::command(Work& w, const std::string& line) {
    std::string name;
    Arguments with;
    if (std::string wrong = read_command(line, name, with); !wrong.empty()) return wrong;
    const auto known = std::find_if(commands().begin(), commands().end(), [&](const Command& c) { return c.name == name; });
    if (known == commands().end()) {
        const auto& inner = EventEditor::commands();
        if (std::none_of(inner.begin(), inner.end(), [&](const Command& c) { return c.name == name; })) return "não há o comando " + name;
        if (w.at < 0) return name + ": diga antes de que evento é, com evento nome=\"...\"";
        return w.events[size_t(w.at)].lines.push_back(line), "";
    }
    static const Editor checker;
    if (std::string wrong = checker.check(known->rules, with); !wrong.empty()) return name + ": " + wrong;
    const std::string id = only(with, "nome"), key = only(with, "chave");
    const auto now = [&](const std::string& file) -> Text { const auto i = w.texts.find(file); return i != w.texts.end() ? i->second : text(file); };
    const auto broken = [&](const std::string& file) -> std::string { const auto i = held.find(file); return i == held.end() || i->second.broken.empty() ? "" : name + ": " + file + " não abre, e por isso não se muda por aqui: " + i->second.broken; };
    if (name == "evento" || name == "apagar_evento") {
        if (!good_event(id)) return name + ": nome: é de minúsculas sem acento, números, - e _, começado por letra, como bau ou vila/bau";
        const std::string file = Tales::file_of(id);
        auto i = std::find_if(w.events.begin(), w.events.end(), [&](const Work::One& o) { return o.event == id; });
        if (name == "apagar_evento") {
            if (i != w.events.end() || !now(file)) return name + ": não há o evento " + id + (i != w.events.end() ? " antes deste pedido" : "");
            return w.texts[file] = std::nullopt, "";
        }
        if (std::string wrong = broken(file); !wrong.empty()) return wrong;
        if (i == w.events.end()) {
            EventFile e;
            if (const auto old = book.events.find(id); old != book.events.end() && !w.texts.contains(file)) e = old->second;
            else e.heading = "# SPDX-License-Identifier: MIT\n", e.pages.push_back({with.contains("pagina") ? only(with, "pagina") : "sempre", {}, {}});
            w.events.push_back({id, std::move(e), {}}), i = w.events.end() - 1;
        }
        if (with.contains("titulo")) i->file.fields.insert_or_assign("nome", only(with, "titulo"));
        return w.at = int(i - w.events.begin()), "";
    }
    if (name == "texto" || name == "tirar_texto") {
        if (!good_field(key)) return name + ": chave: se escreve parte.nome, com minúsculas sem acento, números e _, como bau.achou";
        const std::string wanted = only(with, "idioma"), words = only(with, "valor");
        std::vector<std::string> codes;
        for (const Language& l : book.languages.all) codes.push_back(l.code);
        const std::string base = book.languages.base;
        if (std::find(codes.begin(), codes.end(), base) == codes.end() && name == "texto") codes.push_back(base);
        bool any = false;
        for (const std::string& code : codes) {
            if (!wanted.empty() && code != wanted) continue;
            const std::string file = "idiomas/" + code + std::string(Language::Ending);
            if (std::string wrong = broken(file); !wrong.empty()) return wrong;
            Text t = now(file);
            if (!t) {
                std::string title = code;
                for (const Language& l : engine_languages()) if (l.code == code) title = l.name;
                t = "# SPDX-License-Identifier: MIT\n[idioma]\nformato = 1\nnome = " + Value(title).write() + "\n";
            }
            Flaws none;
            const auto read = Language::read(*t, none);
            const bool has = read && read->texts.contains(key);
            any |= has || name == "texto";
            if (name == "tirar_texto") { if (has) w.texts[file] = change_language(*t, key, nullptr); }
            else if (!has || code == base || code == wanted) w.texts[file] = change_language(*t, key, &words);
        }
        return any ? "" : name + (name == "texto" ? ": idioma: não há o idioma " + wanted + " em idiomas/" : ": não há o texto " + key);
    }
    if (name == "caso" || name == "tirar_caso") {
        std::string file = only(with, "arquivo");
        if (!toml::good_id(id)) return name + ": nome: é de minúsculas sem acento, números, - e _, começado por letra";
        if (!file.empty() && (!toml::inside(file) || !file.starts_with("testes/") || !file.ends_with(EventTests::Ending))) return name + ": arquivo: é testes/NOME" + std::string(EventTests::Ending);
        const auto where = [&](auto& lines) { return std::find(lines.begin(), lines.end(), "[caso." + id + "]"); };
        if (file.empty()) for (const std::string& f : files({std::string(EventTests::Ending)}, "testes")) if (const Text t = now(f)) if (const auto lines = split(*t); where(lines) != lines.end()) file = f;
        if (file.empty() && name == "tirar_caso") return name + ": não há o caso " + id;
        if (file.empty()) file = Own;
        std::vector<std::string> lines = split(now(file).value_or("# SPDX-License-Identifier: MIT\n[teste]\nformato = 1\n"));
        const auto begin = where(lines);
        auto at = lines.erase(begin, std::find_if(begin == lines.end() ? begin : begin + 1, lines.end(), [](const std::string& l) { return l.starts_with("[caso."); }));
        if (name == "caso") {
            std::vector<std::string> fresh{"[caso." + id + "]", "faz = '''"};
            if (at == lines.end() && !lines.empty() && !lines.back().empty()) fresh.insert(fresh.begin(), "");
            for (const std::string& l : split(only(with, "texto"))) fresh.push_back(l);
            fresh.push_back("'''");
            if (at != lines.end()) fresh.push_back("");
            lines.insert(at, fresh.begin(), fresh.end());
            Flaws wrong;
            if (!EventTests::read(join(lines), wrong)) return name + ": " + wrong.at(0).say();
        } else while (!lines.empty() && lines.back().empty()) lines.pop_back();
        const bool left = std::any_of(lines.begin(), lines.end(), [](const std::string& l) { return l.starts_with("[caso."); });
        return w.texts[file] = left ? Text(join(lines)) : std::nullopt, "";  // um arquivo de testes sem nenhum caso não abre
    }
    if (std::string wrong = broken(State); !wrong.empty()) return wrong;
    if (!w.state) { StateFile s = book.state; if (!begun()) s.heading = "# SPDX-License-Identifier: MIT\n"; w.state.emplace(std::move(s)); }
    std::string plain = line;                               // o `mudar` do estado, com o nome que ele tem aqui
    if (name == "estado") plain.replace(plain.find("estado"), 6, "mudar");
    const Answer a = w.state->run(plain);
    return a.ok ? "" : name + ": " + a.said;
}
Answer EventDesk::run(const std::vector<std::string>& lines, bool only_try, bool with_last) {
    tales();
    Work w;
    for (const std::string& l : lines) if (std::string wrong = command(w, l); !wrong.empty()) return {false, wrong};
    std::string what = lines.empty() ? "" : lines[0];
    for (Work::One& o : w.events) {
        EventEditor e(std::move(o.file));
        if (!o.lines.empty()) { if (const Answer a = e.run(o.lines); !a.ok) return {false, o.event + ": " + a.said}; if (lines.size() > 1) what = o.event + ": " + o.lines[0]; }
        else if (const Flaws wrong = e.file().flaws(); !wrong.empty()) return {false, o.event + ": " + wrong[0].say()};
        w.texts[Tales::file_of(o.event)] = e.file().write();
        if (!begun() && !w.state) w.state.emplace(StateFile{"# SPDX-License-Identifier: MIT\n", {}, {}, {}});  // o primeiro evento abre a casa
    }
    if (w.state) w.texts[State] = w.state->file().write();
    Changed changed;
    for (auto& [file, t] : w.texts) {
        Text before = text(file);
        if (before == t) continue;
        if (is_event(file) && before && t) {                // só o jeito de escrever mudou: fica como está
            Flaws none;
            const auto a = EventFile::read(*before, none), b = EventFile::read(*t, none);
            if (a && b && *a == *b) continue;
        }
        changed.emplace(file, std::pair{std::move(before), std::move(t)});
    }
    return settle(std::move(changed), what, only_try, with_last);
}
// As linhas que saem e as que entram, sem o que há de igual no começo e no fim.
static std::string difference(const std::string& file, const std::optional<std::string>& a, const std::optional<std::string>& b) {
    std::vector<std::string> was = split(a.value_or("")), is = split(b.value_or(""));
    size_t from = 0;
    while (from < was.size() && from < is.size() && was[from] == is[from]) from++;
    while (was.size() > from && is.size() > from && was.back() == is.back()) was.pop_back(), is.pop_back();
    std::string o = file + (!a ? " (novo)" : !b ? " (apagado)" : ", linha " + std::to_string(from + 1)) + "\n";
    constexpr size_t Most = 60;
    for (const auto& [all, sign] : {std::pair{&was, "- "}, std::pair{&is, "+ "}}) {
        if (!b) break;
        for (size_t i = from; i < all->size() && i < from + Most; i++) o += sign + (*all)[i] + "\n";
        if (all->size() > from + Most) o += std::string(sign) + "… mais " + std::to_string(all->size() - from - Most) + " linhas\n";
    }
    return o;
}
Answer EventDesk::settle(Changed changed, const std::string& what, bool only_try, bool with_last) {
    if (changed.empty()) return {true, "nada mudou"};
    std::string said;
    for (const auto& [file, t] : changed) {
        said += difference(file, t.first, t.second);
        if (forbids) for (const std::string& p : {path(file), path(file) + ".parte"}) if (const std::string wrong = forbids(p); !wrong.empty()) return {false, file + ": " + wrong};
        if (!at_once || only_try) continue;
        std::string why;                                    // outro programa o mudou agora: entra primeiro, e a pessoa decide de novo
        std::error_code none;
        const Text disk = fs::exists(path(file), none) ? read_safely(path(file), why, uintmax_t(16) << 20) : std::nullopt;
        if (disk != t.first) return refresh(), Answer{false, file + " mudou por fora agora mesmo: li de novo, e esta mudança não entrou"};
    }
    if (only_try) return {true, said};
    turn(changed, false);
    editor.add_step(what, [this, changed](bool back) { turn(changed, back); }, with_last);
    return {true, said};
}
bool EventDesk::write(const std::string& file, Held& h) {
    std::error_code none;
    std::string why;
    const Text disk = fs::exists(path(file), none) ? read_safely(path(file), why, uintmax_t(16) << 20) : std::nullopt;
    if (disk != h.disk && disk != h.now) return news = file + " mudou por fora, e não gravei por cima", false;
    if (!h.now) fs::remove(path(file), none);
    else if (disk != h.now && !write_safely(path(file), *h.now)) return news = "não consegui gravar " + file, false;
    h.disk = h.now, h.stamp = fs::last_write_time(path(file), none), h.size = h.now ? h.now->size() : 0;
    return true;
}
void EventDesk::turn(const Changed& changed, bool back) {
    for (const auto& [file, t] : changed) {
        if (!held.contains(file)) { std::string why; std::error_code none; Held h; if (fs::exists(path(file), none)) h.disk = read_safely(path(file), why, uintmax_t(16) << 20); held.emplace(file, h); }
        Held& h = held[file];
        h.now = back ? t.first : t.second, h.broken.clear();
        if (at_once) write(file, h);
        parse(file);
    }
    book.compile(), book.languages.use("");
}

// ---- o disco ----
bool EventDesk::refresh() {
    std::vector<std::string> all = owned();
    for (const auto& [file, h] : held) if (std::find(all.begin(), all.end(), file) == all.end()) all.push_back(file);
    Changed changed;
    std::error_code none;
    for (const std::string& file : all) {
        const auto i = held.find(file);
        const bool there = fs::exists(path(file), none);
        const auto stamp = there ? fs::last_write_time(path(file), none) : fs::file_time_type{};
        const uintmax_t size = there ? fs::file_size(path(file), none) : 0;
        if (i != held.end() && i->second.disk.has_value() == there && (!there || (i->second.stamp == stamp && i->second.size == size))) continue;
        std::string why;
        if (forbids && !forbids(path(file)).empty()) continue;
        Text disk = there ? read_safely(path(file), why, uintmax_t(16) << 20) : std::nullopt;
        if (i == held.end()) { held[file].disk = disk, held[file].stamp = stamp, held[file].size = size, changed[file] = {std::nullopt, disk}; continue; }
        Held& h = i->second;
        h.stamp = stamp, h.size = size;
        if (disk == h.disk) continue;
        if (h.now != h.disk && h.now != disk) { news = file + " mudou aqui e por fora: o daqui fica, e gravar vai recusar até um dos dois voltar atrás"; h.stamp = {}; continue; }
        changed[file] = {h.now, disk}, h.disk = disk;
    }
    if (changed.empty()) return false;
    std::string names;
    for (auto& [file, t] : changed) names += (names.empty() ? "" : ", ") + file, held[file].now = t.second, parse(file);
    book.compile(), book.languages.use("");
    news = "outro programa mudou " + names + ", e já está aqui. Desfazer traz o de antes";
    editor.add_step("o que outro programa fez em " + names, [this, changed](bool back) { turn(changed, back); });
    return true;
}
std::vector<std::string> EventDesk::unsaved() const { std::vector<std::string> all; for (const auto& [file, h] : held) if (h.now != h.disk) all.push_back(file); return all; }
Answer EventDesk::save() {
    const auto all = unsaved();
    std::string names;
    for (const std::string& file : all) {                   // primeiro se olha tudo: ou vai o que há, ou não vai nada
        std::error_code none;
        std::string why;
        if (forbids) for (const std::string& p : {path(file), path(file) + ".parte"}) if (!(why = forbids(p)).empty()) return {false, file + ": " + why};
        const Text disk = fs::exists(path(file), none) ? read_safely(path(file), why, uintmax_t(16) << 20) : std::nullopt;
        if (disk != held[file].disk && disk != held[file].now) return {false, file + " mudou por fora, e nada foi gravado: desfaça a mudança daqui, ou a de lá"};
    }
    for (const std::string& file : all) { if (!write(file, held[file])) return {false, news}; names += (names.empty() ? "" : ", ") + file; }
    return {true, names.empty() ? "não havia nada para gravar" : "gravado: " + names};
}
Answer EventDesk::begin(bool only_try) {
    std::vector<std::pair<std::string, std::string>> fresh;
    if (!begun()) fresh.emplace_back(State, StateFile{"# SPDX-License-Identifier: MIT\n", {}, {}, {}}.write());
    const std::string type = tales().item_types()[0], file = "fichas/" + type + Cards::TypeFile;
    std::error_code none;
    if (!book.cards.types.contains(type) && !fs::exists(path(file), none))
        fresh.emplace_back(file, "# SPDX-License-Identifier: MIT\n[tipo]\nformato = 1\nnome = \"Itens\"\n\n[campos.nome]\nnome = \"Nome\"\ntipo = \"texto\"\nate = 40\npadrao = \"\"\n\n[campos.sobre]\nnome = \"Sobre\"\ntipo = \"texto\"\nate = 200\npadrao = \"\"\n\n"
                                 "[campos.preco]\nnome = \"Preço\"\ntipo = \"inteiro\"\nde = 0\nate = 99999\npadrao = 10\n");
    std::string said;
    for (const auto& [f, t] : fresh) {
        if (forbids) if (const std::string wrong = forbids(path(f)); !wrong.empty()) return {false, f + ": " + wrong};
        said += f + " (novo)\n";
        if (only_try) continue;
        if (!write_safely(path(f), t)) return {false, "não consegui gravar " + f};
        if (f == State) { take(f), parse(f); continue; }
        Flaws wrong;
        if (auto c = Cards::read({{type + Cards::TypeFile, t}}, wrong)) for (auto& [id, one] : c->types) editor.add_type(std::move(one));
    }
    return {true, said.empty() ? "já está tudo pronto" : said};
}

// ---- perguntar ----
std::vector<EventUse> EventDesk::uses(std::string_view kind, std::string_view name) {
    tales();
    if (used_at != version) used = book.uses(), used_at = version;
    std::vector<EventUse> out;
    for (const EventUse& u : used) if (u.kind == kind && u.name == name) out.push_back(u);
    return out;
}
const Flaws& EventDesk::check() {
    tales();
    if (checked_at == version) return found;
    checked_at = version, found.clear();
    for (const auto& [file, all] : flawed) found.insert(found.end(), all.begin(), all.end());
    if (!book.any) return found;
    for (Flaw& f : book.check()) found.push_back(std::move(f));
    return found;
}
static bool does(const EventTests::Case& c, const std::string& event) { return event.empty() || std::any_of(c.lines.begin(), c.lines.end(), [&](const EventLine& l) { return l.name == "agir" && only(l.with, "evento") == event; }); }
std::vector<std::string> EventDesk::tests(const std::string& event) {
    std::vector<std::string> out;
    for (const std::string& f : files({std::string(EventTests::Ending)}, "testes")) {
        Flaws wrong;
        if (const auto t = EventTests::read(text(f).value_or(""), wrong)) { for (const auto& c : t->cases) if (does(c, event)) out.push_back(f + ": " + c.name); }
        else out.push_back(f + ": não abre: " + wrong.at(0).say());
    }
    return out;
}
EventReport EventDesk::test(const std::string& event, std::string& said) {
    tales();
    EventReport all;
    for (const std::string& f : files({std::string(EventTests::Ending)}, "testes")) {
        const EventReport one = run_event_tests(book, f, text(f).value_or(""), [&](const EventTests::Case& c) { return does(c, event); }, [&](const std::string& s) { said += s + "\n"; });
        all.ran += one.ran, all.fell += one.fell;
    }
    return all;
}

// ---- trocar um nome ----
static Value renamed(const Value& v, const std::string& from, const std::string& to) {
    if (const auto* t = v.as<std::string>()) return *t == from ? Value(to) : v;
    if (const auto* l = v.as<Value::Texts>()) { Value::Texts all = *l; std::replace(all.begin(), all.end(), from, to); return all; }
    return v;
}
static Value renamed(const F& f, const Value& v, F::Points points, const std::string& from, const std::string& to) {
    if (!own_value(f, v).empty()) return v;
    if (f.points == points || (points == F::Variable && f.points == F::Amount)) return renamed(v, from, to);
    if (points == F::Variable && f.points == F::Words) if (const auto* t = v.as<std::string>()) { std::string s = *t; replace(s, "{v." + from + "}", "{v." + to + "}"); return s; }
    return v;
}
static void rename_in(Arguments& with, const std::vector<F>& rules, F::Points points, const std::string& from, const std::string& to) { for (const F& f : rules) if (const auto i = with.find(f.name); i != with.end()) i->second = renamed(f, i->second, points, from, to); }
static void rename_in(EventLine& l, F::Points points, const std::string& from, const std::string& to) {
    if (const EventCommand* c = event_command(l.name)) { rename_in(l.with, c->rules, points, from, to); if (c->conditions || c->test) rename_in(l.with, event_conditions(), points, from, to); }
}
Answer EventDesk::rename(const std::string& kind, const std::string& from, const std::string& to, bool only_try) {
    tales();
    static const std::map<std::string, F::Points> Kinds{{"chave", F::Switch}, {"variavel", F::Variable}, {"evento", F::Event}};
    const auto k = Kinds.find(kind);
    if (k == Kinds.end()) return {false, "o que troca de nome é chave, variavel ou evento"};
    const F::Points points = k->second;
    if (from == to) return {true, "nada mudou"};
    if (points == F::Event ? !good_event(to) : !toml::good_id(to)) return {false, to + ": o nome é de minúsculas sem acento, números, - e _, começado por letra"};
    for (const auto& [file, h] : held) if (!h.broken.empty()) return {false, file + " não abre, e pode usar este nome: conserte-o antes. " + h.broken};
    const auto there = [&](const std::string& n) { return points == F::Switch ? book.state.switches.contains(n) : points == F::Variable ? book.state.variables.contains(n) : book.events.contains(n); };
    const char* const the = points == F::Event ? "o evento " : points == F::Switch ? "a chave " : "a variável ";
    if (!there(from)) return {false, std::string("não há ") + the + from};
    if (there(to)) return {false, std::string("já há ") + the + to};
    const auto all = uses(kind, from);
    std::map<std::string, Text> texts;
    for (const auto& [name, e] : book.events) {             // pelos campos, e não pelo texto: outro nome igual não muda junto
        EventFile next = e;
        rename_in(next.fields, {[] { F f; f.name = "quem", f.points = F::Words; return f; }()}, points, from, to);
        for (EventPage& p : next.pages) { rename_in(p.fields, event_conditions(), points, from, to); for (EventLine& l : p.lines) rename_in(l, points, from, to); }
        const bool itself = points == F::Event && name == from;
        if (itself) texts[Tales::file_of(from)] = std::nullopt;
        if (itself || !(next == e)) texts[Tales::file_of(itself ? to : name)] = next.write();
    }
    StateFile state = book.state;
    if (points == F::Switch || points == F::Variable) { auto& list = points == F::Switch ? state.switches : state.variables; auto node = list.extract(from); node.key() = to, list.insert(std::move(node)); }
    rename_in(state.fields, StateFile::rules(), points, from, to);
    if (!(state == book.state)) texts[State] = state.write();
    if (points == F::Variable) for (const Language& l : book.languages.all) { const std::string file = "idiomas/" + l.code + std::string(Language::Ending); std::string t = text(file).value_or(""); if (replace(t, "{v." + from + "}", "{v." + to + "}")) texts[file] = t; }
    std::vector<std::string> scene_lines;
    const std::string was = Value(from).write(), is = Value(to).write();
    std::map<std::string, std::vector<std::string>> split_files;
    for (const EventUse& u : all) {                         // os outros, na linha em que cada um está
        if (u.file.starts_with("eventos/") || u.file.starts_with("idiomas/")) continue;
        if (!scene.empty() && u.file == scene) { scene_lines.push_back("mudar peca=" + Value(u.page).write() + " campo=" + Value(u.command).write() + " valor=" + is); continue; }
        if (!u.line) continue;
        auto& lines = split_files.try_emplace(u.file, split(text(u.file).value_or(""))).first->second;
        if (size_t(u.line) > lines.size()) continue;
        std::string& l = lines[size_t(u.line) - 1];
        if (u.file.ends_with(EventTests::Ending)) {
            std::string why;
            if (auto read = EventLine::read(l, why)) { const std::string before = read->write(); rename_in(*read, points, from, to); if (const std::string after = read->write(); after != before) l = l.substr(0, std::min(l.find_first_not_of(" \t"), l.size())) + after; }
        } else if (u.file.ends_with(".lua")) {
            for (size_t i = l.find(u.command); i != l.npos; i = l.find(u.command, i + 1)) {  // só o que vem logo depois do nome da função
                size_t q = i + u.command.size();
                while (q < l.size() && (l[q] == ' ' || l[q] == '(' || l[q] == '{')) q++;
                if (q < l.size() && (l[q] == '"' || l[q] == '\'') && l.compare(q + 1, from.size(), from) == 0 && q + 1 + from.size() < l.size() && l[q + 1 + from.size()] == l[q]) l.replace(q + 1, from.size(), to);
            }
        } else replace(l, was, is);
    }
    for (auto& [file, lines] : split_files) texts[file] = join(lines);
    Changed changed;
    for (auto& [file, t] : texts) if (Text before = text(file); before != t) changed.emplace(file, std::pair{std::move(before), std::move(t)});
    std::string said;
    std::sort(scene_lines.begin(), scene_lines.end()), scene_lines.erase(std::unique(scene_lines.begin(), scene_lines.end()), scene_lines.end());
    if (only_try) { for (const std::string& l : scene_lines) said += scene + ": " + l + "\n"; }
    else if (!scene_lines.empty()) { if (const Answer a = editor.run(scene_lines); !a.ok) return {false, scene + ": " + a.said}; said = scene + ": " + std::to_string(scene_lines.size()) + (scene_lines.size() == 1 ? " peça\n" : " peças\n"); }
    const Answer a = settle(std::move(changed), "trocar o nome de " + from + " para " + to, only_try, !scene_lines.empty());
    if (!a.ok) { if (!scene_lines.empty() && !only_try) editor.undo(); return a; }
    said += a.said;
    if (!only_try) if (const auto left = uses(kind, from); !left.empty()) said += "ainda usam " + from + ", e não deu para mudar por aqui: " + left[0].where() + (left.size() > 1 ? " e mais " + std::to_string(left.size() - 1) : "") + "\n";
    return {true, said};
}
}  // namespace atelie
