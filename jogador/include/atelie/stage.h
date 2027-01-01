// SPDX-License-Identifier: MIT
// O que se vê de uma cena 2D: as imagens, as folhas de quadros e os mapas de um projeto, as camadas, a câmera e cada imagem no lugar. Só lê a cena. O jogo
// rodando (`Game`) e a vista do editor mostram por aqui, e por isso mostram o mesmo.
//     Stage stage;
//     stage.home(folder, "cenas/vila.cena.toml"), stage.dress(scene);
//     stage.sprites.list.clear(), stage.arrange_layers(scene), stage.aim(scene, width, height), stage.put(scene, width, height);
//     stage.upload(on_gpu), stage.sprites.arrange(stage.camera, on_gpu.sheets, width, height);
#pragma once
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "atelie/commands.h"
#include "atelie/frames.h"
#include "atelie/image.h"
#include "atelie/project.h"
#include "atelie/scene.h"
#include "atelie/sprites.h"
#include "atelie/tilemap.h"

namespace atelie {
class SpriteRenderer;

// Os campos que o jogo entende, com os limites. `list`: quantos números tem a lista, se for uma.
struct SceneField { Rule rule; size_t list = 0; };
const std::vector<SceneField>& scene_fields();

class Stage {
public:
    struct Picture { std::string file; Filter filter; int width, height; Pixels made = {}; std::string wrong = {}; bool stale = false; };  // `width` zero: não abriu. `made`: a que um módulo fez, sem arquivo. `stale`: o arquivo mudou, e falta subir
    struct Ground { std::string piece; const TileMap* map; Vec2 at; Cells bounds; };  // um mapa de azulejos da cena, e onde fica o lugar 0 0 dele
    struct Figure { Vec2 size, anchor{.5f, .5f}; };         // a imagem de uma peça, em pontos e sem a escala: o tamanho, e o ponto dela que fica no lugar da peça
    struct Drawn { std::string piece; size_t first, end; bool tiles = false; };  // de quem são as imagens de `sprites.list`, de `first` até antes de `end`; `tiles`: são os azulejos do mapa dela

    virtual ~Stage() = default;
    void home(const std::string& where, const std::string& scene) { folder = where, file = scene; }  // a pasta do projeto e o caminho da cena a partir dela, para os avisos
    bool refresh();                                         // lê de novo o arquivo que mudou no disco: imagem, folha de quadros ou mapa. Falso se nenhum mudou
    void review(const Scene&, std::vector<std::string> others);  // as queixas de agora, e mais `others`: as do que já se consertou saem
    void forget_maps();                                     // só os mapas, com as queixas deles: um foi regravado, e se lê de novo
    void dress(const Scene&);                               // o que a cena tem mudou: lê os mapas e as folhas de quadros, e põe cada animação no quadro em que está
    void arrange_layers(const Scene&);                      // as camadas da cena e as dos mapas
    void aim(const Scene&, int width, int height);          // a câmera que a cena diz, numa tela deste tamanho
    void put(const Scene&, int width, int height);          // põe em `sprites.list` tudo o que `camera` vê: os azulejos e as peças
    void upload(SpriteRenderer&);                           // leva para a placa as imagens que ainda não estão lá, fora do desenho; a que não abre vira um quadrado rosa
    // O que a tela mostra por cima num ponto dela, entre o que `accept` aceita; nulo se nada. `where`: o ponto na camada dele.
    // `u` e `v`, de 0 a 1, são o lugar dentro da imagem, antes de espelhar.
    const Drawn* front(Vec2 pixel, int width, int height, const std::function<bool(const Drawn&, const Sprite&, float u, float v)>& accept, Vec2* where = nullptr) const;
    void check(const Scene&);                               // os enganos que dá para ver sem rodar

    const std::vector<Ground>& grounds() const { return floors; }
    Figure figure(const std::string& id, const Piece&);     // tamanho zero: ela não tem imagem. Numa folha de quadros, a do primeiro
    const TileMap* tilemap(const std::string& name) { const Chart* c = map(name); return c ? &c->map : nullptr; }  // um mapa do projeto, que vale até outro projeto abrir; nulo, com aviso, se não abre
    std::string path(const std::string& name) const { return folder + "/" + name; }
    bool inside(const std::string& name);                   // ele fica mesmo na pasta do projeto; se não fica, avisa. Pergunte antes de abrir o que um script ou uma cena pediu
    int picture(const std::string& name, Filter);           // o lugar dela em `pictures`; abre se ainda não está lá
    int picture(const std::string& name, Pixels made, Filter);  // uma feita em memória, de 4 canais: outra a cada chamada, e por isso só uma vez por jogo
    const FrameSheet* sheet(const std::string& name);       // a folha de quadros, que vale até outro projeto abrir; nulo, com aviso, se não abre
    virtual void trouble(const std::string& what);                // avisa um defeito, uma vez só cada um

    Project project;
    Sprites sprites;                                        // `Sprite::image` é o lugar em `pictures`
    std::vector<Drawn> drawn;                               // de quem é cada uma
    Camera2D camera;
    std::vector<Picture> pictures;                          // só cresce
    std::vector<std::string> troubles;

protected:
    struct Body { std::string file; FramePlayer player; };
    struct Chart { TileMap map; Cells bounds; };            // a beira se mede uma vez: é preciso varrer o mapa
    bool within(const std::string& name) const;             // como `inside`, sem avisar
    void lay_floors(const Scene&);
    void forget();                                          // outro projeto: as folhas, os mapas e as imagens de antes não valem mais
    std::vector<double> numbers(const std::string& id, const Piece&, std::string_view field, std::vector<double> otherwise);

    std::string folder, file;                               // `file`: a cena de agora
    std::map<std::string, Body, std::less<>> bodies;

private:
    const Chart* map(const std::string& name);
    void put(const Scene&, const std::string& id, const Piece&, int width);
    size_t older = 0;                                       // quantas de `pictures` são dos projetos de antes
    std::map<std::string, std::unique_ptr<FrameSheet>> sheets;  // nulo: não abriu
    std::map<std::string, std::unique_ptr<Chart>> maps;
    std::vector<Ground> floors;
    using Stamp = std::pair<std::filesystem::file_time_type, uintmax_t>;
    std::map<std::string, Stamp> stamps;                    // de quando é cada arquivo que se leu
    Stamp stamp_of(const std::string& name) const;
};
}  // namespace atelie
