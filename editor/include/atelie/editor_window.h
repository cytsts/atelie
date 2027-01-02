// SPDX-License-Identifier: MIT
// A janela do editor: os painéis encaixados, que se arrastam com o mouse ou o dedo, e a arrumação deles guardada numa pasta, para voltar igual ao
// reabrir. A vista mostra a cena, em 3D ou em 2D, e nela se escolhe, move e gira cada peça; as propriedades mostram os números da escolhida; as peças listam
// a cena em árvore, e é por ali que se cria, duplica e apaga; o mapa de azulejos se pinta no painel Mapa; as fichas do jogo têm a tabela delas; e os eventos e as conversas se montam no painel Eventos; e os arquivos do
// projeto se abrem e se arrumam no painel Arquivos. F5
// joga uma cópia da cena, na própria vista. O painel Conversa ainda está vazio. Guias em
// docs/paineis.md, docs/montar.md, docs/montar-2d.md, docs/fichas.md, docs/eventos.md e docs/jogar.md.
#pragma once
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "atelie/event_panel.h"  // antes dos que trazem o X11, que faz de None uma macro
#include "atelie/arrange.h"
#include "atelie/ask.h"
#include "atelie/brush_renderer.h"
#include "atelie/card_table.h"
#include "atelie/dock.h"
#include "atelie/files_panel.h"
#include "atelie/flat_view.h"
#include "atelie/focus.h"
#include "atelie/map_panel.h"
#include "atelie/play.h"
#include "atelie/game_run.h"
#include "atelie/program.h"
#include "atelie/run_panels.h"
#include "atelie/debug_panel.h"
#include "atelie/scene_view.h"
#include "atelie/system_dialog.h"
#include "atelie/text_editor.h"
#include "atelie/text_input.h"

namespace atelie {
class EditorWindow : public Program {
public:
    EditorWindow();
    std::filesystem::path folder;                           // onde a arrumação é lida e guardada; vazia, nem uma coisa nem outra
    std::filesystem::path cards_folder;                     // as fichas do jogo: lidas ao abrir, e gravadas a cada mudança aceita; vazia, não há fichas
    std::filesystem::path scene_path;                       // a cena que se abre e se grava; vazia, abre a de exemplo, que não se grava. Uma pasta com projeto.toml vale pela cena em que o jogo começa
    std::filesystem::path project;                          // a pasta do jogo: a de cima que tem um projeto.toml ou, sem ela, a da cena. `open` a acha
    Dock dock;
    std::unique_ptr<Arrange> arrange;                       // a cena e quem a monta; é dele o `Editor` da janela, com as fichas e a fila de desfazer
    std::string notice;                                     // o último aviso da cena: o que se gravou, ou por que não deu. O do mapa é dele
    std::unique_ptr<CardTable> cards;                       // o miolo do painel "fichas", sobre o mesmo `Editor`
    std::unique_ptr<EventPanel> events;                     // o miolo do painel "eventos", também sobre o mesmo `Editor`; nulo na cena de exemplo, que não tem pasta
    FlatView flat;                                          // a vista da cena 2D; com uma 3D, `flat.desk` é nulo
    MapPanel map;                                           // `map.path` é o mapa que se abre e se grava; a fila de desfazer dele é outra

    // Os arquivos do projeto: src/editor_files.cpp. O que pode perder trabalho pergunta antes, em `ask`, e a resposta chega num quadro seguinte.
    FilesPanel files;
    Ask ask;
    TextEditor writer;                                      // o editor de texto escolhido; fica guardado ao lado da arrumação
    bool open_file(const std::string& file, int line = 0);  // abre qualquer arquivo do projeto no lugar certo; `file` a partir da pasta dele, ou inteiro. Falso se não abre: o motivo fica no painel Arquivos e em `notice`
    void ask_folder(const std::string& title, std::function<void(const std::filesystem::path&)> then);  // pela janela do sistema ou, sem ela, escrita; quem desiste não chama `then`
    bool may_close() override;                              // com algo por gravar, pergunta, e a janela fica

