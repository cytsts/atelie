// SPDX-License-Identifier: MIT
#include "atelie/debug_desk.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstring>
#include <utility>

#include "atelie/save.h"
#include "atelie/script_debug.h"

namespace atelie {
namespace fs = std::filesystem;
using Object = Json::Object;
using List = Json::List;

static std::string text(const Json& from, std::string_view key) {
    const Json* j = from.find(key);
    const auto* t = j ? j->as<std::string>() : nullptr;
    if (!t) return "";
    size_t end = std::min(t->size(), DebugDesk::MostWords);
    while (end < t->size() && end > 0 && ((*t)[end] & 0xC0) == 0x80) end--;
    return t->substr(0, end);
}
static int whole(const Json& from, std::string_view key) { const Json* j = from.find(key); const auto* n = j ? j->as<double>() : nullptr; return n && *n == std::floor(*n) && std::fabs(*n) < 2e9 ? int(*n) : 0; }
static const List& list(const Json& from, std::string_view key) { static const List none; const Json* j = from.find(key); const auto* l = j ? j->as<List>() : nullptr; return l ? *l : none; }
static bool inside(const fs::path& p) { return !p.empty() && p.is_relative() && *p.begin() != ".." && p != "."; }

// ---- pontos de parada ----
static Object all_points(const fs::path& kept) {
    std::string why;
    const auto held = read_safely(kept.string(), why);
    const auto all = held ? Json::read(*held, why) : std::nullopt;
    const auto* found = all ? all->as<Object>() : nullptr;
    return found ? *found : Object{};
}
void DebugDesk::load() {
    points.clear();
    if (kept.empty() || project.empty()) return;
    const Object all = all_points(kept);
    const auto mine = all.find(project.string());
    const auto* files = mine == all.end() ? nullptr : mine->second.as<Object>();
    if (files) for (const auto& [name, held] : *files) if (const auto* some = held.as<Object>(); some && inside(name)) for (const auto& [number, with] : *some) {
        int n = 0;
        if (const auto [end, bad] = std::from_chars(number.data(), number.data() + number.size(), n); bad == std::errc() && end == number.data() + number.size() && n > 0) points[name][n] = with.as<std::string>() ? *with.as<std::string>() : "";
    }
}
void DebugDesk::save() {
    if (kept.empty() || project.empty()) return;
    Object all = all_points(kept), mine;                    // lido de novo: outra janela pode ter mudado os de outro projeto
    for (const auto& [name, held] : points) {
        Object some;
        for (const auto& [n, with] : held) some[std::to_string(n)] = with;
        mine[name] = std::move(some);
    }
    if (mine.empty()) all.erase(project.string()); else all[project.string()] = std::move(mine);
    std::error_code none;
    fs::create_directories(kept.parent_path(), none);
    if (!write_safely(kept.string(), Json(std::move(all)).write() + "\n")) wrong("Não deu para guardar os pontos de parada.");
}
void DebugDesk::toggle(const std::string& name, int at) {
    message.clear(), refused = false;
    auto& held = points[name];
    if (!held.erase(at)) {
        std::string why;
        const auto script = read_safely((project / name).string(), why);
        const std::vector<int> good = script ? lua_lines(*script) : std::vector<int>();
        if (const auto next = std::lower_bound(good.begin(), good.end(), at); next != good.end()) held.try_emplace(*next);
        else wrong(!script ? why : good.empty() ? "O script não se lê: há um erro de escrita nele." : "Não há código da linha " + std::to_string(at) + " em diante.");
    }
    if (held.empty()) points.erase(name);
    save(), send_points(name);
}
void DebugDesk::condition(const std::string& name, int at, const std::string& with) {
    const auto held = points.find(name);
    if (held == points.end() || !held->second.contains(at)) return;
    held->second[at] = with, save(), send_points(name);
}
void DebugDesk::send_points(const std::string& name) {
    if (now == Off) return;
    List wanted;
    if (const auto held = points.find(name); held != points.end()) for (const auto& [at, with] : held->second) {
        Object one{{"line", at}};
        if (!with.empty()) one["condition"] = with;
        wanted.emplace_back(std::move(one));
    }
    ask("setBreakpoints", {{"source", Object{{"path", (folder / name).string()}}}, {"breakpoints", std::move(wanted)}}, [this, name](const Json& body, const std::string& refusal) {
        if (!refusal.empty()) return wrong(name + ": " + refusal);
        for (const Json& one : list(body, "breakpoints")) if (const Json* ok = one.find("verified"); ok && ok->as<bool>() && !*ok->as<bool>()) wrong(name + ": " + text(one, "message"));
    });
}

// ---- a conversa ----
std::string DebugDesk::new_password() {
    unsigned char some[24];
    std::string made;
    if (getrandom(some, sizeof some, 0) != ssize_t(sizeof some)) return made;  // curta demais: o jogador recusa
    for (const unsigned char c : some) made += "0123456789abcdef"[c >> 4], made += "0123456789abcdef"[c & 15];
    return made;
}
bool DebugDesk::attach(int port, const std::string& password, const fs::path& from) {
    detach(), message.clear(), refused = false;
    std::error_code none;
    folder = fs::weakly_canonical(from, none);
    sockaddr_in at{};
    at.sin_family = AF_INET, at.sin_port = htons(uint16_t(port)), at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    line = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    const int on = 1;
    if (line < 0 || connect(line, reinterpret_cast<sockaddr*>(&at), sizeof at)) return lose(std::string("O depurador não entrou no jogo: ") + strerror(errno) + "."), false;
    setsockopt(line, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on);
    now = Running;
    ask("initialize", {{"adapterID", "atelie"}, {"linesStartAt1", true}});
    ask("attach", {{"senha", password}}, [this](const Json&, const std::string& refusal) { if (!refusal.empty()) lose("O depurador não entrou no jogo: " + refusal + "."); });
    return true;
}
void DebugDesk::detach() {
    if (line >= 0) close(std::exchange(line, -1));
    now = Off, in.clear(), out.clear(), waiting.clear(), calls.clear(), rows.clear(), inner.clear(), call = 0, when++;
}
void DebugDesk::lose(const std::string& why) { detach(), wrong(why); }
void DebugDesk::flush() {
    while (line >= 0 && !out.empty()) {
        const ssize_t n = ::send(line, out.data(), out.size(), MSG_NOSIGNAL | MSG_DONTWAIT);
        if (n > 0) out.erase(0, size_t(n)); else if (errno != EINTR) return;  // se acabou, quem percebe é a leitura
    }
}
void DebugDesk::ask(const char* command, Object with, Then then) {
    if (line < 0) return;
    const std::string body = Json(Object{{"type", "request"}, {"seq", ++sent}, {"command", command}, {"arguments", std::move(with)}}).write();
    if (then) waiting[sent] = std::move(then);
    out += "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body, flush();
}
void DebugDesk::update(const std::function<void(LogLine)>& heard) {
    if (line < 0) return;
    flush();
    bool gone = false;
    char some[1 << 16];
    for (size_t got = 0; got < MostPerFrame;) {
        const ssize_t n = recv(line, some, sizeof some, MSG_DONTWAIT);
        if (n > 0) { in.append(some, size_t(n)), got += size_t(n); continue; }
        if (n < 0 && errno == EINTR) continue;
        gone = n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK);
        break;
    }
    size_t at = 0;
    while (line >= 0) {
        const size_t end = in.find("\r\n\r\n", at);
        if (end == in.npos ? in.size() - at > MostHead : end - at > MostHead) return lose("O jogo mandou ao depurador o que ele não entende.");
        if (end == in.npos) break;
        constexpr std::string_view Name = "Content-Length: ";   // o jogador só manda este cabeçalho
        size_t size = 0;
        const char *from = in.data() + at + Name.size(), *to = in.data() + end;
        if (in.compare(at, Name.size(), Name) || end < at + Name.size()) return lose("O jogo mandou ao depurador o que ele não entende.");
        if (const auto [last, bad] = std::from_chars(from, to, size); bad != std::errc() || last != to || size > MostBody) return lose("O jogo mandou ao depurador uma mensagem grande demais.");
        if (in.size() - end - 4 < size) break;
        std::string why;
        const auto one = Json::read(std::string_view(in).substr(end + 4, size), why);
        at = end + 4 + size;
        if (!one) return lose("O jogo mandou ao depurador o que ele não entende: " + why);
        hear(*one, heard);                                  // pode acabar com a conversa, e então `in` já está vazio
    }
    if (line < 0) return;
    in.erase(0, at);
    if (gone) detach();                                     // o jogo fechou: quem diz como é o processo
}
std::string DebugDesk::ours(const Json& source) const {
    const fs::path path = fs::path(text(source, "path")).lexically_normal().lexically_relative(folder);
    return inside(path) ? path.generic_string() : "";
}
void DebugDesk::hear(const Json& m, const std::function<void(LogLine)>& heard) {
    static const Json none{Object{}};
    const Json* held = m.find("body");
    const Json& body = held ? *held : none;
    if (text(m, "type") == "response") {
        const auto one = waiting.find(whole(m, "request_seq"));
        if (one == waiting.end()) return;
        const Then then = std::move(one->second);
        waiting.erase(one);
        const Json* ok = m.find("success");
        const std::string why = text(m, "message");
        return then(body, ok && ok->as<bool>() && *ok->as<bool>() ? "" : why.empty() ? "não deu" : why);
    }
    const std::string event = text(m, "event");
    if (event == "initialized") {
        for (const auto& [name, some] : points) send_points(name);
        ask("configurationDone", {});
    } else if (event == "output") {
        const Json *data = body.find("data"), *source = body.find("source");
        const std::string kind = data ? text(*data, "tipo") : "";
        LogLine l{kind == "erro" ? LogLine::Error : kind == "dizer" ? LogLine::Said : LogLine::Warning, text(body, "output"), source ? ours(*source) : "", whole(body, "line")};
        if (l.text.ends_with('\n')) l.text.pop_back();
        if (l.file.empty()) l.line = 0, l.find_place();
        heard(std::move(l));
    } else if (event == "stopped") {
        now = Paused, stopped++, when++, call = 0, message.clear(), refused = false;
        if (text(body, "reason") == "exception") wrong("Parou no erro: " + text(body, "text"));
        ask("stackTrace", {{"threadId", 1}, {"levels", 200}}, [this, mine = when](const Json& stack, const std::string& refusal) {
            if (mine != when || !refusal.empty()) return;
            calls.clear();
            for (const Json& c : list(stack, "stackFrames")) { const Json* source = c.find("source"); calls.push_back({whole(c, "id"), text(c, "name"), source ? ours(*source) : "", whole(c, "line")}); }
            choose(0);
        });
    }
}
void DebugDesk::go(const char* how) {
    if (now == Off || (now == Paused) == !std::strcmp(how, "pause")) return;
    ask(how, {{"threadId", 1}});
    if (now == Running) return;
    now = Running, when++, calls.clear(), rows.clear(), inner.clear(), call = 0, message.clear(), refused = false;
}

