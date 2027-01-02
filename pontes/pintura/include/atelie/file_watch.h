// SPDX-License-Identifier: MIT
// Avisa quando um arquivo acaba de ser gravado, por cima ou trocado pelo nome. Só src/file_watch.cpp conhece o inotify, do Linux: noutro sistema, troca-se ele.
//     FileWatch watch;
//     if (!watch.add("materiais/pedra.png", why)) puts(why.c_str());
//     for (const std::string& file : watch.changed()) reload(file);   // a cada quadro: não espera
#pragma once
#include <chrono>
#include <map>
#include <string>
#include <vector>

namespace atelie {
class FileWatch {
public:
    FileWatch() = default;
    ~FileWatch();
    FileWatch(const FileWatch&) = delete;
    FileWatch& operator=(const FileWatch&) = delete;

    // Vigia a pasta do arquivo, que pode nem existir ainda. Falso, com o motivo, se não dá para vigiar; se a pasta aparecer depois, passa a valer.
    bool add(const std::string& file, std::string& why);
    // Os que mudaram e já acabaram de ser gravados, com o nome dado a `add`. Os avisos de uma gravação só saem uma vez, `settle` depois do último.
    std::vector<std::string> changed();
    std::chrono::milliseconds settle{100};                  // o silêncio que diz que a gravação acabou

private:
    using Clock = std::chrono::steady_clock;
    struct File { std::vector<std::string> names; bool pending = false, writing = false; Clock::time_point last; };  // writing: alguém escreveu e ainda não fechou
    struct Folder { int number = -1; std::map<std::string, File> files; };  // number: o do inotify; -1: perdida, e se tenta de novo
    bool enter(const std::string& path, Folder&) const;
    void listen();
    int notices = -1;
    std::map<std::string, Folder> folders;
};
}  // namespace atelie
