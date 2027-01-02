// SPDX-License-Identifier: MIT
// O começo do aplicativo: avisa se falta Vulkan 1.1, tira do APK os arquivos do jogo e chama o `main` do programa, como o Linux chama.
#include "platform.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

#include <android/log.h>
#include <android_native_app_glue.h>
#include <unistd.h>

extern void (*gActiveChanged)(bool active);                 // do AndroidBase.cpp
int atelie_main(int argc, char** argv);                     // o `main` do programa: o CMake troca o nome dele

namespace fs = std::filesystem;
static android_app* app = nullptr;
static fs::path inside() { return app->activity->internalDataPath; }  // a pasta que só o aplicativo lê e escreve
static fs::path errors() { return inside() / "registro.txt"; }

static bool has_vulkan() {
    JNIEnv* jni = nullptr;
    app->activity->vm->AttachCurrentThread(&jni, nullptr);
    return jni->CallBooleanMethod(app->activity->clazz, jni->GetMethodID(jni->GetObjectClass(app->activity->clazz), "hasVulkan", "()Z"));
}

// O aviso fica na tela até a pessoa fechar, e aí o aplicativo acaba.
[[noreturn]] static void give_up(const std::string& why) {
    __android_log_write(ANDROID_LOG_ERROR, "atelie", why.c_str());
    static std::atomic<bool> closed = false;            // a caixa responde na linha da tela
    WindowHandle handle = {};
    handle.type = WINDOW_HANDLE_TYPE_ANDROID, handle.activity = app->activity;
    errorMessagePopup("", why.c_str(), &handle, [] { closed = true; });
    for (bool finished = false; !app->destroyRequested;) {
        android_poll_source* source = nullptr;
        if (ALooper_pollOnce(100, nullptr, nullptr, (void**)&source) >= 0 && source) source->process(app, source);
        if (closed && !finished) ANativeActivity_finish(app->activity), finished = true;
    }
    exit(1);
}

static bool read_asset(const std::string& name, std::string& text) {
    AAsset* a = AAssetManager_open(app->activity->assetManager, name.c_str(), AASSET_MODE_BUFFER);
    if (!a) return false;
    text.resize(size_t(AAsset_getLength64(a)));
    size_t got = 0;
    for (int n; got < text.size() && (n = AAsset_read(a, text.data() + got, text.size() - got)) > 0;) got += size_t(n);
    AAsset_close(a);
    return got == text.size();
}

// O motor lê as sombras de dentro do APK; as letras e o jogo são lidos como arquivos comuns, e por isso saem dele na primeira vez e a cada versão.
// A primeira linha de arquivos.txt muda com o conteúdo, e só é guardada no fim: uma cópia interrompida recomeça.
static void unpack() {
    std::string list, text, line, before;
    if (!read_asset("arquivos.txt", list)) give_up("O pacote deste aplicativo está incompleto: falta arquivos.txt.");
    std::istringstream names(list);
    std::getline(names, line);
    const fs::path to = atelie::program_folder(), mark = inside() / "versao.txt";
    std::getline(std::ifstream(mark) >> std::ws, before);
    if (before == line && fs::exists(to)) return;
    std::error_code none;
    fs::remove(mark, none), fs::remove_all(to, none);
    for (std::string name; std::getline(names, name);) {
        if (!read_asset(name, text)) give_up("O pacote deste aplicativo está incompleto: falta " + name + ".");
        fs::create_directories((to / name).parent_path(), none);
        std::ofstream file(to / name, std::ios::binary);
        file.write(text.data(), std::streamsize(text.size())), file.close();
        if (!file) give_up("Não consegui guardar os arquivos do jogo. Libere espaço no aparelho e abra de novo.");
    }
    std::ofstream(mark) << line << "\n";
}

void android_main(android_app* given) {
    app = given;
    const std::string home = inside().string();
    std::error_code none;
    for (const char* folder : {"Logs", "Debug", "PipelineCaches", "Screenshots"}) fs::create_directories(inside() / folder, none);
    if (freopen(errors().c_str(), "w", stderr)) setvbuf(stderr, nullptr, _IONBF, 0);
    if (!has_vulkan()) give_up(atelie::Options{}.no_gpu + " Este aparelho não tem.");
    unpack();
    fs::current_path(atelie::program_folder());
    setenv("HOME", home.c_str(), 1), setenv("TMPDIR", home.c_str(), 1);

    std::string text;
    read_asset("argumentos.txt", text);                     // um por linha
    std::vector<std::string> words = {"atelie"};
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);) words.push_back(line);
    std::vector<char*> argv;
    for (std::string& w : words) argv.push_back(w.data());
    argv.push_back(nullptr);
    if (atelie_main(int(words.size()), argv.data()) == 0) exit(0);
    std::ostringstream why;                                 // desistiu antes de abrir a janela: o que escreveu vai para a tela
    why << std::ifstream(errors()).rdbuf();
    give_up(why.str().empty() ? "O jogo não abriu." : why.str());
}

namespace atelie {
std::filesystem::path program_folder() { return inside() / "programa"; }
void Keyboard::look(_XDisplay*, bool*) {}                   // só o motor sabe das teclas

namespace platform {
const bool HasTerminal = false;
const bool HasCursor = false;                               // o motor diz o lugar do último dedo, mesmo depois que ele solta
_XDisplay* display(const WindowDesc*) { return nullptr; }
bool attend(WindowDesc*) { return false; }                  // é para o depurador, que não vai no aplicativo
bool push_cursor(WindowDesc*, int, int) { return false; }   // o dedo não tem cursor para levar de volta
void pretend_monitor(int, int) {}
void choose_written_folders() {}                            // o motor já põe as dele na pasta do aplicativo
int start(int, char**, IApp& shell, Program& program) {
    static Program* told = nullptr;
    told = &program, gActiveChanged = [](bool active) { told->background(!active); };
    return AndroidMain(app, &shell);
}
}  // namespace platform
}  // namespace atelie
