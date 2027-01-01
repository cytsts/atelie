// SPDX-License-Identifier: MIT
// O painel Mapa da janela do editor: abre um .mapa.toml com a folha dele, desenha os azulejos na placa de vídeo, dentro do painel, e por cima a
// grade, o que o jogo entende e a coluna de escolhas. Dali também se abre outro mapa do projeto, e cada um guarda os passos dele. As contas de pintar estão em `map_desk.h`; aqui só se liga o que ela diz ao desenho, ao mouse e às teclas.
// Guia em docs/montar-2d.md.
#pragma once
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "atelie/brush.h"
#include "atelie/keyboard.h"
#include "atelie/map_desk.h"
#include "atelie/sprite_renderer.h"

namespace atelie {
class MapPanel {
public:
    std::filesystem::path path;                             // o mapa que se abre e se grava; vazio, o painel só diz como abrir um
    MapDesk* desk = nullptr;                                // o do mapa à frente; nulo sem mapa
    bool open(Renderer*, Queue*, std::string& why);         // falso, com o motivo, se o mapa ou a folha não abrem
    void close();
    void add_shaders(), remove_shaders(), add_pipelines(), remove_pipelines();

    void place(Rect body, float scale);                     // a cada quadro, antes do resto: o miolo do painel, na unidade do pincel, e quantos pontos ela vale
    const MapDesk::Tray& tray() const { return side; }
    Rect canvas_pixels() const { return canvas; }           // onde o mapa aparece, em pontos da janela
    std::optional<Vec2> on_canvas(Vec2 window_point) const;  // o mesmo ponto, contado do canto do mapa; vazio fora dele

    void tap(Vec2 window_point);
    void drag(bool held, Vec2 from, Vec2 at, bool move);    // só o arrasto que começou no mapa
    void keys(const Keyboard&, float seconds, std::optional<Vec2> pointer);  // as teclas do painel e a roda; sem ponteiro, aproxima pelo meio
    void keys(const std::vector<char32_t>& letters, const Keyboard&);  // o mesmo, com um campo de escrever aberto: as letras, já lidas, e Enter
    bool changed(const std::string& file) const { const auto i = opened.find(file); return i != opened.end() && i->second.desk->changed(); }  // um mapa do projeto, aberto e ainda não gravado
    bool show(const std::filesystem::path& full, std::string& why);  // outro mapa do projeto, já aberto o painel; o que se pintava no de antes continua lá
    std::vector<std::string> unsaved() const;               // os abertos que têm o que gravar
    std::string save_all();                                 // por que um deles não foi gravado, ou nada
    void forget();                                          // fecha todos, e a pasta do projeto: o que não foi gravado se perde. As folhas ficam na placa até `close`
    const std::filesystem::path& project() const { return root; }
    std::map<std::string, std::string> pending() const;     // os que mudaram e não foram gravados, pelo caminho inteiro, com o texto
    bool only_middle() const { return tiles.only_middle; }  // de tão longe, no último quadro o mapa não coube inteiro
    std::function<void()> saved;                            // depois de gravar um
    bool writing() const { return desk && !desk->writing.empty(); }
    void undo(), redo(), save(), cancel();

    void draw(Cmd*, int frame, int width, int height);      // os azulejos, com a tela da janela já presa; antes do pincel
    void paint(Brush&, std::optional<Vec2> pointer) const;  // a grade, o lugar sob o ponteiro, as letras e os botões

private:
    struct Opened {
        std::unique_ptr<MapDesk> desk;
        int sheet = -1;                                     // a folha dele na placa; -1 se ele não diz qual é
        std::string text;                                   // o arquivo como foi lido, ou gravado por último: é por ele que se sabe se outro o mudou
    };
    bool save(const std::string& file);
    bool show_map(const std::string& file, std::string& why);  // a partir da pasta do projeto; o que já foi aberto volta como estava
    void stop_arriving();                                   // desiste de apontar onde uma passagem chega
    MapTree all_maps();                                     // os do disco, e os abertos como estão agora
    void paint_tray(Brush&) const, paint_signs(Brush&, Rect canvas) const;
    std::filesystem::path root;                             // a pasta do projeto, a do primeiro mapa que se abriu: `project_root`
    std::map<std::string, Opened> opened;
    std::map<std::string, int> sheets;                      // as folhas que já estão na placa: dois mapas podem usar a mesma
    MapTree on_disk;
    std::string file;                                       // o que está à frente, e o que tem uma passagem esperando o lugar de chegada
    std::string arriving;
    SpriteRenderer map_on_gpu, tray_on_gpu;                 // cada um desenha uma vez por quadro
    Sprites tiles, choices;
    MapDesk::Tray side;
    Rect body, canvas, column;                              // o painel na unidade do pincel; o mapa e a coluna, em pontos da janela
    float scale = 1;
};
}  // namespace atelie
