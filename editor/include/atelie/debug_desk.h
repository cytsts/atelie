// SPDX-License-Identifier: MIT
// O depurador dos scripts, do lado do editor: fala o DAP com o `jogador --depurar`, e guarda os pontos de parada. Só as contas, sem janela; o painel é `DebugPanel`.
#pragma once
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "atelie/json.h"
#include "atelie/log_line.h"

namespace atelie {
class DebugDesk {
public:
    static constexpr size_t MostHead = 4 << 10, MostBody = 16 << 20, MostPerFrame = 4 << 20;  // bytes: do cabeçalho e do corpo de uma mensagem, e do que se lê num quadro
    static constexpr size_t MostInside = 2000, MostWords = 64 << 10;  // variáveis dentro de uma só, e bytes de um texto que se mostra
    enum State { Off, Running, Paused };
    struct Call { int id; std::string name, file; int line; };
    struct Row { std::string name, value, path; int inside = 0, of = 0, depth = 0; };  // `inside`: o número com que se pergunta o que há dentro; `of`: o da que a contém, zero se é um grupo
    DebugDesk() = default;
    ~DebugDesk() { detach(); }
    DebugDesk(const DebugDesk&) = delete;
    DebugDesk& operator=(const DebugDesk&) = delete;

    std::filesystem::path project, kept;                    // `kept`: o arquivo dos pontos de parada de todos os projetos; vazio não guarda
    std::string message;                                    // o que não deu, ou por que parou
    bool refused = false;                                   // `message` é um defeito

    // ---- pontos de parada: arquivo, linha e condição, que vazia para sempre ----
    std::map<std::string, std::map<int, std::string>> points;
    void load();
    void toggle(const std::string& file, int line);         // numa linha sem código, vai para a seguinte que tem
    void condition(const std::string& file, int line, const std::string& text);

    // ---- a conversa ----
    static std::string new_password();                      // outra a cada jogo
    bool attach(int port, const std::string& password, const std::filesystem::path& folder);  // em 127.0.0.1; `folder`: a que o jogador abriu
    void detach();
    void update(const std::function<void(LogLine)>& heard);  // a cada quadro; `heard` recebe o que o jogo disse
    State state() const { return now; }
    void go(const char* how);                               // continue, next, stepIn ou stepOut, com o jogo parado; pause, com ele rodando
    int stops() const { return stopped; }                   // quantas vezes já parou

    std::vector<Call> calls;                                // a pilha, a de dentro primeiro
    size_t call = 0;                                        // a que se olha
    std::vector<Row> rows;                                  // as variáveis à vista, com as abertas
    void choose(size_t which);
    bool is_open(const Row& r) const { return opened.contains(r.path); }
    void open(size_t row);                                  // ou fecha
    void set(size_t row, const std::string& value);         // uma conta em Lua

    // ---- o texto ----
    std::string file;                                       // o script que se lê
    std::vector<std::string> lines;
    void read(const std::string& which);
    std::vector<std::string> scripts() const;               // os do projeto

private:
    using Then = std::function<void(const Json& body, const std::string& refusal)>;
    void ask(const char* command, Json::Object with, Then then = nullptr);
    void hear(const Json& message, const std::function<void(LogLine)>& heard);
    void send_points(const std::string& file);
    void save();
    void look();                                            // os grupos de variáveis da função escolhida
    void look_in(const std::string& path, int inside);
    void spread(const std::string& path, int depth);
    void flush(), lose(const std::string& why);
    void wrong(const std::string& why) { message = why, refused = true; }
    std::string ours(const Json& source) const;             // o arquivo, a partir da pasta do jogo; vazio se é de fora
    std::filesystem::path folder;
    int line = -1, sent = 0, when = 0, stopped = 0;         // `when`: muda a cada parada, e a resposta de antes já não vale
    State now = Off;
    std::string in, out;
    std::map<int, Then> waiting;
    std::map<std::string, std::vector<Row>> inner;
    std::set<std::string> opened{"Da função", "De fora dela", "Campos"};
};
}  // namespace atelie
