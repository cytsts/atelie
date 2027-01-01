// SPDX-License-Identifier: MIT
// A janela do editor: os painéis encaixados, que se arrastam com o mouse ou o dedo, e a arrumação deles guardada numa pasta, para voltar igual ao
// reabrir. A vista mostra a cena em 3D, e nela se escolhe, move e gira cada peça; as propriedades mostram os números da escolhida; as peças listam
// a cena em árvore, e é por ali que se cria, duplica e apaga. F5 joga uma cópia da cena, na própria vista. Os outros painéis ainda estão vazios: cada tarefa do marco 0.4 enche o seu, em
// `paint_panel`. Guias em docs/paineis.md, docs/montar.md e docs/jogar.md.
#pragma once
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "atelie/arrange.h"
#include "atelie/brush_renderer.h"
#include "atelie/dock.h"
#include "atelie/play.h"
#include "atelie/program.h"
#include "atelie/scene_view.h"
#include "atelie/text_input.h"

namespace atelie {
class EditorWindow : public Program {
public:
    EditorWindow();
    std::filesystem::path folder;                           // onde a arrumação é lida e guardada; vazia, nem uma coisa nem outra
    std::filesystem::path scene_path;                       // a cena que se abre e se grava; vazia, abre a de exemplo, que não se grava
    Dock dock;
    std::unique_ptr<Arrange> arrange;                       // a cena e quem a monta
    std::string notice;                                     // o último aviso a quem usa: o que se gravou, ou por que não deu

    // Jogar no lugar: enquanto `play` existe, a vista mostra a cópia que roda, e a cena de `arrange` não se edita nem se grava.
    std::unique_ptr<Play> play;
    struct { std::string scene, at; std::vector<std::string> state; } begin;  // de onde se joga: outra cena do projeto, "camera" ou "x,y,z", e arquivos de partida ou `campo=valor`
    std::string broken;                                     // por que o último jogo não começou, ou parou sozinho; fica na vista até o próximo clique
    bool start_play(bool from_camera = false);              // falso se não deu para começar: o motivo fica em `broken`
    void stop_play();                                       // joga a cópia fora

    bool open() override;
    void close() override;
    void add_shaders() override, remove_shaders() override;
    void add_targets(int width, int height) override, remove_targets() override;
    void add_pipelines() override, remove_pipelines() override;
    void update(float seconds) override;
    RenderTarget* draw(Cmd*, int frame) override;
    int check(const std::vector<std::string>& requests) override;  // sem janela: <foto.png> [momentos.txt]. Repete a gravação, se houver, e guarda a foto
    Rect front_body(const std::string& panel) const;        // o miolo de um painel, na unidade do pincel; sem tamanho se ele está atrás de outra aba

protected:
    virtual void paint_panel(const std::string& panel, Rect body);  // o miolo de um painel, na unidade do pincel
    struct Field { Rect box; const char* part; int axis; };  // um número das propriedades em que se clica para escrever: "em" ou "giro", e o eixo
    std::vector<Field> number_fields(Rect body) const;      // onde fica cada um, com as propriedades neste miolo; nenhum sem peça escolhida
    std::vector<Field> fields;                              // os deste quadro
    int editing = -1;                                       // qual deles está sendo escrito; -1 se nenhum
    std::string typing;
    // O painel das peças, de cima para baixo: o que se pode criar, os botões de duplicar e apagar, e a lista da cena em árvore.
    struct PieceList {
        struct Line { Rect box; std::string id; int depth = 0; };
        std::vector<Rect> offers;                           // um por `Arrange::offers`, na mesma ordem; o que não cabe no painel não se mostra nem se clica
        Rect copy, erase;                                   // os dois botões; sem tamanho se não couberam
        std::vector<Line> lines;                            // as linhas que cabem; sem caber todas, a da peça escolhida é a última
        float list_top = 0;                                 // onde fica o título da lista
        size_t total = 0;                                   // quantas peças a cena tem
    };
    PieceList piece_list(Rect body) const;                  // onde fica cada coisa, com as peças neste miolo
    PieceList list;                                         // a deste quadro
    int placing = -1;                                       // o que o próximo clique na vista cria, de `Arrange::offers`; -1 se nada
    struct PlayButtons { Rect play, here; };                // na vista; durante o jogo só o primeiro, que para. Sem tamanho se não couberam
    PlayButtons play_buttons(Rect body) const;
    std::vector<Target> stage;                              // o que se vê do jogo
    Viewpoint watching;                                     // a câmera dele: a do editor fica onde estava
    Brush brush;

private:
    enum { Choose, Cancel, Fullscreen };
    void paint_sight(Rect body), paint_properties(Rect body), paint_pieces(Rect body);
    void shortcuts(), keys(float seconds), type();
    void look_around(Viewpoint&, float seconds);            // a roda e as teclas que andam com a câmera
    void play_frame(float seconds), show_play(), paint_play(Rect body);
    std::vector<std::string> lines_of(const std::string& text, float height, float width);
    bool tap_pieces(float x, float y);
    void copy_chosen(), erase_chosen();
    bool save();
    BrushRenderer on_gpu;
    SceneView view;
    TextInput typed;
    RenderTarget* image = nullptr;
    bool dragging = false, drag_in_sight = false;
    Vec2 dragged;                                           // onde o ponteiro estava no quadro passado, para girar a câmera do jogo
    std::optional<Vec3> hero_was;
};

// Lê as opções e abre a janela: as de `read_options`, `--arrumacao PASTA` e o caminho de uma cena, que acaba em .cena.toml. Sem a pasta, a arrumação
// fica na de ajustes de quem usa ($XDG_CONFIG_HOME/atelie ou ~/.config/atelie); sem janela, não se lê nem se guarda em lugar nenhum.
int run_editor(int argc, char** argv, EditorWindow&);
}  // namespace atelie
