// SPDX-License-Identifier: MIT
#include "atelie/tests_desk.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

#include "atelie/log_line.h"
#include "atelie/save.h"

namespace atelie {
void TestsDesk::drop() {
    process.reset();
    if (std::error_code none; !scratch.empty()) std::filesystem::remove_all(std::exchange(scratch, {}), none);
}
void TestsDesk::start(std::vector<std::string> more) {
    drop(), file.clear(), said.clear(), trouble.clear(), heard.clear(), last = 0, explains = false, message.clear(), refused = false;
    if (program.empty()) { message = "Falta o programa testar ao lado do editor.", refused = true; return; }
    std::error_code none;
    std::string made = (std::filesystem::temp_directory_path(none) / "atelie-testes-XXXXXX").string();
    if (none || !mkdtemp(made.data())) { message = "Não consegui criar a pasta temporária dos testes.", refused = true; return; }
    scratch = made, more.insert(more.begin(), {program.string(), project.string(), "--temporaria", made});
    if (!(process = Process::start(more, message))) drop(), refused = true;
}
void TestsDesk::change(const std::filesystem::path& other) {
    if (other == project) return;
    drop(), tests.clear(), message.clear(), refused = false, last = 0, project = other;
}
void TestsDesk::look() { if (!busy()) listing = whole = true, start({"--lista"}); }
void TestsDesk::run() {
    for (Test& t : tests) t = {t.file, t.name};
    listing = false, whole = true, start({"--andamento"});
}
void TestsDesk::run(size_t which) {
    if (which >= tests.size()) return;
    Test& t = tests[which];
    t = {t.file, t.name}, listing = whole = false, start({"--andamento", "--um", t.file, t.name});
}
void TestsDesk::stop() {
    if (!busy()) return;
    drop();
    for (Test& t : tests) if (t.state == Running) t.state = Waiting;
    message = "Parado no meio: " + std::to_string(count(Right) + count(Fallen)) + " de " + std::to_string(tests.size()) + " rodaram.";
}
size_t TestsDesk::count(State s) const { return size_t(std::count_if(tests.begin(), tests.end(), [&](const Test& t) { return t.state == s; })); }

TestsDesk::Test& TestsDesk::find(const std::string& name) {
    if (heard.empty() || heard.back() != std::pair(file, name)) heard.emplace_back(file, name);
    // Os testes vêm na ordem da lista: o de agora é o último, ou o que vem depois dele.
    for (const size_t i : {last, last + 1}) if (i < tests.size() && tests[i].file == file && tests[i].name == name) return tests[last = i];
    auto i = std::find_if(tests.begin(), tests.end(), [&](const Test& t) { return t.file == file && t.name == name; });
    if (i == tests.end()) {                                 // novo: depois dos do mesmo arquivo
        while (i != tests.begin() && (i - 1)->file != file) --i;
        if (i == tests.begin()) i = tests.end();
        i = tests.insert(i, {file, name});
    }
    return last = size_t(i - tests.begin()), *i;
}
// O que `testar` diz: o arquivo sem recuo, "  roda  NOME", "  ok    NOME" ou "  CAIU  NOME" e, recuados, o motivo de quem caiu e o que o teste diz.
void TestsDesk::hear(const Process::Line& l) {
    const std::string& t = l.text;
    if (l.error) { if (!t.empty()) trouble = trouble.empty() ? t : trouble + "\n" + t; return; }
    if (t.starts_with("        ")) {
        const std::string inner = t.substr(8);
        if (!explains) { said += inner + "\n"; return; }
        Test& one = tests[last];
        LogLine place{LogLine::Error, inner.starts_with("linha ") ? one.file + ": " + inner : inner, "", 0};
        place.find_place(), one.why = inner, one.where = place.file, one.line = place.line, explains = false;
        return;
    }
    if (explains && !t.starts_with("  ") && !t.starts_with("testes/")) return;
    explains = false;
    const std::string mark = t.substr(0, std::min<size_t>(8, t.size())), name = t.size() > 8 ? t.substr(8) : "";
    if (mark == "  há   ") find(t.substr(9));               // o acento conta dois bytes
    else if (mark == "  roda  ") find(name).state = Running, said.clear();
    else if (mark == "  ok    ") { Test& one = find(name); one.state = Right, one.said = std::exchange(said, {}); }
    else if (mark == "  CAIU  ") { Test& one = find(name); one.state = Fallen, one.said = std::exchange(said, {}), explains = true; }
    else if (!t.empty() && t[0] != ' ') file = t;
}
bool TestsDesk::update() {
    if (!process) return false;
    const auto lines = process->read();
    for (const Process::Line& l : lines) hear(l);
    if (process->running()) return !lines.empty();
    return finish(), true;
}
void TestsDesk::finish() {
    const std::string how = process->ending();
    const bool crashed = how.starts_with("caiu");
    drop();
    if (whole && !crashed) std::erase_if(tests, [&](const Test& t) { return std::find(heard.begin(), heard.end(), std::pair(t.file, t.name)) == heard.end(); });  // o que já não há no projeto
    for (Test& t : tests) if (t.state == Running) t.state = Fallen, t.why = "O programa dos testes " + (how.empty() ? std::string("acabou no meio dele") : how) + ".";
    if (crashed) refused = true, message = "O programa dos testes " + how + ".";
    else if (!trouble.empty()) refused = !tests.empty() || trouble.find("não há nenhum teste") == trouble.npos, message = trouble;
    else if (listing) message.clear();
    else if (const size_t fell = count(Fallen)) refused = true, message = std::to_string(fell) + (fell == 1 ? " caiu." : " caíram.");
    else message = count(Waiting) ? "Certo." : "Todos certos.";
}
std::pair<std::string, int> TestsDesk::place(const Test& t) const {
    if (!t.where.empty()) return {t.where, t.line};
    std::string why;
    const auto text = read_safely((project / t.file).string(), why);
    const size_t at = text ? text->find(t.name) : std::string::npos;
    return {t.file, at == std::string::npos ? 1 : 1 + int(std::count(text->begin(), text->begin() + long(at), '\n'))};
}
}  // namespace atelie
