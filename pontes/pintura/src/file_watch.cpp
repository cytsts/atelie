// SPDX-License-Identifier: MIT
#include "atelie/file_watch.h"

#include <sys/inotify.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <filesystem>

namespace atelie {
// A pasta, e não o arquivo: quem grava num arquivo novo e troca o nome deixa o antigo, e o vigia dele, para trás.
static constexpr uint32_t Written = IN_CLOSE_WRITE | IN_MOVED_TO, Started = IN_MODIFY, Born = IN_CREATE, Gone = IN_DELETE | IN_MOVED_FROM, Lost = IN_MOVE_SELF;

FileWatch::~FileWatch() { if (notices >= 0) close(notices); }

bool FileWatch::enter(const std::string& path, Folder& folder) const {
    return (folder.number = inotify_add_watch(notices, path.c_str(), Written | Started | Born | Gone | Lost | IN_ONLYDIR)) >= 0;
}
bool FileWatch::add(const std::string& file, std::string& why) {
    if (notices < 0 && (notices = inotify_init1(IN_NONBLOCK | IN_CLOEXEC)) < 0) return why = std::string("o sistema não deixa vigiar arquivos: ") + strerror(errno), false;
    std::error_code bad;
    auto real = std::filesystem::weakly_canonical(file, bad);  // se é um atalho, quem muda é o arquivo para onde ele aponta
    if (bad) real = std::filesystem::absolute(file, bad);
    const std::string path = real.parent_path().string();
    Folder& folder = folders[path];
    auto& names = folder.files[real.filename().string()].names;
    if (std::find(names.begin(), names.end(), file) == names.end()) names.push_back(file);
    if (folder.number >= 0 || enter(path, folder)) return true;
    why = errno == ENOSPC ? "o sistema já vigia pastas demais (fs.inotify.max_user_watches)" : "não dá para vigiar a pasta " + path + ": " + strerror(errno);
    return false;
}
void FileWatch::listen() {
    alignas(inotify_event) char notes[16384];
    for (ssize_t size; (size = read(notices, notes, sizeof notes)) > 0;) for (ssize_t at = 0; at < size;) {
        const auto& e = *reinterpret_cast<const inotify_event*>(notes + at);
        at += ssize_t(sizeof e + e.len);
        for (auto& [path, folder] : folders) {
            if (e.mask & IN_Q_OVERFLOW) { for (auto& [name, f] : folder.files) f.pending = true, f.writing = false, f.last = Clock::now(); continue; }  // avisos perdidos: confere todos
            if (folder.number != e.wd) continue;
            if (e.mask & IN_MOVE_SELF) inotify_rm_watch(notices, folder.number);  // o caminho passou a ser de outra pasta, ou de nenhuma
            if (e.mask & (IN_MOVE_SELF | IN_IGNORED)) { folder.number = -1; continue; }
            const auto found = e.len ? folder.files.find(e.name) : folder.files.end();
            if (found == folder.files.end()) continue;
            File& f = found->second;
            f.last = Clock::now(), f.pending = !(e.mask & Gone);
            if (e.mask & Started) f.writing = true;
            if (e.mask & (Written | Gone)) f.writing = false;
        }
    }
}
std::vector<std::string> FileWatch::changed() {
    std::vector<std::string> ready;
    if (notices < 0) return ready;
    listen();
    const auto now = Clock::now();
    for (auto& [path, folder] : folders) {
        std::error_code bad;
        if (folder.number < 0 && enter(path, folder))       // voltou: o que está nela pode ser outro
            for (auto& [name, f] : folder.files) f.pending = std::filesystem::exists(path + "/" + name, bad), f.writing = false, f.last = now;
        for (auto& [name, f] : folder.files) if (f.pending && !f.writing && now - f.last >= settle) f.pending = false, ready.insert(ready.end(), f.names.begin(), f.names.end());
    }
    return ready;
}
}  // namespace atelie
