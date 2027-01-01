// SPDX-License-Identifier: MIT
// Um jogo 2D rodando: abre a pasta de um projeto, carrega a cena, as imagens, os quadros, os azulejos e os scripts, e anda passo a passo. Aqui não há
// placa de vídeo nem janela: quem mostra é o programa `jogador`. Guia em docs/projeto.md.
#pragma once
#include <array>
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
#include "atelie/language.h"
#include "atelie/match.h"
#include "atelie/project.h"
#include "atelie/quality.h"
#include "atelie/script.h"
#include "atelie/settings.h"
#include "atelie/sprites.h"
#include "atelie/tilemap.h"

namespace atelie {
class Game;
class Sound;

struct GameView {
    int width = 0, height = 0;                              // a tela, em pontos dela
    Area safe;                                              // a parte sem recorte de câmera nem borda de gesto; sem largura, é toda
    float mm = 96 / 25.4f;                                  // quantos pontos cabem num milímetro
    Brush* brush = nullptr;                                 // o que vai pintar: as telas medem a letra por ele antes de saber onde cada coisa cai. Nulo onde não há letra, e aí elas não atendem
    Level level = Level::High;                              // em que nível o programa desenha agora
};
// O que chegou num quadro. Passa por todos os módulos antes de chegar ao jogo.
struct GameFrame {
    Actions& actions;                                       // dedo, teclas e controle, já lidos. O módulo liga as ações dele com número de `Game::FirstFree` em diante
    GameView view;
    float seconds = 0;
    std::optional<Vec2> mouse;                              // onde está o cursor, em pontos da tela. Quem o tem sobre um botão seu o esvazia, e o jogo não o vê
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
    virtual bool holds() const { return false; }            // o jogo tem de esperar já. Perguntado antes de cada passo: a tela que um script abre no meio de um quadro para os passos que faltam dele
    virtual void aim(Game&) {}                              // ao mostrar, com `camera` no lugar e a lista ainda vazia: é onde se balança a câmera. Não mude a cena aqui, nem em `draw`
    virtual void draw(Game&, int /*largura*/, int /*altura*/) {}  // ao mostrar, com a cena toda em `sprites.list`: ponha mais imagens no fim, sem tirar nem trocar de ordem
    virtual void paint(Game&, Brush&, const GameView&) {}   // a cada quadro, por cima da cena
    virtual void close(Game&) {}                            // a cena vai sair, ou o jogo vai fechar: os scripts já saíram, e a cena ainda está lá. O último a abrir fecha primeiro
};
std::vector<std::unique_ptr<Module>> modules(Sound&);       // os que o jogador usa. O som vive mais que eles; com Output::Memory, não se ouve nada e tudo segue igual
std::unique_ptr<Module> physics();                          // a física 2D, que `modules` já traz: docs/fisica-na-cena.md

std::unique_ptr<Module> extensions();                       // as que o projeto liga em `extensoes.usa`, que `modules` também traz: docs/projeto.md, "Extensões"

class Game {
public:
    static constexpr float Step = 1 / 60.f;                 // todo passo dura isto, em qualquer tela: o mesmo jogo anda igual em toda máquina
    static constexpr int MostSteps = 5;                     // de uma vez: se a máquina não dá conta, o jogo anda mais devagar, e não trava
    static constexpr size_t MostScripts = 1000;             // peças com script: a partir daí, as outras ficam sem, com aviso
    static constexpr size_t MostNotices = 10000;            // num passo, dos que nascem de dentro de um script: uma porta que avisa a outra, que avisa a primeira, não prende o jogo
    static constexpr int MostSwaps = 10;                    // de script, para a mesma peça entre dois passos: dois que se trocam um pelo outro não prendem o jogo
    static constexpr const char* Inputs[] = {"esquerda", "direita", "cima", "baixo", "pular", "agir", "voltar"};  // o que o script pergunta em `acao`
    struct Picture { std::string file; Filter filter; int width, height; Pixels made = {}; };  // `width` zero: não abriu. `made`: a que um módulo fez, sem arquivo
    struct Ground { std::string piece; const TileMap* map; Vec2 at; Cells bounds; };  // um mapa de azulejos da cena, e onde fica o lugar 0 0 dele