// ---- as variáveis ----
void DebugDesk::choose(size_t which) {
    if (which >= calls.size()) return;
    call = which;
    if (!calls[which].file.empty()) read(calls[which].file);
    look();
}
void DebugDesk::look() {
    if (call >= calls.size()) return;
    when++;
    ask("scopes", {{"frameId", calls[call].id}}, [this, mine = when](const Json& body, const std::string& refusal) {
        if (mine != when || !refusal.empty()) return;
        inner.clear();
        for (const Json& s : list(body, "scopes")) {
            const std::string name = text(s, "name");
            inner[""].push_back({name, "", name.starts_with("Campos") ? "Campos" : name, whole(s, "variablesReference")});  // aberto numa peça, aberto em todas
        }
        for (const Row& r : inner[""]) if (is_open(r)) look_in(r.path, r.inside);
        rows.clear(), spread("", 0);
    });
}
void DebugDesk::look_in(const std::string& path, int number) {
    ask("variables", {{"variablesReference", number}}, [this, path, number, mine = when](const Json& body, const std::string& refusal) {
        if (mine != when || !refusal.empty()) return;
        std::vector<Row>& held = inner[path];
        held.clear();
        for (const Json& v : list(body, "variables")) {
            if (held.size() == MostInside) { held.push_back({"…", "e mais", path + "\n…"}); break; }
            const std::string name = text(v, "name");
            held.push_back({name, text(v, "value"), path + "\n" + name, whole(v, "variablesReference"), number});
        }
        for (const Row& r : held) if (r.inside && is_open(r)) look_in(r.path, r.inside);
        rows.clear(), spread("", 0);
    });
}
void DebugDesk::spread(const std::string& path, int depth) {
    const auto held = inner.find(path);
    if (held == inner.end() || depth > 30) return;
    for (const Row& r : held->second) {
        rows.push_back(r), rows.back().depth = depth;
        if (r.inside && is_open(r)) spread(r.path, depth + 1);
    }
}
void DebugDesk::open(size_t row) {
    if (row >= rows.size() || !rows[row].inside) return;
    const Row r = rows[row];
    if (!opened.erase(r.path)) opened.insert(r.path), look_in(r.path, r.inside);
    rows.clear(), spread("", 0);
}
void DebugDesk::set(size_t row, const std::string& value) {
    if (row >= rows.size() || !rows[row].of || now != Paused) return;
    message.clear(), refused = false;
    ask("setVariable", {{"variablesReference", rows[row].of}, {"name", rows[row].name}, {"value", value}}, [this, name = rows[row].name](const Json&, const std::string& refusal) {
        if (!refusal.empty()) return wrong(name + " não mudou: " + refusal);
        if (now == Paused) look();
    });
}

