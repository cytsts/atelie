// SPDX-License-Identifier: MIT
// A textura viva: a imagem que se salva no Krita, no GIMP ou no PhotoCraft aparece nos modelos, sem reabrir nada. Guia em docs/textura-viva.md.
//     LiveImages live;
//     live.update(models);                                    // a cada quadro, em `update`, antes de desenhar
#pragma once
#include <condition_variable>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "atelie/file_watch.h"
#include "atelie/models.h"

namespace atelie {
class LiveImages {
public:
    LiveImages();
    ~LiveImages();
    LiveImages(const LiveImages&) = delete;
    LiveImages& operator=(const LiveImages&) = delete;

    // Vigia as imagens de arquivo que os modelos usam, também as dos que entraram agora, e troca a que já foi relida. Ler e comprimir é noutra
    // thread. Verdadeiro se trocou alguma. Fora do quadro.
    bool update(Models&);
    void stop();                                            // espera a leitura que está no meio e larga as outras. No `close` do programa, antes do de `Models`; `update` começa de novo
    std::map<std::string, std::string> broken;              // o arquivo que não deu para reler ou vigiar, e por quê; a imagem antiga continua. Sai daqui quando se conserta

private:
    struct Job { std::string file; uint32_t uses; };
    struct Done { std::string file, why; std::vector<std::pair<ImageUse, Packed>> images; };
    void ask(const std::string& file, uint32_t uses), work();
    static bool reread(const Job&, Done&);
    FileWatch watch;
    std::map<std::string, uint32_t> followed;
    const std::chrono::system_clock::time_point started = std::chrono::system_clock::now();
    std::mutex lock;                                        // de `jobs`, `done` e `quit`
    std::condition_variable wake;
    std::deque<Job> jobs;
    std::deque<Done> done;
    bool quit = false;
    std::thread reader;                                     // nasce com o primeiro pedido
};
}  // namespace atelie
