// SPDX-License-Identifier: MIT
// O painel de ajustes: uma tecla abre e fecha, e nele se mexe em números e se veem os tempos com o programa rodando. Fechado, não custa nada:
// nem conta, nem desenho. Quem precisar de mais que `setting` e `times` chama a Dear ImGui direto, que já vem incluída. Exemplo em `exemplos/cenas`.
#pragma once
#include <string>
#include <vector>

#include "Common_3/Application/ThirdParty/OpenSource/imgui/imgui.h"
#include "atelie/gpu.h"
#include "atelie/program.h"
#include "atelie/text_input.h"

namespace atelie {
class Panel {
public:
    bool open(Renderer*, const std::string& font, float letter = 18);  // `letter`: altura, em pontos da tela; falso se não abriu a letra
    void close();
    void add_shaders(), remove_shaders();
    void add_pipelines(TinyImageFormat target_format = TinyImageFormat_R8G8B8A8_UNORM), remove_pipelines();

    // Uma vez por quadro, no começo de `update`: lê a tecla e, se estiver aberto, chama `controls`, que põe os ajustes.
    template <class F> void show(Program& p, float seconds, F&& controls) { if (begin(p, seconds)) controls(), end(); }
    void draw(Cmd*, int frame);                             // por cima da imagem pronta, com a tela já presa

    // ---- dentro de `controls` ----
    void setting(const char* name, float& value, float from, float to, const char* format = "%.2f");  // o valor da primeira vez é o de partida, para onde se volta
    void quality(Program&);                                 // os três níveis, para trocar com o programa rodando, e o que cada um segura
    void times(const GpuClock&);                            // quanto a placa leva em cada etapa, na média dos últimos quadros

    // ---- para o programa não reagir ao que é do painel ----
    bool uses_keyboard() const { return keyboard_taken; }   // está escrevendo nele, ou o Esc acabou de fechá-lo
    bool uses_mouse() const { return mouse_taken; }

    InputEnum key = K_F1;
    bool visible = false;
    std::string changed() const;                            // os ajustes fora do valor de partida, um por linha: nome = valor
    const char* search() const { return filter.InputBuf; }  // o que está escrito em "procurar"

private:
    struct Setting { std::string name; float start, value; };
    bool begin(Program&, float seconds);
    void end(), read_input(Program&);

    Renderer* renderer = nullptr;
    ImGuiContext* context = nullptr;
    Texture* letters = nullptr;
    Buffer *points[FramesInFlight] = {}, *indices[FramesInFlight] = {}, *sizes[FramesInFlight] = {};
    Shader* shader = nullptr;
    DescriptorSet* descriptors = nullptr;
    Pipeline* pipeline = nullptr;
    TextInput typed;
    ImGuiTextFilter filter;
    std::vector<Setting> settings;
    std::vector<double> average;
    double frame_ms = 0;
    std::string said;                                       // no que deu copiar
    bool was_visible = false, keyboard_taken = false, mouse_taken = false;
};
}  // namespace atelie
