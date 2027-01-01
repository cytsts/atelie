// SPDX-License-Identifier: MIT
// Um jogo 2D rodando: abre a pasta de um projeto, carrega a cena, as imagens, os quadros, os azulejos e os scripts, e anda passo a passo. Aqui não há
// placa de vídeo nem janela: quem mostra é o programa `jogador`. Guia em docs/projeto.md.
#pragma once
#include <deque>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "atelie/actions.h"
#include "atelie/frames.h"
#include "atelie/image.h"
#include "atelie/match.h"
#include "atelie/project.h"
#include "atelie/script.h"
#include "atelie/sprites.h"
#include "atelie/tilemap.h"

namespace atelie {
class Game;
class Sound;

struct GameView { int width = 0, height = 0; Area safe; };   // a tela, em pontos dela. `safe`: a parte sem recorte de câmera nem borda de gesto; sem largura, é toda
// O que chegou num quadro. Passa por todos os módulos antes de chegar ao jogo.
struct GameFrame {
    Actions& actions;                                       // dedo, teclas e controle, já lidos. O módulo liga as ações dele com número de `Game::FirstFree` em diante
    GameView view;
    float seconds = 0;
    std::optional<Vec2> mouse;                              // onde está o cursor, em pontos da tela
    bool taken = false;                                     // um módulo ficou com a entrada deste quadro: o jogo não a vê, e Esc não fecha. O que ficou apertado só vale de novo depois de solto
    bool held = false;                                      // o jogo espera: nem entrada, nem passo
};

// O que se liga ao jogo sem mexer nele: som, telas, física 2D, sorteio. Cada um é um módulo, e a lista está em `jogador/src/modules.cpp`.
// Numa cena: offer, open, depois input, before e step quantas vezes for, e close. O módulo nasce antes da primeira e morre depois da última, com o motor ainda aberto.
class Module {
public:
    virtual ~Module() = default;
    virtual void offer(Game&, std::vector<ScriptFunction>&) {}  // põe na lista as funções que os scripts ganham. Os limites delas o jogo confere
    virtual void open(Game&) {}                             // uma cena acabou de abrir, e nenhum script dela rodou ainda
    virtual void input(Game&, GameFrame&) {}                // a cada quadro, antes dos scripts, também com o jogo à espera. Quem pinta por cima recebe antes
    virtual void before(Game&, float /*segundos*/) {}       // a cada passo, antes dos scripts: é onde o relógio do jogo anda. Com o jogo à espera, não há passo
    virtual void step(Game&, float /*segundos*/) {}         // a cada passo, depois dos scripts e antes da câmera
    virtual void aim(Game&) {}                              // ao mostrar, com `camera` no lugar e a lista ainda vazia: é onde se balança a câmera. Não mude a cena aqui, nem em `draw`
    virtual void draw(Game&, int /*largura*/, int /*altura*/) {}  // ao mostrar, com a cena toda em `sprites.list`: ponha mais imagens no fim, sem tirar nem trocar de ordem
    virtual void paint(Game&, Brush&, const GameView&) {}   // a cada quadro, por cima da cena
    virtual void close(Game&) {}                            // a cena vai sair, ou o jogo vai fechar: os scripts já saíram, e a cena ainda está lá. O último a abrir fecha primeiro
};
std::vector<std::unique_ptr<Module>> modules(Sound&);       // os que o jogador usa. O som vive mais que eles; com Output::Memory, não se ouve nada e tudo segue igual

class Game {
public:
    static constexpr float Step = 1 / 60.f;                 // todo passo dura isto, em qualquer tela: o mesmo jogo anda igual em toda máquina
    static constexpr int MostSteps = 5;                     // de uma vez: se a máquina não dá conta, o jogo anda mais devagar, e não trava
    static constexpr size_t MostScripts = 1000;             // peças com script: a partir daí, as outras ficam sem, com aviso
    static constexpr size_t MostNotices = 10000;            // num passo, dos que nascem de dentro de um script: uma porta que avisa a outra, que avisa a primeira, não prende o jogo
    static constexpr const char* Inputs[] = {"esquerda", "direita", "cima", "baixo", "pular", "agir", "voltar"};  // o que o script pergunta em `acao`
    struct Picture { std::string file; Filter filter; int width, height; Pixels made = {}; };  // `width` zero: não abriu. `made`: a que um módulo fez, sem arquivo
    struct Ground { std::string piece; const TileMap* map; Vec2 at; Cells bounds; };  // um mapa de azulejos da cena, e onde fica o lugar 0 0 dele