    struct Figure { Vec2 size, anchor{.5f, .5f}; };         // a imagem de uma peça, em pontos e sem a escala: o tamanho, e o ponto dela que fica no lugar da peça

    static constexpr size_t MostFingers = 10;               // os que o script lê em `dedo`
    static constexpr int Tap = int(std::size(Inputs));      // a ação do toque que vai para as peças
    static constexpr int Pause = Tap + 1;                   // Esc e Start: o evento `pausa`, ou fechar o jogo, se nenhum script o atende
    static constexpr int FirstOwn = Pause + 2;              // as do projeto, em `acoes.NOME`; entre as duas fica a de encher a tela, que é do programa
    static constexpr size_t MostOwn = 32;
    static constexpr int FirstFree = 100;                   // as ações antes desta são do jogador
    static const std::vector<Source>& sources(size_t input);  // de onde vem cada uma das `Inputs`, na ordem, enquanto a pessoa não troca. A primeira é uma tecla

    explicit Game(std::vector<std::unique_ptr<Module>> modules = {});
    ~Game();
    bool open(const std::string& folder, std::string& why);  // falso se não há projeto ou cena que abra; defeito menor vai em `troubles`. Serve para abrir outro depois: nada do anterior passa para ele
    size_t opened() const { return projects; }              // quantos já abriu: mudou, é outro jogo, e o módulo larga o que guardava do anterior
    void go(const std::string& scene) { next = scene; }     // troca de cena no fim do passo; se ela não abre, avisa, e a de antes continua
    void close();                                           // tira os scripts, fecha os módulos e acaba com eles. Chame antes de o motor fechar
    void bind(Actions&) const;                              // liga as `Inputs`, com os números de 0 em diante, ao que `origins` diz agora, e as do projeto
    void update(GameFrame&);                                // um quadro inteiro: os módulos, a entrada do jogo e os passos. Diz em `taken` e `held` o que eles quiseram
    float input(std::string_view name) const { const auto i = inputs.find(name); return i == inputs.end() ? 0 : i->second.value; }  // o mesmo que `acao`, para um módulo; num passo
    bool pressed(std::string_view name) const { const auto i = inputs.find(name); return i != inputs.end() && i->second.pressed; }  // e `apertou`
    void hold(std::string_view input, float value);         // quanto uma das `Inputs` está apertada, de 0 a 1; nome que não há é ignorado
    void advance(float seconds);                            // o tempo que passou de verdade: dá os passos inteiros que cabem nele, até `MostSteps`, e para se um módulo pede que o jogo espere
    void step();                                            // um passo
    // Ao script daquela peça, se ela tem um; o que ainda não começou começa antes de ouvir. Chamado por uma função que um script usou, o aviso espera: chega logo que esse script volta, na ordem
    // dos pedidos. De lá também não se abre, não se fecha nem se anda o jogo, que avisa e não faz; para trocar de cena há o `go`.
    // Devolve quem ouviu: cada script que começa tem um número só dele. Zero: ninguém, ou o aviso ainda espera.
    size_t send(const std::string& piece, std::string_view event, const std::vector<Value>& with = {});
    size_t hearer(const std::string& piece);                // o número do script que ouve agora por ela; zero se não há, se trocou ou se ainda não começou. O trocado acaba aqui: pôr o arquivo de volta começa outro
    bool fell(const std::string& piece) const { const auto i = brains.find(piece); return i == brains.end() || i->second.script->error(); }  // o script dela parou com erro, ou não há
    bool hears(const std::string& piece, std::string_view event) const { const auto i = brains.find(piece); return i != brains.end() && i->second.script->hears(event); }  // ele tem uma função com este nome
    size_t begun() const { return births; }                 // o do último que começou
    void tell(std::string_view event, const std::vector<Value>& with = {});  // a todos os scripts, o da cena também
    bool answers(std::string_view event);                   // algum script da cena tem uma função com esse nome
    void show(int width, int height);                       // enche `sprites` e põe a câmera no lugar, para uma tela deste tamanho

    const std::vector<ScriptFunction>& given() const { return offered; }  // tudo o que os scripts desta cena ganham, depois de todos os `offer`
    void as_script(const std::function<void()>& work);      // faz algo como de dentro de um script: o aviso que nascer dali espera, e não chega por cima de quem o pediu

