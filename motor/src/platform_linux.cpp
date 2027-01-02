// SPDX-License-Identifier: MIT
#include <X11/XKBlib.h>      // antes do platform.h: o IOperatingSystem.h desfaz o Bool de que estes precisam
#include <X11/Xlib.h>
#include <X11/keysym.h>

#include "platform.h"

#include <cmath>
#include <unistd.h>

#include "Common_3/Utilities/Interfaces/IFileSystem.h"

// Do motor, que não os declara nas interfaces.
extern MonitorDesc* gMonitors;
extern uint32_t gMonitorCount;
extern bool gCaptureCursorOnMouseDown;
extern bool (*gMayCloseWindow)();
void platformUpdateLastInputState();
bool handleMessages(WindowDesc*);

namespace atelie {
std::filesystem::path program_folder() { return std::filesystem::canonical("/proc/self/exe").parent_path(); }

static int key_of(KeySym s) {
    if (s >= XK_a && s <= XK_z) return K_A + int(s - XK_a);
    if (s >= XK_0 && s <= XK_9) return K_0 + int(s - XK_0);
    if (s >= XK_F1 && s <= XK_F12) return K_F1 + int(s - XK_F1);
    switch (s) {
        case XK_space: return K_SPACE;
        case XK_Shift_L: return K_LSHIFT;
        case XK_Shift_R: return K_RSHIFT;
        case XK_Control_L: return K_LCTRL;
        case XK_Escape: return K_ESCAPE;
        case XK_Tab: return K_TAB;
        case XK_Return: return K_ENTER;
        case XK_Up: return K_UPARROW;
        case XK_Down: return K_DOWNARROW;
        case XK_Left: return K_LEFTARROW;
        case XK_Right: return K_RIGHTARROW;
        default: return 0;
    }
}
static_assert(K_Z - K_A == 25 && K_9 - K_0 == 9 && K_F12 - K_F1 == 11);
void Keyboard::look(Display* d, bool* physical) {
    if (!mapped) for (int c = 8; c < 256; c++) if (const int k = key_of(XkbKeycodeToKeysym(d, KeyCode(c), 0, 0))) from_code[c] = (unsigned char)k, known[k] = true;
    mapped = true;
    char map[32] = {};
    XQueryKeymap(d, map);
    for (int c = 8; c < 256; c++) if (from_code[c] && (map[c / 8] >> (c % 8) & 1)) physical[from_code[c]] = true;
}

namespace platform {
const bool HasTerminal = true, HasCursor = true;
Display* display(const WindowDesc* window) { return window->handle.display; }
bool attend(WindowDesc* window) { return platformUpdateLastInputState(), handleMessages(window); }
// Empurra o cursor e diz se ele foi. Perguntar antes e depois é o que permite separar a mão do empurrão, por mais que o quadro demore:
// o próximo quadro já traz os dois somados. Num quadro lento, adivinhar pela posição perdia a conta, e o olhar parava na borda da tela.
bool push_cursor(WindowDesc* window, int dx, int dy) {
    const auto where = [&](int& x, int& y) { Window w; int a; unsigned u; XQueryPointer(window->handle.display, window->handle.window, &w, &w, &a, &a, &x, &y, &u); };
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    where(x0, y0), setMousePositionRelative(window, dx, dy), where(x1, y1);
    return std::hypot(x1 - x0 - dx, y1 - y0 - dy) < std::hypot(x1 - x0, y1 - y0);
}
void pretend_monitor(int width, int height) {
    static MonitorDesc monitor = {};
    monitor.monitorRect = monitor.workRect = {0, 0, width, height}, monitor.dpi[0] = monitor.dpi[1] = 96;
    gMonitors = &monitor, gMonitorCount = 1;
}
// Onde o motor escreve. Ao lado do programa, se ali há Logs/ e ela aceita escrita: é o de quem compila e o do jogo descompactado. Senão, na pasta da pessoa,
// com uma parte só deste programa: o caminho dele, com + no lugar de cada barra. Assim dois jogos instalados, que usam o mesmo jogador, não se misturam.
void choose_written_folders() {
    namespace fs = std::filesystem;
    if (access("Logs", W_OK) == 0) return;
    std::string part;
    for (const char c : program_folder().relative_path().string())
        if (c == '/') part += '+'; else if (c == '+' || c == '%') part += c == '+' ? "%2B" : "%25"; else part += c;
    const char* home = getenv("HOME");
    const auto set = [&](const char* given, const char* usual, const char* name, std::initializer_list<ResourceDirectory> which) {
        const char* base = getenv(given);
        fs::path folder = base && *base == '/' ? fs::path(base) : home && *home == '/' ? fs::path(home) / usual : fs::path();
        if (folder.empty()) return;
        folder = folder / "atelie" / part / name;
        const std::string text = folder.string() + "/";
        std::error_code failed;                             // sem a pasta, o motor abre igual, e só não guarda
        fs::create_directories(folder, failed);
        if (text.size() + 64 < FS_MAX_PATH) for (const ResourceDirectory one : which) fsSetPathForResourceDir(pSystemFileIO, one, text.c_str());  // 64: o nome do arquivo, que o motor junta
    };
    set("XDG_CACHE_HOME", ".cache", "sombras", {RD_PIPELINE_CACHE});  // ainda ninguém guarda; quando guardar, já é ali
    set("XDG_STATE_HOME", ".local/state", "registros", {RD_LOG, RD_DEBUG, RD_SCREENSHOTS});
}
int start(int argc, char** argv, IApp& app, Program& program) {
    gCaptureCursorOnMouseDown = false;                      // aqui o clique prende o cursor até o programa soltar, e não só enquanto o botão está apertado
    static Program* asked = nullptr;
    asked = &program, gMayCloseWindow = [] { return asked->may_close(); };
    return LinuxMain(argc, argv, &app);
}
}  // namespace platform
}  // namespace atelie
