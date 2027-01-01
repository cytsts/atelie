// SPDX-License-Identifier: MIT
#include "atelie/debugger.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <utility>

#include "atelie/game.h"

namespace atelie {
namespace fs = std::filesystem;
using Object = Json::Object;
using List = Json::List;

struct Debugger::Line {
    explicit Line(int f) : file(f) {}
    Line(const Line&) = delete;
    Line& operator=(const Line&) = delete;
    ~Line() { close(file); }
    const int file;
    std::string in, out;
    bool over = false;                                      // acaba depois de mandar o que falta
    bool broken = false;                                    // acabou
    void flush() {
        while (!out.empty() && !broken) {
            const ssize_t n = ::send(file, out.data(), out.size(), MSG_NOSIGNAL | MSG_DONTWAIT);
            if (n > 0) out.erase(0, size_t(n)); else if (errno != EINTR) { broken = errno != EAGAIN && errno != EWOULDBLOCK; return; }
        }
    }
};

static constexpr int PieceFields = 1 << 30;                 // o número dos campos da peça, entre os de `ScriptPause::open`
static std::string text(const Json& from, std::string_view key) { const Json* j = from.find(key); const auto* t = j ? j->as<std::string>() : nullptr; return t ? *t : ""; }
static std::optional<int> whole(const Json* j) { const auto* n = j ? j->as<double>() : nullptr; return n && *n == std::floor(*n) && std::fabs(*n) < 2e9 ? std::optional(int(*n)) : std::nullopt; }
static bool yes(const Json& from, std::string_view key) { const Json* j = from.find(key); const auto* b = j ? j->as<bool>() : nullptr; return b && *b; }

Debugger::Debugger(Game& g, const std::string& f) : game(g), folder(fs::weakly_canonical(f).string()) {
    game.debugger = this;
    game.says = [this](const std::string& said) { printf("%s\n", said.c_str()), fflush(stdout), output("stdout", "dizer", said, game.place()); };
    game.warns = [this](const std::string& what, const ScriptPlace& where, bool fell) { output(fell ? "stderr" : "console", fell ? "erro" : "aviso", what, where); };
}
Debugger::~Debugger() { shut(), game.debugger = nullptr, game.says = nullptr, game.warns = nullptr; }

// ---- a porta ----
// O soquete de um jogo que acabou sem o apagar, como por Ctrl+C: é desta pessoa, e ninguém ouve nele.
static bool left_over(const sockaddr_un& at) {
    struct stat what{};
    if (lstat(at.sun_path, &what) || !S_ISSOCK(what.st_mode) || what.st_uid != geteuid()) return errno = EADDRINUSE, false;
    const int one = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    const bool dead = one >= 0 && connect(one, reinterpret_cast<const sockaddr*>(&at), sizeof at) && errno == ECONNREFUSED;
    if (one >= 0) close(one);
    return errno = EADDRINUSE, dead;
}
bool Debugger::listen(const std::string& where, std::string secret, std::string& why) {
    if (secret.size() < ShortestPassword) { why = "a senha do depurador precisa de pelo menos " + std::to_string(ShortestPassword) + " letras"; return false; }
    const auto fail = [&](const std::string& what) { why = where + ": " + what + ": " + strerror(errno); if (door >= 0) close(door); door = -1; return false; };
    int port = -1;
    if (const auto [end, bad] = std::from_chars(where.data(), where.data() + where.size(), port); bad != std::errc() || end != where.data() + where.size()) port = -1;
    if (port > 65535) { why = where + ": a porta vai de 0 a 65535"; return false; }
    if (port >= 0) {
        sockaddr_in at{};
        at.sin_family = AF_INET, at.sin_port = htons(uint16_t(port)), at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        socklen_t size = sizeof at;
        const int on = 1;
        door = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
        if (door < 0 || setsockopt(door, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on) || bind(door, reinterpret_cast<sockaddr*>(&at), sizeof at) || ::listen(door, 8) || getsockname(door, reinterpret_cast<sockaddr*>(&at), &size)) return fail("não consegui ouvir nesta porta");
        address = "127.0.0.1:" + std::to_string(ntohs(at.sin_port));
    } else {
        sockaddr_un at{};
        at.sun_family = AF_UNIX;
        if (where.empty() || where.size() >= sizeof at.sun_path) { why = where + ": o caminho do soquete vai até " + std::to_string(sizeof at.sun_path - 1) + " letras"; return false; }
        std::copy(where.begin(), where.end(), at.sun_path);
        door = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
        const mode_t before = umask(0177);                  // só quem abriu o jogo entra
        bool bound = door >= 0 && !bind(door, reinterpret_cast<sockaddr*>(&at), sizeof at);
        if (!bound && door >= 0 && errno == EADDRINUSE && left_over(at)) bound = !unlink(at.sun_path) && !bind(door, reinterpret_cast<sockaddr*>(&at), sizeof at);
        umask(before);
        if (!bound) return fail("não consegui criar o soquete");
        address = socket_file = where;
        if (::listen(door, 8)) return fail("não consegui ouvir neste soquete");
    }
    password = std::move(secret);
    return true;
}
void Debugger::shut() {
    if (door >= 0) close(door), door = -1;
    if (!socket_file.empty()) unlink(socket_file.c_str()), socket_file.clear();
    knocking.clear(), password.clear();
}
void Debugger::leave(const char* why) {
    fprintf(stderr, "Depurador: %s. O jogo segue sem ele.\n", why);
    line.reset(), live = pausing = false, points.clear();
}
void Debugger::wait() { while (!ready && (live || door >= 0)) serve(200); }

void Debugger::serve(int milliseconds) {
    if (door < 0 && !line) return;
    std::vector<pollfd> all;
    const auto add = [&](const Line& l) { all.push_back({l.file, short(POLLIN | (l.out.empty() ? 0 : POLLOUT)), 0}); };
    if (line) add(*line);
    for (const auto& k : knocking) add(*k);
    if (door >= 0) all.push_back({door, POLLIN, 0});
    if (poll(all.data(), nfds_t(all.size()), milliseconds) <= 0) return;
    const auto receive = [&](Line& l) {                     // falso: acabou
        char some[16384];
        bool gone = false;
        for (size_t got = 0; got < MostBody;) {             // o resto fica para a próxima volta: quem manda sem parar não prende o jogo
            const ssize_t n = recv(l.file, some, sizeof some, MSG_DONTWAIT);
            if (n > 0) { l.in.append(some, size_t(n)), got += size_t(n); continue; }
            if (n < 0 && errno == EINTR) continue;
            gone = n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK);
            break;
        }
        const bool fine = !l.over && read(l);
        l.flush();
        return !gone && fine && !l.broken && !(l.over && l.out.empty());
    };
    for (size_t i = 0; i < knocking.size() && !live;) {     // ao entrar um, `knocking` se esvazia
        const auto at = std::find_if(all.begin(), all.end(), [&](const pollfd& p) { return p.fd == knocking[i]->file; });
        if (!at->revents) { i++; continue; }
        Line& l = *knocking[i];
        const bool keep = receive(l);
        if (live) { if (!keep) leave("quem entrou já saiu"); return; }
        if (keep) i++; else knocking.erase(knocking.begin() + std::ptrdiff_t(i));
    }
    if (line && all[0].fd == line->file && all[0].revents && !receive(*line)) leave(line->over ? "saiu" : "a conexão acabou");
    if (door >= 0 && all.back().revents) {
        const int one = accept4(door, nullptr, nullptr, SOCK_CLOEXEC | SOCK_NONBLOCK);
        if (one < 0) return;
        const int now = 1;
        setsockopt(one, IPPROTO_TCP, TCP_NODELAY, &now, sizeof now);  // no soquete do Unix não há isto, e não faz falta
        if (knocking.size() == MostKnocking) knocking.erase(knocking.begin());
        knocking.push_back(std::make_unique<Line>(one));
    }
}

