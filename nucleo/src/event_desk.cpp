// SPDX-License-Identifier: MIT
#include "atelie/event_desk.h"

#include <algorithm>
#include <sstream>
#include <tuple>

#include "atelie/project.h"
#include "atelie/save.h"
#include "event_words.h"
#include "reader.h"

namespace atelie {
namespace fs = std::filesystem;
using F = EventField;
static const std::string State = std::string("eventos/") + StateFile::Name;
static const std::string Waiting = "AINDA SÓ AQUI, e tento de novo na próxima mudança, ao gravar e ao fechar: ";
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
    book.compile(), book.languages.use(""), around = look_around();
}
// Cada arquivo e pasta do projeto, sem entrar no que começa por ponto. `one` recebe também o nome, sem a pasta.
template <class One> void EventDesk::walk(const std::string& under, const One& one) const {
    constexpr size_t Most = 20000;                          // de arquivos olhados: uma pasta enorme não trava a janela
    std::error_code none;
    size_t seen = 0;
    const fs::recursive_directory_iterator end;
    for (fs::recursive_directory_iterator i(fs::path(folder) / under, fs::directory_options::skip_permission_denied, none); !none && i != end && seen++ < Most; i.increment(none)) {
        const std::string& path = i->path().native();
        const std::string name = path.substr(path.rfind('/') + 1);
        if (!name.starts_with('.')) one(*i, name); else if (i->is_directory(none)) i.disable_recursion_pending();
    }
}
std::vector<std::string> EventDesk::on_disk(const std::vector<std::string>& endings, const std::string& under) const {
    std::vector<std::string> out;
    walk(under, [&](const fs::directory_entry& e, const std::string& name) {
        std::error_code none;
        if (std::any_of(endings.begin(), endings.end(), [&](const std::string& end) { return name.ends_with(end); }) && e.is_regular_file(none)) out.push_back(e.path().lexically_relative(folder).generic_string());
    });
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
// O arquivo como está no disco agora. Sem texto e com motivo: há um, e não deu para ler; quem ia gravar não grava por cima.
EventDesk::OnFile EventDesk::read(const std::string& file) const {
    std::error_code none;
    OnFile now;
    if (!fs::exists(fs::symlink_status(path(file), none))) return now;
    if (forbids) now.why = forbids(path(file));
    if (now.why.empty()) now.text = read_safely(path(file), now.why, uintmax_t(16) << 20);
    if (!now.text && now.why.empty()) now.why = "não consegui ler o arquivo";
    return now;
}
static std::pair<fs::file_time_type, uintmax_t> stamp_of(const std::string& path) {
    std::error_code none;
    const auto when = fs::last_write_time(path, none);
    const auto size = none ? 0 : fs::file_size(path, none);
    return none ? std::pair{fs::file_time_type{}, uintmax_t(0)} : std::pair{when, size};
}
std::string EventDesk::take(const std::string& file) {
    Held& h = held[file];
    std::tie(h.stamp, h.size) = stamp_of(path(file));
    OnFile now = read(file);
    if (!now.why.empty()) return h.broken = now.why;
    return h.disk = h.now = std::move(now.text), "";
}
EventDesk::Text EventDesk::text(const std::string& file) const { const auto i = held.find(file); return i != held.end() ? i->second.now : read(file).text; }
// O que os eventos só apontam, e não se guarda aqui: cenas, scripts, testes e telas, com a data e o tamanho; sons e imagens, só o nome.
size_t EventDesk::look_around() const {
    static const std::vector<std::string> Read{".cena.toml", ".lua", std::string(EventTests::Ending), ".tela.toml"}, Named{".ogg", ".wav", ".mp3", ".flac", ".png", ".jpg", ".webp"};
    size_t sum = 0;
    const auto mix = [](size_t a, size_t b) { return a ^ (b + 0x9e3779b97f4a7c15u + (a << 6) + (a >> 2)); };
    walk("", [&](const fs::directory_entry& e, const std::string& name) {  // uma volta só, sem ordem: a janela a dá a cada segundo
        const auto ends = [&](const std::string& end) { return name.ends_with(end); };
        const bool read = std::any_of(Read.begin(), Read.end(), ends);
        std::error_code none;
        if ((!read && std::none_of(Named.begin(), Named.end(), ends)) || !e.is_regular_file(none)) return;
        size_t one = std::hash<std::string>{}(e.path().native());
        if (read) { const auto [when, size] = stamp_of(e.path().native()); one = mix(mix(one, size_t(when.time_since_epoch().count())), size_t(size)); }
        sum += one;
    });
    return sum;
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
        auto end = begin == lines.end() ? begin : std::find_if(begin + 1, lines.end(), [](const std::string& l) { return l.starts_with("[caso."); });
        while (end != lines.end() && end != begin && (end[-1].empty() || end[-1].starts_with('#'))) --end;  // o comentário de cima do vizinho é dele
        if (name == "tirar_caso") while (end != lines.end() && end->empty()) ++end;
        auto at = lines.erase(begin, end);
        if (name == "caso") {
            std::vector<std::string> fresh{"[caso." + id + "]", "faz = '''"};
            if (at == lines.end() && !lines.empty() && !lines.back().empty()) fresh.insert(fresh.begin(), "");
            for (const std::string& l : split(only(with, "texto"))) fresh.push_back(l);
            fresh.push_back("'''");
            if (at != lines.end() && !at->empty()) fresh.push_back("");
            lines.insert(at, fresh.begin(), fresh.end());
            Flaws wrong;
            if (!EventTests::read(join(lines), wrong)) return name + ": " + wrong.at(0).say();
        } else while (!lines.empty() && lines.back().empty()) lines.pop_back();
        const auto starts = [&](auto... what) { return [=](const std::string& l) { return (l.starts_with(what) || ...); }; };
        if (std::any_of(lines.begin(), lines.end(), starts("[caso."))) return w.texts[file] = join(lines), "";
        // Um arquivo de testes sem nenhum caso não abre: o que só tem o cabeçalho sai; com algo que a pessoa escreveu, fica com ela.
        if (!std::all_of(lines.begin(), lines.end(), [&](const std::string& l) { return l.empty() || starts("# SPDX-", "[teste]", "formato")(l); })) return name + ": " + id + " é o último caso de " + file + ", que tem comentários seus, e sem nenhum caso ele sairia com eles: apague o arquivo, ou ponha outro caso antes";
        return w.texts[file] = std::nullopt, "";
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
// Por que estes não podem ir para o disco: fora da pasta, sem como ler, ou mudados por outro programa depois que se leu.
std::string EventDesk::barred(const Changed& changed) const {
    for (const auto& [file, t] : changed) {
        if (forbids) for (const std::string& p : {path(file), path(file) + ".parte"}) if (const std::string wrong = forbids(p); !wrong.empty()) return file + ": " + wrong;
        if (!at_once) continue;
        const OnFile disk = read(file);
        if (!disk.why.empty()) return file + ": " + disk.why;
        const auto h = held.find(file);                     // o que ainda espera para ser gravado não é mudança de fora
        if (disk.text != (h == held.end() ? t.first : h->second.disk)) return file + " mudou por fora agora mesmo: li de novo, e esta mudança não entrou";
    }
    return "";
}
Answer EventDesk::settle(Changed changed, const std::string& what, bool only_try, bool with_last) {
    if (changed.empty()) return {true, "nada mudou"};
    if (const std::string why = barred(changed); !why.empty()) {
        if (!only_try) { for (const auto& [file, t] : changed) if (const auto h = held.find(file); h != held.end()) h->second.stamp = {}; refresh(); }
        return {false, why};
    }
    if (!only_try) return {true, enter(changed, what, with_last)};
    std::string said;
    for (const auto& [file, t] : changed) said += difference(file, t.first, t.second);
    return {true, said};
}
std::string EventDesk::enter(const Changed& changed, const std::string& what, bool with_last) {
    std::string said;
    for (const auto& [file, t] : changed) said += difference(file, t.first, t.second);
    if (const std::string why = turn(changed, false); !why.empty()) said += Waiting + why + "\n";
    editor.add_step(what, [this, changed](bool back) { turn(changed, back); }, with_last);
    return said;
}
std::string EventDesk::write(const std::string& file, Held& h) {
    const OnFile disk = read(file);
    if (!disk.why.empty()) return file + ": " + disk.why;
    if (disk.text != h.disk && disk.text != h.now) return file + " mudou por fora, e não gravei por cima";
    std::error_code bad;
    if (disk.text == h.now) {}                              // outro já o deixou assim
    else if (h.now ? !write_safely(path(file), *h.now) : (fs::remove(path(file), bad), bool(bad))) return file + (h.now ? ": não consegui gravar" : ": não consegui apagar");
    h.disk = h.now, h.fought = false, std::tie(h.stamp, h.size) = stamp_of(path(file));
    return "";
}
// Tudo o que ainda não foi para o disco. Os que saem, só depois que os outros foram: parando no meio, sobra arquivo, e nunca falta o que se escreveu.
std::string EventDesk::flush() {
    std::string why;
    for (const bool out : {false, true}) {
        if (out && !why.empty()) break;
        for (auto& [file, h] : held) if (h.now != h.disk && !h.now == out) if (const std::string one = write(file, h); !one.empty()) why += (why.empty() ? "" : "; ") + one;
    }
    return why;
}
std::string EventDesk::turn(const Changed& changed, bool back) {
    for (const auto& [file, t] : changed) {
        const auto [i, fresh] = held.try_emplace(file);
        if (fresh) i->second.disk = read(file).text;
        i->second.now = back ? t.first : t.second, i->second.broken.clear();
        parse(file);
    }
    book.compile(), book.languages.use("");
    const std::string why = at_once ? flush() : "";
    if (!why.empty()) news = Waiting + why;
    return why;
}

// ---- o disco ----
bool EventDesk::refresh() {
    std::vector<std::string> all = owned();
    for (const auto& [file, h] : held) if (std::find(all.begin(), all.end(), file) == all.end()) all.push_back(file);
    Changed changed;
    if (const size_t now = look_around(); now != std::exchange(around, now)) version++;  // quem usa o quê, e os defeitos, se contam de novo
    for (const std::string& file : all) {
        const auto [when, size] = stamp_of(path(file));
        const auto [i, fresh] = held.try_emplace(file);
        Held& h = i->second;
        const bool there = when != fs::file_time_type{};
        if (!fresh && h.disk.has_value() == there && h.stamp == when && h.size == size) continue;
        OnFile disk = read(file);
        if (!disk.why.empty()) { if (fresh) held.erase(i); continue; }  // o que não dá para ler não é arquivo apagado
        h.stamp = when, h.size = size;
        if (h.now != h.disk && disk.text != h.disk && disk.text != h.now) {  // dos dois lados. Olha-se de novo a cada vez, porque um pode voltar atrás; e se avisa uma vez só de cada texto de lá
            if (!std::exchange(h.fought, true) || h.theirs != disk.text) news = file + " mudou aqui e por fora: o daqui fica, e gravar vai recusar até um dos dois voltar atrás";
            h.theirs = disk.text, h.stamp = {};
            continue;
        }
        h.fought = false, h.theirs.reset();
        if (disk.text == h.disk) continue;
        if (disk.text == h.now) { h.disk = disk.text; continue; }
        changed[file] = {h.now, disk.text}, h.disk = disk.text;
    }
    if (changed.empty()) return false;
    std::string names;
    for (auto& [file, t] : changed) names += (names.empty() ? "" : ", ") + file, held[file].now = t.second, parse(file);
    book.compile(), book.languages.use("");
    news = "outro programa mudou " + names + ", e já está aqui. Desfazer traz o de antes";
    editor.add_step("o que outro programa fez em " + names, [this, changed](bool back) { turn(changed, back); });
    return true;
}
std::string EventDesk::leftover() const { std::string o; for (const auto& [file, h] : held) if (h.now != h.disk) o += "==== " + file + (h.now ? "\n" + *h.now : " (apagado)\n"); return o; }
std::map<std::string, std::optional<std::string>> EventDesk::pending() const { std::map<std::string, Text> all; for (const auto& [file, h] : held) if (h.now != h.disk) all.emplace(file, h.now); return all; }
std::vector<std::string> EventDesk::unsaved() const { std::vector<std::string> all; for (const auto& [file, h] : held) if (h.now != h.disk) all.push_back(file); return all; }
Answer EventDesk::save() {
    std::string names;
    for (const auto& [file, h] : held) if (h.now != h.disk) {  // primeiro se olha tudo: ou vai o que há, ou não vai nada
        if (forbids) for (const std::string& p : {path(file), path(file) + ".parte"}) if (const std::string why = forbids(p); !why.empty()) return {false, file + ": " + why};
        const OnFile disk = read(file);
        if (!disk.why.empty()) return {false, file + ": " + disk.why};
        if (disk.text != h.disk && disk.text != h.now) return {false, file + " mudou por fora, e nada foi gravado: desfaça a mudança daqui, ou a de lá"};
        names += (names.empty() ? "" : ", ") + file;
    }
    if (const std::string why = flush(); !why.empty()) return {false, "não foi tudo para o disco, e o que falta continua aqui: " + why};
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

// ---- o que a janela e um agente pedem igual ----
std::string EventDesk::free_name(std::string_view kind, const std::string& like, const std::string& event) {
    const Tales& t = tales();
    const auto e = t.events.find(event);
    const auto taken = [&](const std::string& n) { return kind == "chave" ? t.state.switches.contains(n) : kind == "variavel" ? t.state.variables.contains(n) : kind == "evento" ? t.events.contains(n) || fs::exists(path(Tales::file_of(n))) : kind == "item" ? !t.item_type(n).empty() : kind == "texto" ? t.languages.has(n) : e != t.events.end() && e->second.find(n); };
    for (int n = kind == "pagina" ? 2 : 1;; n++) if (const std::string name = like + (n == 1 ? "" : (kind == "texto" ? "_" : "-") + std::to_string(n)); !taken(name)) return name;
}
Answer EventDesk::set_page(const std::string& event, const std::string& page, const std::string& field, const std::optional<Value>& v) {
    const auto e = tales().events.find(event);
    const EventPage* p = e == book.events.end() ? nullptr : e->second.find(page);
    if (!p) return {false, "não há mais a página " + page + " em " + event};
    if (!v && !p->fields.contains(field)) return {true, ""};
    if (const auto* n = v ? v->as<Value::Numbers>() : nullptr; v && field == "imagem.pedaco" && (!n || n->size() != 4)) return {false, "são quatro números: x, y, largura e altura, em pontos da figura"};
    const std::string start = "mudar pagina=" + Value(page).write() + " campo=";
    std::vector<std::string> lines{"evento nome=" + Value(event).write(), start + Value(field).write() + (v ? " valor=" + v->write() : "")};
    if (v && field == "variavel" && !p->fields.contains("ao_menos") && !p->fields.contains("ate") && !p->fields.contains("igual")) lines.push_back(start + "\"ao_menos\" valor=1");  // sozinha ela não compara nada
    return run(lines);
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
// O valor de uma peça que usa o nome: ele só, um de uma lista, ou {v.nome} no meio de um texto.
static Value renamed(const Value& v, F::Points points, const std::string& from, const std::string& to) {
    F words;
    words.points = F::Words, words.kind = Rule::Any;
    const Value whole = renamed(v, from, to);
    return whole == v ? renamed(words, v, points, from, to) : whole;
}
// Numa linha "campo = valor  # nota" de uma cena, só o valor. Falso se ela não é a deste campo.
static bool rename_field(std::string& line, const std::string& field, F::Points points, const std::string& from, const std::string& to) {
    const size_t start = line.find_first_not_of(" \t"), sign = line.find('=');
    if (start == line.npos || sign == line.npos || line.compare(start, field.size(), field) != 0 || line.find_first_not_of(" \t", start + field.size()) != sign) return false;
    const size_t at = line.find_first_not_of(" \t", sign + 1);
    if (at == line.npos) return false;
    std::string why;
    std::string_view rest = std::string_view(line).substr(at);
    const auto v = Value::read(rest, why);
    if (!v) return false;
    if (const Value next = renamed(*v, points, from, to); !(next == *v)) line = line.substr(0, at) + next.write() + std::string(rest);
    return true;
}
// O nome entre aspas logo depois do nome da função, fora de comentário. `minha_chave("porta")` é outra função.
static void rename_call(std::string& l, const std::string& call, const std::string& from, const std::string& to) {
    for (size_t i = l.find(call); i != l.npos; i = l.find(call, i + 1)) {
        if (l.find("--") < i) return;
        if (i && (std::isalnum(uint8_t(l[i - 1])) || l[i - 1] == '_' || l[i - 1] == '.')) continue;
        size_t q = i + call.size();
        while (q < l.size() && (l[q] == ' ' || l[q] == '(' || l[q] == '{')) q++;
        if (q > i + call.size() && q < l.size() && (l[q] == '"' || l[q] == '\'') && l.compare(q + 1, from.size(), from) == 0 && q + 1 + from.size() < l.size() && l[q + 1 + from.size()] == l[q]) l.replace(q + 1, from.size(), to);
    }
}
static void rename_in(Arguments& with, const std::vector<F>& rules, F::Points points, const std::string& from, const std::string& to) { for (const F& f : rules) if (const auto i = with.find(f.name); i != with.end()) i->second = renamed(f, i->second, points, from, to); }
static void rename_in(EventLine& l, F::Points points, const std::string& from, const std::string& to) {
    if (const EventCommand* c = event_command(l.name)) { rename_in(l.with, c->rules, points, from, to); if (c->conditions || c->test) rename_in(l.with, event_conditions(), points, from, to); }
}
static const Value* value_at(const Scene& scene, const std::string& piece, const std::string& field) {
    const auto p = scene.pieces.find(piece);
    return p != scene.pieces.end() ? p->second.find(field) : piece == "cena" ? scene.self.find(field) : nullptr;
}
bool EventDesk::known(const std::string& kind, const std::string& name) const { return kind == "chave" ? book.state.switches.contains(name) : kind == "variavel" ? book.state.variables.contains(name) : book.events.contains(name); }
std::optional<Scene> EventDesk::scene_on_disk() const {
    Flaws none;
    const OnFile disk = scene.empty() ? OnFile{} : read(scene);
    return disk.text ? Scene::read(*disk.text, none) : std::nullopt;
}
std::vector<EventUse> EventDesk::uses_on_disk(const std::string& kind, const std::string& name) {
    tales();
    OnFile disk = scene.empty() ? OnFile{} : read(scene);
    if (!disk.text) return {};
    std::swap(book.at_hand[scene], *disk.text);             // por um instante, a do disco no lugar da que está na mão
    std::vector<EventUse> all = book.uses();
    std::swap(book.at_hand[scene], *disk.text);
    std::erase_if(all, [&](const EventUse& u) { return u.file != scene || u.kind != kind || u.name != name; });
    return all;
}
const std::vector<std::string>& EventDesk::behind() {
    if (moved.empty()) return late;
    tales();
    if (const auto stamp = stamp_of(path(scene)); late_at == version && late_stamp == stamp) return late; else late_at = version, late_stamp = stamp;
    late.clear();
    if (const auto kept = scene_on_disk()) for (const auto& [where, values] : moved) {
        const Value *there = value_at(*kept, where.first, where.second), *here = value_at(editor.scene(), where.first, where.second);
        const auto old = there ? values.find(there->write()) : values.end();
        if (old == values.end() || (here && here->write() == old->first)) continue;
        // Um nome que voltou a existir é outro: se o valor daqui também veio de uma troca, a cena do disco continua para trás.
        if ((here && values.contains(here->write())) || std::any_of(old->second.begin(), old->second.end(), [&](const Name& n) { return !known(n.first, n.second); })) late.push_back(where.first + ", " + where.second + ": no disco, " + old->first + "; o de agora, " + (here ? here->write() : "nada"));
    }
    return late;
}
Answer EventDesk::rename(const std::string& kind, const std::string& from, const std::string& to, bool only_try) {
    if (!only_try) refresh();                               // o de fora entra antes, num passo dele: quem troca é o nome, e não a linha que se via
    tales();
    static const std::map<std::string, F::Points> Kinds{{"chave", F::Switch}, {"variavel", F::Variable}, {"evento", F::Event}};
    const auto k = Kinds.find(kind);
    if (k == Kinds.end()) return {false, "o que troca de nome é chave, variavel ou evento"};
    const F::Points points = k->second;
    if (from == to) return {true, "nada mudou"};
    if (points == F::Event ? !good_event(to) : !toml::good_id(to)) return {false, to + ": o nome é de minúsculas sem acento, números, - e _, começado por letra"};
    for (const auto& [file, h] : held) if (!h.broken.empty()) return {false, file + " não abre, e pode usar este nome: conserte-o antes. " + h.broken};
    const char* const the = points == F::Event ? "o evento " : points == F::Switch ? "a chave " : "a variável ";
    if (!known(kind, from)) return {false, std::string("não há ") + the + from};
    if (known(kind, to)) return {false, std::string("já há ") + the + to};
    used = book.uses(), used_at = version;                  // o disco pode ter mudado agora: a linha de cada um é a de agora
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
    struct Mark { std::pair<std::string, std::string> where; std::string value; Name name; };
    std::vector<Mark> marks;                                // para `behind`: o que a cena diz, aqui e no disco, e o que vai dizer
    if (!only_try) if (const auto kept = scene_on_disk()) for (const EventUse& u : uses_on_disk(kind, from)) if (const Value* v = value_at(*kept, u.page, u.command)) marks.push_back({{u.page, u.command}, v->write(), {kind, from}});
    std::map<std::string, std::vector<std::string>> split_files;
    for (const EventUse& u : all) {                         // os outros, na linha em que cada um está
        if (u.file.starts_with("eventos/") || u.file.starts_with("idiomas/")) continue;
        if (!scene.empty() && u.file == scene) {
            if (const Value* v = value_at(editor.scene(), u.page, u.command)) {  // o que vem de uma peça pronta não está nesta cena
                const std::string next = renamed(*v, points, from, to).write();
                scene_lines.push_back("mudar peca=" + Value(u.page).write() + " campo=" + Value(u.command).write() + " valor=" + next);
                marks.push_back({{u.page, u.command}, v->write(), {kind, from}}), marks.push_back({{u.page, u.command}, next, {kind, to}});
            }
            continue;
        }
        if (!u.line) continue;
        auto& lines = split_files.try_emplace(u.file, split(text(u.file).value_or(""))).first->second;
        if (size_t(u.line) > lines.size()) continue;
        std::string& l = lines[size_t(u.line) - 1];
        if (u.file.ends_with(EventTests::Ending)) {
            std::string why;
            if (auto read = EventLine::read(l, why)) { const std::string before = read->write(); rename_in(*read, points, from, to); if (const std::string after = read->write(); after != before) l = l.substr(0, std::min(l.find_first_not_of(" \t"), l.size())) + after; }
        } else if (u.file.ends_with(".lua")) rename_call(l, u.command, from, to);
        else rename_field(l, u.command, points, from, to);
    }
    if (closing && !marks.empty()) return {false, scene + " usa " + from + ", e ao fechar ela não se grava: o nome continua " + from + ", e a troca para " + to + " não entrou"};
    for (auto& [file, lines] : split_files) texts[file] = join(lines);
    Changed changed;
    for (auto& [file, t] : texts) if (Text before = text(file); before != t) changed.emplace(file, std::pair{std::move(before), std::move(t)});
    std::string said;
    std::sort(scene_lines.begin(), scene_lines.end()), scene_lines.erase(std::unique(scene_lines.begin(), scene_lines.end()), scene_lines.end());
    if (const std::string why = barred(changed); !why.empty() && !only_try) return settle(std::move(changed), "", false, false);  // antes de mexer na cena: recusa, e lê o de fora
    if (only_try) { for (const std::string& l : scene_lines) said += scene + ": " + l + "\n"; }
    else if (!scene_lines.empty()) {
        if (const Answer a = editor.run(scene_lines); !a.ok) return {false, scene + ": " + a.said};
        said = scene + ": " + std::to_string(scene_lines.size()) + (scene_lines.size() == 1 ? " peça" : " peças") + " da cena aberta. Grave a cena também: no disco ela ainda diz " + from + "\n";
    }
    const std::string what = "trocar o nome de " + from + " para " + to;
    if (only_try) { const Answer a = settle(std::move(changed), what, true, false); if (!a.ok) return a; said += a.said; }
    else {                                                  // daqui em diante nada se recusa: o que não couber no disco espera aqui
        said += enter(changed, what, !scene_lines.empty());
        for (Mark& m : marks) moved[m.where][m.value].insert(std::move(m.name));
        if (const auto left = uses(kind, from); !left.empty()) said += "ainda usam " + from + ", e não deu para mudar por aqui: " + left[0].where() + (left.size() > 1 ? " e mais " + std::to_string(left.size() - 1) : "") + "\n";
    }
    for (const std::string& f : files({std::string(EventTests::Ending), ".cena.toml"})) if (Flaws wrong; f != scene && !(f.ends_with(".cena.toml") ? Scene::read(text(f).value_or(""), wrong).has_value() : EventTests::read(text(f).value_or(""), wrong).has_value())) said += f + " não abre, e pode ainda usar " + from + ": " + wrong.at(0).say() + "\n";
    return {true, said};
}
}  // namespace atelie