    static constexpr int Tap = int(std::size(Inputs));      // a ação do toque que vai para as peças
    static constexpr int FirstFree = 100;                   // as ações antes desta são do jogador
    static const std::vector<Source>& sources(size_t input);  // de onde vem cada uma das `Inputs`, na ordem. A primeira é uma tecla

    explicit Game(std::vector<std::unique_ptr<Module>> modules = {});
    ~Game();
    bool open(const std::string& folder, std::string& why);  // falso se não há projeto ou cena que abra; defeito menor vai em `troubles`
    void go(const std::string& scene) { next = scene; }     // troca de cena no fim do passo; se ela não abre, avisa, e a de antes continua
    void close();                                           // tira os scripts, fecha os módulos e acaba com eles. Chame antes de o motor fechar
    void bind(Actions&) const;                              // liga as `Inputs`, com os números de 0 em diante
    void update(GameFrame&);                                // um quadro inteiro: os módulos, a entrada do jogo e os passos. Diz em `taken` e `held` o que eles quiseram
    void hold(std::string_view input, float value);         // quanto uma das `Inputs` está apertada, de 0 a 1; nome que não há é ignorado
    void advance(float seconds);                            // o tempo que passou de verdade: dá os passos inteiros que cabem nele, até `MostSteps`
    void step();                                            // um passo
    // Ao script daquela peça, se ela tem um. Chamado por uma função que um script usou, o aviso espera: chega logo que esse script volta, na ordem
    // dos pedidos. De lá também não se abre, não se fecha nem se anda o jogo, que avisa e não faz; para trocar de cena há o `go`.
    void send(const std::string& piece, std::string_view event, const std::vector<Value>& with = {});
    void tell(std::string_view event, const std::vector<Value>& with = {});  // a todos os scripts, o da cena também
    void show(int width, int height);                       // enche `sprites` e põe a câmera no lugar, para uma tela deste tamanho

    void paint(Brush& brush, const GameView& view) { for (const auto& part : parts) part->paint(*this, brush, view); }  // o que os módulos desenham por cima, a cada quadro

    Editor& editor() { return *live; }                      // por onde tudo muda a cena
    const Scene& scene() { return look(); }                 // com as peças prontas abertas. Vale até a próxima mudança: peça de novo, que só se refaz se ela mudou
    const std::vector<Ground>& grounds() const { return floors; }
    bool solid(Vec2 at) const;                              // há ali um azulejo de terreno sólido
    std::string path(const std::string& file) const { return folder + "/" + file; }
    bool inside(const std::string& file);                   // ele fica mesmo na pasta do projeto; se não fica, avisa. Pergunte antes de abrir o que um script ou uma cena pediu
    int picture(const std::string& file, Filter);           // o lugar dela em `pictures`; abre se ainda não está lá
    int picture(const std::string& name, Pixels made, Filter);  // uma feita em memória, de 4 canais: outra a cada chamada, e por isso só uma vez por jogo
    const FrameSheet* sheet(const std::string& file);       // a folha de quadros, que vale até o jogo acabar; nulo, com aviso, se não abre
    void trouble(const std::string& what);                  // avisa um defeito, uma vez só cada um; o jogo segue

