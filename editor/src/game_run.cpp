// SPDX-License-Identifier: MIT
#include "atelie/game_run.h"

#include <charconv>
#include <cstdlib>
#include <fstream>

namespace atelie {
namespace fs = std::filesystem;

fs::path find_program(const fs::path& from, const std::string& name) {
    std::error_code none;
    for (const fs::path& one : {from / name, from / ".." / name / name, from / "../nucleo" / name}) if (fs::is_regular_file(one, none)) return one.lexically_normal();
    return {};
}

std::unique_ptr<LinkedCopy> LinkedCopy::make(const fs::path& project, const Unsaved& unsaved, std::string& why) {
    std::error_code bad;
    std::string name = (fs::temp_directory_path(bad) / "atelie-jogar-XXXXXX").string();
    if (bad || !mkdtemp(name.data())) return why = "não consegui criar a pasta temporária do jogo", nullptr;
    std::unique_ptr<LinkedCopy> made(new LinkedCopy);
    made->at = name;
    // As pastas são de verdade, porque quem procura arquivos nelas não segue atalho; o que já é atalho no projeto continua a ser um.
    for (fs::recursive_directory_iterator i(project, fs::directory_options::skip_permission_denied, bad), end; !bad && i != end; i.increment(bad)) {
        const fs::path file = i->path().lexically_relative(project);
        const bool folder = i->is_directory(bad) && !i->is_symlink(bad);
        if (file.filename().string().starts_with('.')) { if (folder) i.disable_recursion_pending(); continue; }  // o .git não é do jogo
        if (folder) fs::create_directory(made->at / file, bad);
        else if (!unsaved.contains(file.generic_string())) fs::create_symlink(i->path(), made->at / file, bad);
    }
    if (bad) return why = "não consegui montar a pasta do jogo: " + bad.message(), nullptr;
    for (const auto& [file, text] : unsaved) {
        if (!text) continue;
        const fs::path to = made->at / fs::path(file).lexically_normal();
        if (to.lexically_relative(made->at).begin()->string() == "..") return why = file + ": fica fora da pasta do projeto", nullptr;
        fs::path step = made->at;
        for (const fs::path& part : to.lexically_relative(made->at)) if (fs::is_symlink(step /= part, bad)) {  // por um atalho se gravaria no arquivo de verdade
            if (step != to) return why = file + ": a pasta " + step.filename().string() + " é um atalho. Grave antes de jogar", nullptr;
            fs::remove(step, bad);
        }
        fs::create_directories(to.parent_path(), bad);
        if (std::ofstream out(to, std::ios::binary); !(out << *text) || !out.flush()) return why = file + ": não consegui guardar a cópia para o jogo", nullptr;
    }
    return made;
}
LinkedCopy::~LinkedCopy() { std::error_code none; if (!at.empty()) fs::remove_all(at, none); }

std::unique_ptr<GameRun> GameRun::start(const Order& o, const Unsaved& unsaved, std::string& why) {
    if (o.program.empty()) return why = "Falta o programa jogador ao lado do editor.", nullptr;
    std::unique_ptr<GameRun> made(new GameRun);
    std::vector<std::string> command{o.program.string()};
    if (unsaved.empty()) command.push_back(o.project.string());  // está tudo gravado: joga-se o próprio projeto
    else {
        if (!(made->copy = LinkedCopy::make(o.project, unsaved, why))) return nullptr;
        command.insert(command.end(), {made->copy->folder().string(), "--atalhos-de", o.project.string()});
    }
    made->opened = made->copy ? made->copy->folder() : o.project, made->debugging = !o.password.empty();
    command.insert(command.end(), {"--guardar-em", o.keep.string()});
    if (made->debugging) command.insert(command.end(), {"--depurar", "0"}); else command.push_back("--registro");
    if (!o.scene.empty()) command.insert(command.end(), {"--cena", o.scene});
    if (o.mute) command.push_back("--mudo");
    return (made->process = Process::start(command, why, made->debugging ? std::vector{"ATELIE_DEPURAR_SENHA=" + o.password} : std::vector<std::string>())) ? std::move(made) : nullptr;
}
// O que não é do registro: do motor, que escreve "data hora [thread] arquivo:linha NÍVEL| texto", só os avisos e os erros; de uma biblioteca, tudo.
static LogLine plain(const Process::Line& l) {
    LogLine one{l.error ? LogLine::Warning : LogLine::Said, l.text, "", 0};
    const size_t bar = l.text.find("| ");
    if (l.text.size() > 24 && l.text[4] == '-' && l.text[7] == '-' && l.text[13] == ':' && l.text[20] == '[' && bar != l.text.npos) {
        const bool fell = bar >= 3 && l.text.compare(bar - 3, 3, "ERR") == 0, warned = bar >= 4 && l.text.compare(bar - 4, 4, "WARN") == 0;
        if (!fell && !warned) return {};
        return {fell ? LogLine::Error : LogLine::Warning, "motor: " + l.text.substr(bar + 2), "", 0};
    }
    return one.find_place(), one;
}
static constexpr std::string_view Waits = "Depurador: esperando em 127.0.0.1:";
bool GameRun::update(const std::function<void(LogLine)>& heard) {
    for (const Process::Line& l : process->read()) {
        auto one = LogLine::read(l.text);
        if (!one) one = plain(l);
        if (debugging && l.error && l.text.starts_with(Waits)) { std::from_chars(l.text.data() + Waits.size(), l.text.data() + l.text.size(), port); continue; }
        if (debugging && hushed && !l.error && !one->text.starts_with("motor: ")) continue;  // o que o script diz já vem pelo depurador
        if (!one->text.empty()) heard(std::move(*one));
    }
    hushed = debugger;                                      // só na leitura seguinte: o que se leu agora ainda é de antes
    if (process->running()) return true;
    const std::string how = process->ending();
    heard({fell() ? LogLine::Error : LogLine::Said, how.empty() ? "O jogo fechou." : "O jogo " + how + ".", "", 0});
    return false;
}
}  // namespace atelie
