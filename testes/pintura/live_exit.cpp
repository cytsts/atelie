// SPDX-License-Identifier: MIT
// Sair do programa enquanto a outra thread relê uma imagem grande: ele tem de acabar. Sem placa; quem mede o tempo é o ctest.
//   atelie_live_exit_test <pasta> sair    volta de `main` na hora, sem parar nada antes, como quem sai no meio de um erro
//   atelie_live_exit_test <pasta> parar   chama `stop`, como o `close` dos programas: a thread acaba ali, e o que ela leu é largado
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <thread>

#include "atelie/image.h"
#include "atelie/live_images.h"

using namespace atelie;
namespace fs = std::filesystem;
static long threads() { return std::distance(fs::directory_iterator("/proc/self/task"), fs::directory_iterator()); }

int main(int argc, char** argv) {
    if (argc != 3) return 1;
    constexpr int Side = 4096;                              // abrir e comprimir leva muito mais que sair
    std::vector<uint8_t> dots(size_t(Side) * Side * 3);
    for (size_t i = 0; i < dots.size(); i++) dots[i] = uint8_t(i / 3 * 2654435761u >> 28);
    const auto png = encode_png(dots.data(), Side, Side, 3);
    fs::create_directories(argv[1]);
    const std::string file = (fs::path(argv[1]) / (std::string(argv[2]) + ".png")).string();

    static Models models;                                   // como nos programas, que são `static`
    static LiveImages live;
    parallel(1 << 20, [](size_t, size_t) {});               // o grupo de trabalhadores já foi usado, como depois de abrir um modelo
    const long before = threads();
    if (!save_file(file, png.data(), png.size())) return printf("ERRO: não consegui gravar %s\n", file.c_str()), 1;
    models.files[file] = 1u << ColorImage;
    live.update(models);                                    // gravada depois de `live` nascer: pede a leitura já
    if (threads() != before + 1) return printf("ERRO: a leitura não começou\n"), 1;
    if (std::string(argv[2]) == "sair") return 0;
    live.stop();
    for (int i = 0; i < 200 && threads() != before; i++) std::this_thread::sleep_for(std::chrono::milliseconds(1));  // a que acabou ainda aparece na lista do sistema por um instante
    if (threads() != before) return printf("ERRO: depois de parar, a thread que lê continua\n"), fflush(stdout), 1;
    models.files.clear();
    return live.update(models) || !live.broken.empty() ? printf("ERRO: depois de parar, sobrou uma leitura\n"), 1 : 0;
}
