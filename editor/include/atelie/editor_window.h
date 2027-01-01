// SPDX-License-Identifier: MIT
// A janela do editor: os painéis encaixados, que se arrastam com o mouse ou o dedo, e a arrumação deles guardada numa pasta, para voltar igual ao
// reabrir. Os painéis ainda estão vazios: cada tarefa do marco 0.4 enche o seu, em `paint_panel`. Guia em docs/paineis.md.
#pragma once
#include <filesystem>
#include <string>
#include <vector>

#include "atelie/brush_renderer.h"
#include "atelie/dock.h"
#include "atelie/program.h"

namespace atelie {
class EditorWindow : public Program {
public:
    EditorWindow();
    std::filesystem::path folder;                           // onde a arrumação é lida e guardada; vazia, nem uma coisa nem outra
    Dock dock;

    bool open() override;
    void close() override;
    void add_shaders() override, remove_shaders() override;
    void add_targets(int width, int height) override, remove_targets() override;
    void add_pipelines() override, remove_pipelines() override;
    void update(float seconds) override;
    RenderTarget* draw(Cmd*, int frame) override;
    int check(const std::vector<std::string>& requests) override;  // sem janela: <foto.png> [momentos.txt]. Repete a gravação, se houver, e guarda a foto

protected:
    virtual void paint_panel(const std::string& panel, Rect body);  // o miolo de um painel, na unidade do pincel
    Brush brush;

private:
    enum { Choose, Cancel, Fullscreen };
    BrushRenderer on_gpu;
    RenderTarget* image = nullptr;
};

// Lê as opções e abre a janela: as de `read_options` e `--arrumacao PASTA`. Sem essa, a arrumação fica na pasta de ajustes de quem usa
// ($XDG_CONFIG_HOME/atelie ou ~/.config/atelie); sem janela, não se lê nem se guarda em lugar nenhum.
int run_editor(int argc, char** argv, EditorWindow&);
}  // namespace atelie
