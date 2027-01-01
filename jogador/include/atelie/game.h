// SPDX-License-Identifier: MIT
// Um jogo 2D rodando: abre a pasta de um projeto, carrega a cena, as imagens, os quadros, os azulejos e os scripts, e anda passo a passo. Aqui não há
// placa de vídeo nem janela: quem mostra é o programa `jogador`. Guia em docs/projeto.md.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "atelie/frames.h"
#include "atelie/project.h"
#include "atelie/script.h"
#include "atelie/sprites.h"
#include "atelie/tilemap.h"

namespace atelie {
class Game;

// O que se liga ao jogo sem mexer nele: som, telas, física 2D, sorteio. Cada um é um módulo, e a lista está em `jogador/src/modules.cpp`.
class Module {
public:
    virtual ~Module() = default;
    virtual void offer(Game&, std::vector<ScriptFunction>&) {}  // põe na lista as funções que os scripts ganham. Os limites delas o jogo confere
    virtual void open(Game&) {}                             // uma cena acabou de abrir, e nenhum script dela rodou ainda
    virtual void step(Game&, float /*segundos*/) {}         // a cada passo, depois dos scripts e antes da câmera
    virtual void paint(Game&, Brush&) {}                    // a cada quadro, por cima da cena
};
std::vector<std::unique_ptr<Module>> modules();             // os que o jogador usa

class Game {
public:
    static constexpr float Step = 1 / 60.f;                 // todo passo dura isto, em qualquer tela: o mesmo jogo anda igual em toda máquina
    static constexpr int MostSteps = 5;                     // de uma vez: se a máquina não dá conta, o jogo anda mais devagar, e não trava
    static constexpr size_t MostScripts = 1000;             // peças com script: a partir daí, as outras ficam sem, com aviso
    static constexpr const char* Inputs[] = {"esquerda", "direita", "cima", "baixo", "pular", "agir", "voltar"};  // o que o script pergunta em `acao`
    struct Picture { std::string file; Filter filter; int width, height; };  // `width` zero: não abriu
    struct Ground { std::string piece; const TileMap* map; Vec2 at; Cells bounds; };  // um mapa de azulejos da cena, e onde fica o lugar 0 0 dele

    explicit Game(std::vector<std::unique_ptr<Module>> modules = {});
    ~Game();
    bool open(const std::string& folder, std::string& why);  // falso se não há projeto ou cena que abra; defeito menor vai em `troubles`
    void go(const std::string& scene) { next = scene; }     // troca de cena no fim do passo; se ela não abre, avisa, e a de antes continua
    void hold(std::string_view input, float value);         // quanto uma das `Inputs` está apertada, de 0 a 1; nome que não há é ignorado
    void advance(float seconds);                            // o tempo que passou de verdade: dá os passos inteiros que cabem nele, até `MostSteps`
    void step();                                            // um passo
    void send(const std::string& piece, std::string_view event, const std::vector<Value>& with = {});  // ao script daquela peça, se ela tem um
    void show(int width, int height);                       // enche `sprites` e põe a câmera no lugar, para uma tela deste tamanho

    void paint(Brush& brush) { for (const auto& part : parts) part->paint(*this, brush); }  // o que os módulos desenham por cima, a cada quadro

    Editor& editor() { return *live; }                      // por onde tudo muda a cena
    const Scene& scene() { return look(); }                 // com as peças prontas abertas. Vale até a próxima mudança: peça de novo, que só se refaz se ela mudou
    const std::vector<Ground>& grounds() const { return floors; }
    bool solid(Vec2 at) const;                              // há ali um azulejo de terreno sólido
    std::string path(const std::string& file) const { return folder + "/" + file; }
    bool inside(const std::string& file);                   // ele fica mesmo na pasta do projeto; se não fica, avisa. Pergunte antes de abrir o que um script ou uma cena pediu
    void trouble(const std::string& what);                  // avisa um defeito, uma vez só cada um; o jogo segue

    Project project;
    Sprites sprites;                                        // `Sprite::image` é o lugar em `pictures`
    Camera2D camera;
    std::vector<Picture> pictures;                          // só cresce
    std::vector<std::string> troubles;
    std::function<void(const std::string&)> says;           // o que os scripts dizem; sem ela, vai para a saída do programa

private:
    struct Input { float value = 0; bool pressed = false; };
    struct Brain { std::string file; std::unique_ptr<Script> script; };
    struct Body { std::string file; FramePlayer player; };
    struct Chart { TileMap map; Cells bounds; };             // a beira se mede uma vez: é preciso varrer o mapa
    const Scene& look();
    bool enter(const std::string& scene);                   // troca já, e joga fora os scripts: nunca de dentro de um
    void arrive() { if (!next.empty()) enter(std::exchange(next, {})); }
    void check(const Scene&);
    void refresh();
    bool has_script(const std::string& piece, const std::string& script) const;
    void lay_floors(const Scene&);
    void animate(float seconds);
    void aim(const Scene&, int width, int height);
    void arrange_layers(const Scene&);
    void put(const Scene&, const std::string& id, const Piece&, int width);
    int picture(const std::string& file, Filter);
    const FrameSheet* sheet(const std::string& file);
    const Chart* map(const std::string& file);
    std::vector<double> numbers(const std::string& id, const Piece&, std::string_view field, std::vector<double> otherwise);
    std::vector<ScriptFunction> functions();

    std::string folder, file, next;                         // `file`: a cena de agora; `next`: a que alguém pediu
    std::vector<std::unique_ptr<Module>> parts;
    std::unique_ptr<Library> library;
    std::unique_ptr<Editor> live;
    Scene whole;                                            // a cena com as peças prontas abertas; só é usada se há alguma
    bool nested = false;                                    // há
    std::optional<size_t> seen, settled;                    // em que mudança da cena `whole` foi montada, e em qual o chão e os scripts ficaram em dia
    std::vector<ScriptFunction> offered;
    std::map<std::string, Input, std::less<>> inputs;
    std::map<std::string, Brain, std::less<>> brains;
    std::map<std::string, Body, std::less<>> bodies;
    std::map<std::string, std::unique_ptr<FrameSheet>> sheets;  // nulo: não abriu
    std::map<std::string, std::unique_ptr<Chart>> maps;
    std::vector<Ground> floors;
    float left = 0;
};
}  // namespace atelie