// ---- as mensagens ----
// Cada uma é "Content-Length: N", uma linha vazia e N bytes de JSON. Cabeçalho torto acaba com a conexão: não se sabe mais onde começa a seguinte. JSON torto, só com ele.
bool Debugger::read(Line& l) {
    const auto wrong = [&](const std::string& why) { send(l, {{"type", "event"}, {"event", "output"}, {"body", Object{{"category", "stderr"}, {"output", "mensagem recusada: " + why + "\n"}}}}); };
    while (!l.over) {
        const size_t end = l.in.find("\r\n\r\n");
        if (end == l.in.npos ? l.in.size() > MostHead : end > MostHead) return wrong("o cabeçalho é grande demais"), l.flush(), false;
        if (end == l.in.npos) return true;
        std::optional<size_t> size;
        for (size_t at = 0; at < end;) {
            const size_t stop = std::min(l.in.find("\r\n", at), end);
            const std::string_view one(l.in.data() + at, stop - at);
            constexpr std::string_view Name = "content-length:";
            if (one.size() > Name.size() && std::equal(Name.begin(), Name.end(), one.begin(), [](char a, char b) { return a == (b >= 'A' && b <= 'Z' ? char(b + 32) : b); })) {
                const std::string_view number = one.substr(std::min(one.find_first_not_of(' ', Name.size()), one.size()));
                size_t n = 0;
                if (const auto [last, bad] = std::from_chars(number.data(), number.data() + number.size(), n); bad == std::errc() && last == number.data() + number.size()) size = n;
            }
            at = stop + 2;
        }
        if (!size || *size > MostBody) return wrong(size ? "passa de 1 MB" : "falta Content-Length com o tamanho"), l.flush(), false;
        if (l.in.size() < end + 4 + *size) return true;
        const std::string body = l.in.substr(end + 4, *size);
        l.in.erase(0, end + 4 + *size);
        std::string why;
        const auto request = Json::read(body, why);
        if (!request) wrong("não é JSON: " + why);
        else if (text(*request, "type") != "request" || text(*request, "command").empty() || !whole(request->find("seq"))) wrong("não é um pedido com type, seq e command");
        else answer(l, *request);
    }
    return true;
}
void Debugger::send(Line& l, Object message) {
    message["seq"] = Json(++sent);
    const std::string body = Json(std::move(message)).write();
    l.out += "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body, l.flush();
    while (l.out.size() > MostWaiting && !l.broken) {       // o outro lado não lê: espera-se um pouco, e depois se desiste dele
        pollfd p{l.file, POLLOUT, 0};
        if (poll(&p, 1, 2000) <= 0) l.broken = true; else l.flush();
    }
    if (l.broken) l.out.clear(), shutdown(l.file, SHUT_RDWR);  // `serve` percebe na próxima volta
}
void Debugger::event(const char* name, Object body) { if (line) send(*line, {{"type", "event"}, {"event", name}, {"body", std::move(body)}}); }
void Debugger::answer(Line& l, const Json& request) {
    const std::string command = text(request, "command");
    const Json* with = request.find("arguments");
    Object reply{{"type", "response"}, {"request_seq", *request.find("seq")}, {"command", command}, {"success", true}};
    try { reply["body"] = obey(l, command, with ? *with : Json(Object{})); }
    catch (const Refusal& r) { reply["success"] = false, reply["message"] = r.why, reply["body"] = Object{{"error", Object{{"id", 1}, {"format", r.why}, {"showUser", true}}}}; }
    catch (const std::exception& e) { reply["success"] = false, reply["message"] = std::string("não deu: ") + e.what(); }
    send(l, std::move(reply));
    if (const auto after = std::exchange(then, nullptr)) after();
}
Json Debugger::source(const std::string& file) const { return Object{{"name", fs::path(file).filename().string()}, {"path", folder + "/" + file}}; }
std::optional<std::string> Debugger::ours(const std::string& path) const {
    std::error_code bad;
    fs::path inside = (fs::path(folder) / path).lexically_normal().lexically_relative(folder);  // um caminho inteiro toma o lugar da pasta
    // Primeiro o nome como está: na cópia que o editor abre, o arquivo é um atalho para o do projeto. Depois, para onde ele leva.
    if (inside.empty() || *inside.begin() == "..") inside = fs::weakly_canonical(fs::path(folder) / path, bad).lexically_relative(folder);
    return bad || inside.empty() || *inside.begin() == ".." || inside == "." ? std::nullopt : std::optional(inside.string());
}
void Debugger::output(const char* category, const char* kind, const std::string& said, const ScriptPlace& at) {
    if (!live) return;
    std::string clean;                                      // o que um script diz pode não ser UTF-8, e o JSON só leva isso
    for (size_t i = 0; i < said.size();) {
        size_t n = 1;
        const auto c = static_cast<unsigned char>(said[i]);
        if (c >= 0x80) { n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2; std::string why; if (!Json::read("\"" + said.substr(i, n) + "\"", why)) { clean += "?", i++; continue; } }
        clean.append(said, i, n), i += n;
    }
    Object body{{"category", category}, {"output", clean + "\n"}, {"data", Object{{"tipo", kind}}}};
    if (at.line) body["source"] = source(at.file), body["line"] = at.line - 1 + first_line;
    event("output", std::move(body));
}