    void paint(Brush& brush, const GameView& view) { for (const auto& part : parts) part->paint(*this, brush, view); }  // o que os módulos desenham por cima, a cada quadro

    Editor& editor() { return *live; }                      // por onde tudo muda a cena
    const Scene& scene() { return look(); }                 // com as peças prontas abertas. Vale até a próxima mudança: peça de novo, que só se refaz se ela mudou
    const std::vector<Ground>& grounds() const { return floors; }
    const std::string& playing() const { return file; }     // o arquivo da cena de agora, a partir da pasta do projeto
    Figure figure(const std::string& id, const Piece&);     // tamanho zero: ela não tem imagem. Numa folha de quadros, a do primeiro
    bool solid(Vec2 at) const;                              // há ali um lugar do mapa fechado dos quatro lados
    const TileMap* tilemap(const std::string& file) { const Chart* c = map(file); return c ? &c->map : nullptr; }  // um mapa do projeto, que vale até o jogo acabar; nulo, com aviso, se não abre
    void lay_floors() { lay_floors(look()); }               // põe `grounds` em dia já, e não só no fim do passo: para quem acabou de trocar um mapa
    std::string path(const std::string& file) const { return folder + "/" + file; }
    bool inside(const std::string& file);                   // ele fica mesmo na pasta do projeto; se não fica, avisa. Pergunte antes de abrir o que um script ou uma cena pediu
    int picture(const std::string& file, Filter);           // o lugar dela em `pictures`; abre se ainda não está lá
    int picture(const std::string& name, Pixels made, Filter);  // uma feita em memória, de 4 canais: outra a cada chamada, e por isso só uma vez por jogo
    const FrameSheet* sheet(const std::string& file);       // a folha de quadros, que vale até o jogo acabar; nulo, com aviso, se não abre
    void trouble(const std::string& what) { trouble(what, place(), false); }  // avisa um defeito, uma vez só cada um; o jogo segue
    ScriptPlace place() const { return acting ? acting->at() : ScriptPlace{}; }  // onde está o script que chamou a função do motor que roda agora; sem linha, se nenhum
    std::string speaking() const { return acting ? *speaker : ""; }  // a peça do script que está rodando, ou "cena"; vazio se nenhum