    Project project;
    Sprites sprites;                                        // `Sprite::image` é o lugar em `pictures`
    Camera2D camera;
    std::vector<Picture> pictures;                          // só cresce
    std::vector<std::string> troubles;
    uint64_t seed = fresh_seed();                                          // a da partida, para quem sorteia: outra a cada jogo que abre. Para repetir uma partida, ponha a dela antes de `open`
    ScriptLimits limits;                                    // os de cada script; valem para os que ainda vão abrir
    bool over = false;                                      // alguém pediu para fechar o jogo, como o botão de sair de uma tela: quem tem a janela olha a cada quadro
    std::function<void(const std::string&)> says;           // o que os scripts dizem; sem ela, vai para a saída do programa

private:
    struct Input { float value = 0; bool pressed = false, stale = false; };  // `stale`: já estava apertada quando um módulo ficou com a entrada
    struct Brain { std::string file; std::unique_ptr<Script> script; };
    struct Body { std::string file; FramePlayer player; };
    struct Notice { std::string piece, event; std::vector<Value> with; };
    struct Chart { TileMap map; Cells bounds; };             // a beira se mede uma vez: é preciso varrer o mapa
    const Scene& look();
    bool enter(const std::string& scene);                   // troca já, e joga fora os scripts: nunca de dentro de um
    void leave();                                           // os scripts e os módulos largam a cena
    void feed(const GameFrame&);
    void touch(Vec2 pixel, const GameView&);                // avisa o script da imagem da frente, com o lugar na cena
    void arrive() { if (!next.empty()) enter(std::exchange(next, {})); }
    void check(const Scene&);
    bool within(const std::string& file) const;             // como `inside`, sem avisar
    bool busy(const char* what);                            // um script está rodando, e isto acabaria com ele: avisa
    void deliver();                                         // entrega os avisos da fila, se nenhum script está rodando
    void settle();                                          // põe em dia com a cena o que é dela: o chão, os scripts que sumiram e a animação que toca
    void refresh();                                         // isso, e começa os scripts que nasceram
    bool has_script(const std::string& piece, const std::string& script) const;
    void lay_floors(const Scene&);
    void animate(float seconds);
    void aim(const Scene&, int width, int height);
    void arrange_layers(const Scene&);
    void put(const Scene&, const std::string& id, const Piece&, int width);
    const Chart* map(const std::string& file);
    std::vector<double> numbers(const std::string& id, const Piece&, std::string_view field, std::vector<double> otherwise);
    std::vector<ScriptFunction> functions();

    std::string folder, file, next;                         // `file`: a cena de agora; `next`: a que alguém pediu
    std::vector<std::unique_ptr<Module>> parts;
    std::optional<Cards> dealt;                             // as fichas da pasta do projeto, até a primeira cena as receber. Daí em diante são as do editor, e passam de uma cena para a outra
    std::unique_ptr<Library> library;
    std::unique_ptr<Editor> live;
    Scene whole;                                            // a cena com as peças prontas abertas; só é usada se há alguma
    bool nested = false;                                    // há
    std::optional<size_t> seen, settled, started;           // em que mudança da cena `whole` foi montada, em qual o resto ficou em dia, e até qual os scripts começaram
    std::vector<ScriptFunction> offered;
    std::map<std::string, Input, std::less<>> inputs;
    std::map<std::string, Brain, std::less<>> brains;
    std::map<std::string, Body, std::less<>> bodies;
    std::map<std::string, std::unique_ptr<FrameSheet>> sheets;  // nulo: não abriu
    std::map<std::string, std::unique_ptr<Chart>> maps;
    std::deque<Notice> notices;                             // os que esperam o script que está rodando voltar
    size_t asked = 0;                                       // quantos já esperaram neste passo
    bool running = false;                                   // há um script rodando
    std::vector<Ground> floors;
    struct Drawn { std::string piece; size_t first, end; };
    std::vector<Drawn> touchable;                           // as imagens de `sprites.list` que são de peça com script
    float left = 0;
};
}  // namespace atelie
