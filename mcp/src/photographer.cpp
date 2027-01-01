// SPDX-License-Identifier: MIT
// A foto, para o servidor MCP: quem desenha é o programa `foto`, do motor, aberto a cada pedido. Daqui não se vê a placa de vídeo: vai a cena num
// arquivo, volta o PNG em outro, e o motivo de não ter dado é a última linha do erro padrão dele.
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <thread>

#include "atelie/mcp.h"

extern char** environ;

namespace atelie {
namespace {
std::vector<uint8_t> bytes(const std::string& file, size_t most) {  // o arquivo inteiro, ou só o fim dele
    std::ifstream in(file, std::ios::binary | std::ios::ate);
    const auto size = in ? std::streamoff(in.tellg()) : 0;
    const auto take = std::min<std::streamoff>(size, std::streamoff(most));
    std::vector<uint8_t> all(size_t(std::max<std::streamoff>(take, 0)));
    if (all.empty() || !in.seekg(size - take).read(reinterpret_cast<char*>(all.data()), take)) all.clear();
    return all;
}
std::string last_line(const std::string& file) {            // o que o programa disse por último, sem a quebra de linha
    const auto end = bytes(file, 2000);
    std::string_view text(reinterpret_cast<const char*>(end.data()), end.size());
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ')) text.remove_suffix(1);
    return std::string(text.substr(text.rfind('\n') + 1));
}
std::string triple(Vec3 p) { char text[96]; snprintf(text, sizeof text, "%.9g,%.9g,%.9g", double(p.x), double(p.y), double(p.z)); return text; }
}  // namespace

Photographer photographer(std::string program, std::string folder, int seconds) {
    return [program, folder, seconds](const std::string& scene, const Shot& shot, std::string& why) -> std::vector<uint8_t> {
        namespace fs = std::filesystem;
        const auto refuse = [&](std::string reason) { why = std::move(reason); return std::vector<uint8_t>(); };
        if (access(program.c_str(), X_OK) != 0) return refuse("não achei o programa que desenha, " + program + ": ele é construído junto com o motor, e `--foto` diz onde está");
        std::error_code failed;
        std::string made = (fs::temp_directory_path(failed) / "atelie-foto-XXXXXX").string();
        if (failed || !mkdtemp(made.data())) return refuse("não consegui criar a pasta em que a foto é feita");
        struct Gone { std::string folder; ~Gone() { std::error_code e; fs::remove_all(folder, e); } } gone{made};
        const std::string file = made + "/foto.cena.toml", photo = made + "/foto.png", said = made + "/erro.txt";
        if (!(std::ofstream(file, std::ios::binary) << scene).flush()) return refuse("não consegui gravar a cena para o programa que desenha");

        char number[32];
        snprintf(number, sizeof number, "%.9g", shot.lens);
        const std::string size = std::to_string(shot.width) + "x" + std::to_string(shot.height), eye = triple(shot.eye), target = triple(shot.target);
        const char* const line[] = {program.c_str(), "--pasta", folder.c_str(), "--olho", eye.c_str(), "--alvo", target.c_str(), "--abertura", number, "--tela", size.c_str(), file.c_str(), photo.c_str(), nullptr};
        posix_spawn_file_actions_t doors;                   // a entrada e a saída padrão do servidor são a conversa com o agente: o programa não as herda
        posix_spawn_file_actions_init(&doors);
        posix_spawn_file_actions_addopen(&doors, 0, "/dev/null", O_RDONLY, 0);
        posix_spawn_file_actions_addopen(&doors, 1, "/dev/null", O_WRONLY, 0);
        posix_spawn_file_actions_addopen(&doors, 2, said.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
        pid_t child = 0;
        const int opened = posix_spawn(&child, program.c_str(), &doors, nullptr, const_cast<char* const*>(line), environ);
        posix_spawn_file_actions_destroy(&doors);
        if (opened != 0) return refuse("não consegui abrir o programa que desenha, " + program + ": " + strerror(opened));

        int status = 0;
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
        for (pid_t done = 0; (done = waitpid(child, &status, WNOHANG)) != child;) {
            if (done < 0 && errno != EINTR) return refuse("perdi o programa que desenha no meio da foto");
            if (std::chrono::steady_clock::now() >= until) {
                kill(child, SIGKILL), waitpid(child, &status, 0);
                return refuse("o programa que desenha passou de " + std::to_string(seconds) + (seconds == 1 ? " segundo" : " segundos") + ", e foi parado");
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        if (!WIFEXITED(status)) return refuse("o programa que desenha caiu no meio da foto" + (WIFSIGNALED(status) ? ", com o sinal " + std::to_string(WTERMSIG(status)) : std::string()));
        if (WEXITSTATUS(status) != 0) {
            const std::string reason = last_line(said);
            return refuse(reason.empty() ? "o programa que desenha saiu com o erro " + std::to_string(WEXITSTATUS(status)) + ", sem dizer por quê" : reason);
        }
        auto png = bytes(photo, Mcp::MostPhoto + 1);        // um a mais que o teto: quem chamou vê que passou
        if (png.empty()) return refuse("o programa que desenha saiu sem gravar a foto");
        return png;
    };
}

}  // namespace atelie
