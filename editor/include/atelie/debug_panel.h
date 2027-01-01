// SPDX-License-Identifier: MIT
// Os painéis do depurador e do pacote, por cima de `DebugDesk` e de `ExportDesk`: onde cada coisa fica, os toques e o desenho. Guia em docs/scripts.md e docs/exportar.md.
#pragma once
#include "atelie/debug_desk.h"
#include "atelie/export_desk.h"
#include "atelie/run_panels.h"

namespace atelie {
class DebugPanel : public RunPanel {
public:
    DebugDesk desk;
    std::function<void()> start, stop;                      // abrir o jogo com o depurador, e fechá-lo; quem junta os painéis liga
    std::function<bool()> playing;                          // há um jogo aberto, com o depurador dentro ou não
    void place(Brush&, Rect body);
    void paint(Brush&, Rect body);
    bool tap(float x, float y);
    void write(const std::vector<char32_t>& letters);       // vai para o campo aberto: a condição ou o valor
    void press(Key);
    void scroll(float x, long by);                          // `x`: o texto de um lado, e as listas do outro
    void enter(), cancel() { writing = Nothing; }
    bool typing() const { return writing != Nothing; }
    void change(const std::filesystem::path& project, const std::filesystem::path& kept);  // outro projeto, com os pontos dele
    void look_up();                                         // procura os scripts do projeto de novo

private:
    void show(const std::string& file, int line);
    enum { Nothing, Condition, Value } writing = Nothing;
    std::string typed, path;                                // `path`: a variável que se muda
    std::pair<std::string, int> target;                     // de que ponto é a condição que se escreve: uma parada no meio troca o arquivo à vista
    std::vector<std::string> files;
    size_t top = 0, side_top = 0, fit = 1, side_fit = 1, side_count = 0;
    int line = 0, seen = 0;                                 // a linha escolhida; e a última parada que já se mostrou
    size_t seen_call = 0;
    float middle = 0;
    bool listing = false;                                   // parado, mostra os scripts no lugar das variáveis
};
class ExportPanel : public RunPanel {
public:
    ExportDesk desk;
    std::function<void(std::function<void(const std::filesystem::path&)>)> ask_folder;  // a janela do sistema que escolhe uma pasta; sem ela, vai para a padrão do comando
    std::function<std::string()> ready;                     // por que ainda não se pode exportar, como mudança sem gravar; vazio se pode
    void place(Brush&, Rect body);
    void paint(Brush&, Rect body);
    bool tap(float x, float y);
    void press(Key);
    void scroll(long by);

private:
    size_t top = 0, fit = 1;
};
}  // namespace atelie
