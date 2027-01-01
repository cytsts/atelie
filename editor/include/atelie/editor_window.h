// SPDX-License-Identifier: MIT
// A janela do editor: os painéis encaixados, que se arrastam com o mouse ou o dedo, e a arrumação deles guardada numa pasta, para voltar igual ao
// reabrir. Quase todos ainda estão vazios: cada tarefa do marco 0.4 enche o seu, em `paint_panel`. O das fichas do jogo já tem a tabela delas.
// Guia em docs/paineis.md.
#pragma once
#include <filesystem>
#include <string>
#include <vector>

#include "atelie/brush_renderer.h"
#include "atelie/card_table.h"
#include "atelie/dock.h"
#include "atelie/program.h"
#include "atelie/text_input.h"

namespace atelie {
class EditorWindow : public Program {
public:
    EditorWindow();
    std::filesystem::path folder;                           // onde a arrumação é lida e guardada; vazia, nem uma coisa nem outra
    std::filesystem::path cards_folder;                     // as fichas do jogo: lidas ao abrir, e gravadas a cada mudança aceita; vazia, não há fichas
    Dock dock;
    Editor editor;                                          // a cena e as fichas, com os comandos e o desfazer: os mesmos do script e do agente
    CardTable cards{editor};                                // o miolo do painel "fichas"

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
    void use_cards(float scale);                            // o teclado e o mouse no painel das fichas, quando ele está à frente
    TextInput typed;
    BrushRenderer on_gpu;
    RenderTarget* image = nullptr;
};

// Lê as opções e abre a janela: as de `read_options`, `--arrumacao PASTA` e `--fichas PASTA`. Sem a primeira, a arrumação fica na pasta de ajustes de
// quem usa ($XDG_CONFIG_HOME/atelie ou ~/.config/atelie); sem janela, não se lê nem se guarda em lugar nenhum. Sem a segunda, não há fichas.
int run_editor(int argc, char** argv, EditorWindow&);
}  // namespace atelie