// ---- parar ----
std::optional<ScriptStop> Debugger::here(std::string_view file, int at, ScriptPause& pause) {
    if (closed) return std::nullopt;                        // fecharam a janela com o jogo parado: ele vai até o fim sem parar mais
    if (pausing) return ScriptStop::Pause;
    const auto there = points.find(at);
    if (there == points.end()) return std::nullopt;
    const auto point = there->second.find(file);
    if (point == there->second.end()) return std::nullopt;
    if (point->second.empty()) return ScriptStop::Point;
    std::string why;
    const auto v = pause.run(0, point->second, why);
    if (!v) output("stderr", "erro", "a condição do ponto de parada não deu certo: " + why, {std::string(file), at});  // e para: ponto que nunca para, calado, engana
    return !v || (v->type != "nil" && v->value != "false") ? std::optional(ScriptStop::Point) : std::nullopt;
}
ScriptGo Debugger::stop(ScriptStop why, const std::string& what, ScriptPause& pause) {
    try {
        pausing = false, paused = &pause, error = what, go.reset();
        static constexpr const char* Names[] = {"breakpoint", "step", "pause", "exception"};
        Object body{{"reason", Names[int(why)]}, {"threadId", 1}, {"allThreadsStopped", true}};
        if (why == ScriptStop::Error) {
            const auto& calls = pause.calls();
            body["description"] = "O script deu erro", body["text"] = what;
            output("stderr", "erro", what, calls[0].at);
        }
        event("stopped", std::move(body));
        while (!go && live) {
            serve(10);
            if (idle && !idle()) closed = game.over = true, go = ScriptGo::On;
        }
    } catch (const std::exception& e) { fprintf(stderr, "Depurador: %s\n", e.what()); }
    paused = nullptr, error.clear();
    return go.value_or(ScriptGo::On);
}
void Debugger::finish(int code) {
    if (!live) return;
    event("exited", {{"exitCode", code}}), event("terminated");
    pollfd p{line->file, POLLOUT, 0};
    while (!line->out.empty() && !line->broken && poll(&p, 1, 1000) > 0) line->flush();
    line.reset(), live = false;
}