    // Jogar no lugar: enquanto `play` existe, a vista mostra a cópia que roda, e nem a cena de `arrange`, nem as fichas, nem o mapa se editam ou gravam.
    std::unique_ptr<Play> play;
    struct { std::string scene, at; std::vector<std::string> state; } begin;  // de onde se joga: outra cena do projeto, "camera" ou "x,y,z", e arquivos de partida ou `campo=valor`
    std::string broken;                                     // por que o último jogo não começou, ou parou sozinho; fica na vista até o próximo clique com ela à frente
    bool start_play(bool from_camera = false);              // falso se não deu para começar: o motivo fica em `broken`
    void stop_play();                                       // joga a cópia fora

    // A cena 2D se joga noutra janela, pelo programa `jogador`, e aqui tudo segue livre. `mute`: sem som.
    std::unique_ptr<GameRun> outside;
    bool mute = false;
    LogPanel log;                                           // o que esse jogo diz
    TestsPanel tests;
    DebugPanel debug;                                       // os scripts do jogo por dentro, com ele parado
    ExportPanel package;                                    // o jogo num arquivo só, para Linux
    std::string debug_password, entering;                   // a do jogo que se vai abrir com o depurador, que vazia abre sem; e a do que já abriu, até entrar nele
    bool attached = false;                                  // o depurador já entrou neste jogo, ou tentou
    void change_project(const std::filesystem::path& root), link_desks(), debug_keys(const std::vector<char32_t>& letters), package_keys(), follow_debug();
    bool start_outside(bool first);                         // na cena aberta ou, com `first`, na primeira do projeto
    Unsaved unsaved() const;                                // o que só está aqui: a cena, os mapas, as fichas e os eventos