// ---- o texto ----
void DebugDesk::read(const std::string& which) {
    if (!inside(fs::path(which).lexically_normal())) return;
    std::string why;
    const auto held = read_safely(((now == Off ? project : folder) / which).string(), why);
    file = which, lines.clear();
    if (!held) return wrong(which + ": " + why);
    for (size_t at = 0; at < held->size();) {
        const size_t end = std::min(held->find('\n', at), held->size());
        std::string one;
        for (size_t i = at; i < std::min(end, at + 1000); i++) if ((*held)[i] == '\t') one += "    "; else if ((*held)[i] != '\r') one += (*held)[i];
        lines.push_back(std::move(one)), at = end + 1;
    }
}
std::vector<std::string> DebugDesk::scripts() const {
    std::vector<std::string> found;
    std::error_code bad;
    if (project.empty()) return found;
    for (fs::recursive_directory_iterator i(project, fs::directory_options::skip_permission_denied, bad), end; !bad && i != end && found.size() < MostInside; i.increment(bad)) {
        if (i->path().filename().string().starts_with('.')) { if (i->is_directory(bad)) i.disable_recursion_pending(); continue; }
        if (i->path().extension() == ".lua" && i->is_regular_file(bad)) found.push_back(i->path().lexically_relative(project).generic_string());
    }
    std::sort(found.begin(), found.end());
    return found;
}
}  // namespace atelie