    Project project;
    Settings settings;                                      // o que a pessoa escolheu nas opções. O módulo oferece as dele em `offer` e as lê a cada quadro: docs/opcoes-e-idiomas.md
    Languages languages;                                    // os textos do jogo no idioma de agora
    std::vector<Source> origins[std::size(Inputs)];         // as teclas e os botões de cada ação, depois das trocas da pessoa. A primeira é uma tecla
    Sprites sprites;                                        // `Sprite::image` é o lugar em `pictures`
    Camera2D camera;
    std::vector<Picture> pictures;                          // só cresce
    std::vector<std::string> troubles;
    uint64_t seed = fresh_seed();                           // a da partida, para quem sorteia: outra a cada jogo que abre. Para repetir uma partida, ponha a dela antes do primeiro `open`
    ScriptLimits limits;                                    // os de cada script; valem para os que ainda vão abrir
    bool still = false;                                     // quem joga está a caminho de outro mapa: `acao`, `apertou` e `dedo` dizem ao script que nada está apertado. O que segue apertado volta a valer na chegada
    bool over = false;                                      // alguém pediu para fechar o jogo, como o botão de sair de uma tela: quem tem a janela olha a cada quadro
    std::function<void(const std::string&)> says;           // o que os scripts dizem; sem ela, vai para a saída do programa
    std::function<void(const std::string& what, const ScriptPlace&, bool fell)> warns;  // cada defeito novo, e onde; `fell`: um script parou com esse erro
    ScriptDebugger* debugger = nullptr;                     // quem depura os scripts que ainda vão abrir

private:
    struct Input { float value = 0; bool pressed = false, stale = false; };  // `stale`: já estava apertada quando um módulo ficou com a entrada
    struct Point { int id; Vec2 at; bool here = true, seen = false, stale = false; };  // um dedo, em pontos da tela. `here`: ainda encosta; `seen`: um passo já o viu; `stale`: um módulo ficou com ele, até soltar
    struct Brain { std::string file; std::unique_ptr<Script> script; size_t number = 0; };
    struct Body { std::string file; FramePlayer player; };
    struct Notice { std::string piece, event; std::vector<Value> with; size_t* heard = nullptr; };  // `heard`: onde dizer quem ouviu
    struct Chart { TileMap map; Cells bounds; };             // a beira se mede uma vez: é preciso varrer o mapa
    const Scene& look();
    bool enter(const std::string& scene);                   // troca já, e joga fora os scripts: nunca de dentro de um
    void leave();                                           // os scripts e os módulos largam a cena
    void feed(const GameFrame&);
    void feed(const GameFrame&, int action, const std::string& name);  // uma ação, para o script
    void read_own();                                        // as ações que o projeto.toml diz, em `acoes.NOME`
    std::optional<Vec2> finger(size_t number) const;        // onde o dedo está na cena, na camada do mundo; o primeiro é o zero
    Vec2 in_scene(Vec2 pixel) const { return camera.to_scene(pixel, {}, screen.width, screen.height); }
    void touch(Vec2 pixel, const GameView&);                // avisa o script da imagem da frente, com o lugar na cena
    void arrive() { if (!next.empty()) enter(std::exchange(next, {})); }
    void check(const Scene&);
    bool within(const std::string& file) const;             // como `inside`, sem avisar
    bool busy(const char* what);                            // um script está rodando, e isto acabaria com ele: avisa
    void deliver();                                         // entrega os avisos da fila, se nenhum script está rodando
    void settle();                                          // põe em dia com a cena o que é dela: o chão, os scripts que sumiram e a animação que toca
    void refresh();                                         // isso, e começa os scripts que nasceram
    std::string script_of(const std::string& piece) const;  // o arquivo que ela pede agora; vazio se não há
    bool begin(const std::string& piece, const std::string& script);  // lê o script dela, e deixa o começo na frente da fila; falso se não cabe mais um
    void lay_floors(const Scene&);
    void animate(float seconds);
    void aim(const Scene&, int width, int height);
    void arrange_layers(const Scene&);
    void put(const Scene&, const std::string& id, const Piece&, int width);
    const Chart* map(const std::string& file);
    std::vector<double> numbers(const std::string& id, const Piece&, std::string_view field, std::vector<double> otherwise);
    std::vector<ScriptFunction> functions();

    size_t projects = 0, older = 0;                         // `older`: quantas de `pictures` são dos projetos de antes
    uint64_t sown = 0;                                      // a semente do projeto anterior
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
    std::vector<std::pair<std::string, std::vector<Source>>> own;  // as do projeto, na ordem do nome
    std::array<std::optional<Point>, MostFingers> points;   // o lugar na lista é o número do dedo, e não muda enquanto ele encosta
    std::array<bool, MostFingers> lifted{};                 // os que soltaram, até um passo ver
    std::optional<Vec2> mouse;
    GameView screen;                                        // a do último quadro que chegou
    std::array<int, 2> spread{};                            // o tamanho da janela que os scripts conhecem: se muda, ouvem `virou`
    std::map<std::string, Brain, std::less<>> brains;
    std::map<std::string, Body, std::less<>> bodies;
    std::map<std::string, std::unique_ptr<FrameSheet>> sheets;  // nulo: não abriu
    std::map<std::string, std::unique_ptr<Chart>> maps;
    std::deque<Notice> notices;                             // os que esperam o script que está rodando voltar
    std::map<std::string, int, std::less<>> swaps;          // quantas vezes um aviso fez começar o script de cada peça neste passo
    size_t births = 0;
    size_t asked = 0;                                       // quantos já esperaram neste passo
    bool running = false;                                   // há um script rodando
    const Script* acting = nullptr;                         // e qual
    const std::string* speaker = nullptr;
    void trouble(const std::string& what, const ScriptPlace& where, bool fell);
    template <class F> auto act(const Script& who, const std::string& piece, F work) { running = true, acting = &who, speaker = &piece; const auto r = work(); running = false, acting = nullptr; return r; }
    std::vector<Ground> floors;
    struct Drawn { std::string piece; size_t first, end; };
    std::vector<Drawn> touchable;                           // as imagens de `sprites.list` que são de peça com script
    float left = 0;
};
}  // namespace atelie