    bool open() override;
    void close() override;
    void add_shaders() override, remove_shaders() override;
    void add_targets(int width, int height) override, remove_targets() override;
    void add_pipelines() override, remove_pipelines() override;
    void update(float seconds) override;
    RenderTarget* draw(Cmd*, int frame) override;
    int check(const std::vector<std::string>& requests) override;  // sem janela: <foto.png> [momentos.txt]. Repete a gravação, se houver, e guarda a foto
    bool in_front(const std::string& panel) const;          // é a aba à vista do lugar dele; vale já antes do primeiro quadro, quando ainda não há medida
    Rect front_body(const std::string& panel) const;        // o miolo de um painel, na unidade do pincel; sem tamanho se ele está atrás de outra aba

protected:
    // Cada mesa de trabalho: o que fazem nela o desfazer, o gravar e as outras teclas. Quem recebe é a que `focus` diz, e nenhuma outra; jogando, nenhuma.
    // Um painel novo com teclas entra em `list_desks`, e mais nada muda.
    struct Desk {
        Focus::Desk who;
        std::function<void()> undo, redo, save;
        std::function<void()> cancel;                       // Esc: larga o que está pela metade
        std::function<void()> leave;                        // a vez passou a outra
        std::function<void(float seconds, const std::vector<char32_t>& letters)> keys;  // as outras teclas, a roda do mouse e o que se escreveu neste quadro
    };
    std::vector<Desk> desks;
    Focus focus;
    std::string at_keys;                                    // a que recebeu por último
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
    Rect play_corner() const;                               // onde eles ficam: na vista à frente e, durante o jogo, no lugar dela mesmo atrás de outra aba
    std::vector<Target> stage;                              // o que se vê do jogo
    Viewpoint watching;                                     // a câmera dele: a do editor fica onde estava
    Brush brush;

private:
    enum { Choose, Cancel, Fullscreen };
    void paint_sight(Rect body), paint_properties(Rect body), paint_pieces(Rect body);
    static std::vector<Focus::Desk> names(const std::vector<Desk>&);
    std::vector<Desk> list_desks();
    Desk* turn();                                           // a mesa da vez, depois de avisar a que a perdeu; nula se nenhuma está à frente
    void touch(float x, float y);                           // um clique, ou o começo de um arrasto: a mesa dali passa a receber o teclado
    std::optional<Vec2> pointer() const;                    // onde o mouse está, em pontos da janela; sem ela não há
    std::vector<char32_t> read_letters();                   // as deste quadro: lidas uma vez só, e sempre, para as de antes não caírem no campo que abrir depois
    void shortcuts(float seconds, const std::vector<char32_t>& letters, bool cancel);
    void keys(float seconds), type(const std::vector<char32_t>& letters), card_keys(const std::vector<char32_t>& letters), event_keys(const std::vector<char32_t>& letters);
    void let_go();                                          // na cena: larga o arrasto, o campo de número e o que se ia criar
    void step(bool back), save_cards();
    void look_around(Viewpoint&, float seconds);            // a roda e as teclas que andam com a câmera
    void run_keys(const std::vector<char32_t>& letters, bool log_desk), follow_outside();
    void play_frame(float seconds), show_play(), paint_play(Rect body), paint_buttons(Rect body);
    std::vector<std::string> lines_of(const std::string& text, float height, float width);
    bool tap_pieces(float x, float y);
    bool sees_flat() const { return flat.desk && (play ? play->shown() : arrange->shown()).flat; }  // a vista mostra uma cena 2D
    void copy_chosen(), erase_chosen();
    bool save();
    void keep_events();
    bool load(const std::filesystem::path& scene, std::string& why);  // uma cena, ou a pasta de um projeto; se não abre, nada muda
    void renew_views(bool map_too);
    bool load_now(const std::filesystem::path& scene, bool map_too = false);  // com a janela aberta, e só depois de `leave_work`
    std::string unsaved_work(bool maps) const;              // o que falta gravar, por extenso; vazio se nada
    bool save_work(bool maps);
    bool drops_maps(const std::filesystem::path& scene) const;
    void leave_work(bool maps, std::function<void()> then);  // chama `then` se não há o que gravar, ou quando a pessoa grava ou descarta
    void wire_files(), start_question(), do_files(const std::string& button), create_file(FilesDesk::New), rename_file(const std::string& file, const std::string& to), trash_file(const std::string& file);
    void moving(const std::string& file, const std::string& to, const std::vector<FilesDesk::Cite>& changed, std::function<bool()> move);
    void ask_path(SystemDialog::Kind, const std::string& title, const std::string& name, std::function<std::string(const std::filesystem::path&, bool asked_over)> then, std::filesystem::path start = {});
    void save_as(std::function<void()> then = {});
    // Novo projeto: o nome, o molde e a pasta, e quem o cria é `ferramentas/novo.py`, num processo à parte. Recusado, volta a pergunta do nome.
    struct NewGame { std::string name, mold; std::filesystem::path where; };
    void ask_new_game(NewGame, const std::string& why = ""), make_game(const NewGame&), follow_maker(), open_project(const std::filesystem::path& root);
    std::unique_ptr<Process> maker;
    NewGame making;
    std::string maker_said, maker_trouble;                  // a pasta que ele fez, e a última linha de erro
    bool asking(const std::vector<char32_t>& letters, bool cancel);  // com uma pergunta aberta, o quadro é dela
    bool files_say(const std::string& why);                 // diz por que não deu, no painel e nas propriedades; devolve falso
    void file_keys();
    SystemDialog dialog;
    std::function<void(const SystemDialog::Reply&)> on_dialog;
    std::string scene_text;                                 // a cena como está no disco, ou como se abriu: é por ela que se sabe se há o que gravar
    bool tests_listed = false;                              // os testes se procuram na primeira vez que o painel deles aparece
    BrushRenderer on_gpu;
    SceneView view;
    TextInput typed;
    RenderTarget* image = nullptr;
    bool dragging = false, drag_in_sight = false, drag_in_map = false;
    int cards_kept = 0;                                     // as mudanças de `cards` que já se mandou gravar
    Vec2 dragged;                                           // onde o ponteiro estava no quadro passado, para girar a câmera do jogo
    std::optional<Vec3> hero_was;
};

// Lê as opções e abre a janela: as de `read_options`, `--arrumacao PASTA`, `--fichas PASTA`, a pasta de um projeto ou o caminho de uma cena, que acaba em .cena.toml, e o de um
// mapa, em .mapa.toml. Sem a primeira, a arrumação fica na de ajustes de quem usa ($XDG_CONFIG_HOME/atelie ou ~/.config/atelie); sem janela, não se lê
// nem se guarda em lugar nenhum. Sem a segunda, as fichas são as da pasta `fichas` do projeto, se a cena está num.
int run_editor(int argc, char** argv, EditorWindow&);
}  // namespace atelie
