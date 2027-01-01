// SPDX-License-Identifier: MIT
#include "atelie/system_dialog.h"

#include <atomic>
#include <cstdlib>
#include <thread>

#include "nfd.h"

namespace atelie {
struct SystemDialog::Asked { std::atomic<bool> done = false; Reply reply; };  // fica com os dois: o editor pode fechar antes da pessoa

static SystemDialog::Reply show(SystemDialog::Kind kind, const std::string& title, const std::string& start, const std::string& name, unsigned long window) {
    SystemDialog::Reply reply;
    const auto failed = [&] { const char* const why = NFD_GetError(); reply = {SystemDialog::Reply::Missing, {}, why ? why : ""}; NFD_ClearError(); };
    if (NFD_Init() != NFD_OKAY) return failed(), reply;
    nfdu8char_t* path = nullptr;
    const nfdwindowhandle_t parent{size_t(window ? NFD_WINDOW_HANDLE_TYPE_X11 : NFD_WINDOW_HANDLE_TYPE_UNSET), reinterpret_cast<void*>(window)};
    const char* const from = start.empty() ? nullptr : start.c_str();
    nfdresult_t result;
    if (kind == SystemDialog::Folder) {
        nfdpickfolderu8args_t a = {};
        a.defaultPath = from, a.parentWindow = parent, a.title = title.c_str();
        result = NFD_PickFolderU8_With(&path, &a);
    } else {
        nfdsavedialogu8args_t a = {};
        a.defaultPath = from, a.defaultName = name.c_str(), a.parentWindow = parent, a.title = title.c_str();
        result = NFD_SaveDialogU8_With(&path, &a);
    }
    if (result == NFD_OKAY) reply = {SystemDialog::Reply::Chosen, path, {}}, NFD_FreePathU8(path);
    else if (result == NFD_CANCEL) reply.what = SystemDialog::Reply::Cancelled;
    else failed();
    NFD_Quit();
    return reply;
}
bool SystemDialog::ask(Kind kind, const std::string& title, const std::filesystem::path& start, const std::string& name, unsigned long window) {
    if (asked) return false;
    asked = std::make_shared<Asked>(), dropped = false;
    if (getenv("ATELIE_SEM_CAIXA")) return asked->done = true;
    std::thread([mine = asked, kind, title, from = start.string(), name, window] { mine->reply = show(kind, title, from, name, window), mine->done = true; }).detach();
    return true;
}
std::optional<SystemDialog::Reply> SystemDialog::poll() {
    if (!asked || !asked->done) return std::nullopt;
    const auto done = std::move(asked);
    return dropped ? std::nullopt : std::optional(std::move(done->reply));
}
}  // namespace atelie