// ---- os pedidos ----
Json Debugger::obey(Line& l, const std::string& command, const Json& with) {
    if (command == "initialize") {
        if (const Json* from = with.find("linesStartAt1")) if (const auto* one = from->as<bool>()) first_line = *one;
        const auto filter = [](const char* id, const char* label, bool on) { return Object{{"filter", id}, {"label", label}, {"default", on}}; };
        return Object{{"supportsConfigurationDoneRequest", true}, {"supportsConditionalBreakpoints", true}, {"supportsSetVariable", true}, {"supportsEvaluateForHovers", true},
                      {"supportsExceptionInfoRequest", true}, {"supportsTerminateRequest", true}, {"supportTerminateDebuggee", true},
                      {"exceptionBreakpointFilters", List{filter("solto", "Erro que o script não segura", true), filter("seguro", "Erro que ele segura com pcall", false)}}};
    }
    if (command == "disconnect" && !live) return l.over = true, Json(Object{});
    if (!live) {
        if (command != "attach" && command != "launch") throw Refusal{"primeiro o attach, com a senha"};
        const std::string given = text(with, "senha");
        unsigned differs = given.size() != password.size();
        for (size_t i = 0; i < password.size(); i++) differs |= unsigned(password[i] ^ (i < given.size() ? given[i] : 0));  // demora o mesmo com qualquer senha errada
        if (differs) { fprintf(stderr, "Depurador: alguém tentou entrar com a senha errada.\n"), l.over = true; throw Refusal{"a senha não confere"}; }
        const auto me = std::find_if(knocking.begin(), knocking.end(), [&](const auto& k) { return k.get() == &l; });
        line = std::move(*me), knocking.erase(me), shut();
        live = true, ends_game = command == "launch", pausing = yes(with, "stopOnEntry");
        then = [this] { event("initialized"); };
        return Object{};
    }
    if (command == "attach" || command == "launch") throw Refusal{"já entrou"};
    if (command == "configurationDone") return ready = true, Json(Object{});
    if (command == "setBreakpoints") return set_points(with);
    if (command == "setExceptionBreakpoints") {
        loose_error = held_error = false;
        if (const Json* list = with.find("filters"); list && list->as<List>()) for (const Json& f : *list->as<List>()) if (const auto* name = f.as<std::string>()) loose_error |= *name == "solto", held_error |= *name == "seguro";
        return Object{};
    }
    if (command == "threads") return Object{{"threads", List{Object{{"id", 1}, {"name", "jogo"}}}}};
    if (command == "pause") { if (!paused) pausing = true; return Object{}; }
    if (command == "disconnect" || command == "terminate") {
        if (command == "terminate" || (with.find("terminateDebuggee") ? yes(with, "terminateDebuggee") : ends_game)) game.over = true;
        go = ScriptGo::On, ready = true, points.clear(), pausing = loose_error = held_error = false;
        if (command == "disconnect") l.over = true;
        return Object{};
    }
    static const std::map<std::string, ScriptGo> ways = {{"continue", ScriptGo::On}, {"stepIn", ScriptGo::In}, {"next", ScriptGo::Over}, {"stepOut", ScriptGo::Out}};
    const auto way = ways.find(command);
    if (way == ways.end() && command != "stackTrace" && command != "scopes" && command != "variables" && command != "setVariable" && command != "evaluate" && command != "exceptionInfo") throw Refusal{"não conheço " + command};
    if (!paused || go) throw Refusal{"o jogo está rodando"};
    if (way == ways.end()) return look_inside(command, with);
    go = way->second;
    return command == "continue" ? Object{{"allThreadsContinued", true}} : Object{};
}
Json Debugger::set_points(const Json& with) {
    const Json* from = with.find("source");
    const std::string path = from ? text(*from, "path") : "";
    const auto file = path.empty() ? std::nullopt : ours(path);
    std::string why = file ? "" : "este arquivo não é da pasta do projeto";
    std::vector<int> lines;
    if (file) {
        for (auto& [n, files] : points) files.erase(*file);
        std::erase_if(points, [](const auto& p) { return p.second.empty(); });
        if (const auto script = project_files(folder)(*file, why)) { lines = lua_lines(*script); if (lines.empty()) why = "o script não se lê: há um erro de escrita nele"; }
    }
    List set;
    const Json* wanted = with.find("breakpoints");
    if (wanted && wanted->as<List>()) for (const Json& one : *wanted->as<List>()) {
        const auto asked = whole(one.find("line"));
        const auto at = asked ? std::lower_bound(lines.begin(), lines.end(), *asked + 1 - first_line) : lines.end();  // numa linha sem código, para na seguinte que tem
        if (at == lines.end()) { set.emplace_back(Object{{"verified", false}, {"message", !why.empty() ? why : "não há código desta linha em diante"}}); continue; }
        points[*at].insert_or_assign(*file, text(one, "condition"));
        set.emplace_back(Object{{"verified", true}, {"line", *at - 1 + first_line}, {"source", source(*file)}});
    }
    return Object{{"breakpoints", std::move(set)}};
}
std::vector<ScriptVariable> Debugger::piece_fields() const {
    std::vector<ScriptVariable> list;
    const auto p = game.editor().piece(game.speaking());
    if (!p) return list;
    for (const auto& [name, value] : std::initializer_list<std::pair<const char*, const std::string&>>{{"nome", p->name}, {"pai", p->parent}, {"nota", p->note}}) if (!value.empty()) list.push_back({name, Value(value).write(), "string"});
    for (const auto& [name, value] : p->fields) list.push_back({name, value.write(), value.as<bool>() ? "boolean" : value.as<double>() ? "number" : value.as<std::string>() ? "string" : "table"});
    return list;
}
Json Debugger::look_inside(const std::string& command, const Json& with) {
    const auto& calls = paused->calls();
    const auto shown = [](const ScriptVariable& v, const char* value) { return Object{{"name", v.name}, {value, v.value}, {"type", v.type}, {"variablesReference", v.inside}}; };
    const auto must = [&](const std::optional<ScriptVariable>& v, const std::string& why) { if (!v) throw Refusal{why}; return *v; };
    const auto frame = [&]() -> std::optional<size_t> {
        const Json* id = with.find("frameId");
        const auto n = whole(id);
        if (id && (!n || *n < 1 || size_t(*n) > calls.size())) throw Refusal{"não há essa função na pilha"};
        return n ? std::optional(size_t(*n - 1)) : std::nullopt;
    };
    std::string why;
    if (command == "stackTrace") {
        List list;
        const int from = std::max(whole(with.find("startFrame")).value_or(0), 0), most = whole(with.find("levels")).value_or(0);
        for (size_t i = size_t(from); i < calls.size() && (most <= 0 || i < size_t(from) + size_t(most)); i++)
            list.emplace_back(Object{{"id", int(i) + 1}, {"name", calls[i].name}, {"line", calls[i].at.line - 1 + first_line}, {"column", first_line}, {"source", source(calls[i].at.file)}});
        return Object{{"stackFrames", std::move(list)}, {"totalFrames", int(calls.size())}};
    }
    if (command == "scopes") {
        const size_t call = frame().value_or(0);
        const auto scope = [](const std::string& name, int number, bool heavy) { return Object{{"name", name}, {"variablesReference", number}, {"expensive", heavy}}; };
        List list{scope("Da função", paused->part(call, ScriptPause::Locals), false), scope("De fora dela", paused->part(call, ScriptPause::Outer), false)};
        if (const std::string piece = game.speaking(); !piece.empty()) list.push_back(scope(piece == "cena" ? "Campos da cena" : "Campos da peça " + piece, PieceFields, false));
        list.push_back(scope("Do script inteiro", paused->part(call, ScriptPause::Globals), true));
        return Object{{"scopes", std::move(list)}};
    }
    if (command == "variables") {
        const int inside = whole(with.find("variablesReference")).value_or(0);
        List list;
        for (const ScriptVariable& v : inside == PieceFields ? piece_fields() : paused->open(inside)) list.emplace_back(shown(v, "value"));
        return Object{{"variables", std::move(list)}};
    }
    if (command == "setVariable") {
        const int inside = whole(with.find("variablesReference")).value_or(0);
        const std::string name = text(with, "name"), value = text(with, "value");
        if (inside != PieceFields) { const auto v = paused->set(inside, name, value, why); return shown(must(v, why), "value"); }
        const auto before = piece_fields();                 // pelo comando do próprio script, que confere e avisa como sempre
        if (std::none_of(before.begin(), before.end(), [&](const ScriptVariable& v) { return v.name == name; })) throw Refusal{"a peça não tem o campo " + name};
        if (name.find('.') == name.npos) throw Refusal{name + ": aqui só se mudam os campos"};
        must(paused->run(std::nullopt, "mudar([==[" + game.speaking() + "]==], [==[" + name + "]==], " + value + ")", why), why);
        for (const ScriptVariable& v : piece_fields()) if (v.name == name) return shown(v, "value");
        return Object{{"value", value}};
    }
    if (command == "evaluate") { const auto v = paused->run(frame().value_or(0), text(with, "expression"), why); return shown(must(v, why), "result"); }
    if (error.empty()) throw Refusal{"não parou por um erro"};
    return Object{{"exceptionId", "erro do script"}, {"description", error}, {"breakMode", "unhandled"}};
}
}  // namespace atelie
