// SPDX-License-Identifier: MIT
// As telas do jogo abertas: onde cada coisa cai em qualquer tamanho de janela, quem tem o foco e o que foi acionado por dedo, mouse, teclado ou controle.
// Só contas: quem desenha é `draw_screens`, e quem traz a entrada do motor é `ScreenKeys`. Tudo em unidades do pincel. O guia é docs/telas.md.
#pragma once
#include <functional>

#include "atelie/brush.h"
#include "atelie/screen.h"
#include "atelie/sprites.h"

namespace atelie {
// As cores e os tamanhos de todas as telas, num lugar só. O jogo troca pelos dele.
struct ScreenTheme {
    Color chosen = hex(0x6FDC8C), hint = hex(0x58B7FF);     // as marcas de um botão-figura e de uma imagem
    Color veil = hex(0x05070A), box = hex(0x1B2130, .96f), line = hex(0x4A5876), control = hex(0x2A3349), pressed = hex(0x3E4C6E);
    Color text = hex(0xF2EEE2), quiet = hex(0xAEB6C6), accent = hex(0xF0B64A), on_accent = hex(0x1B1406);
    float row = 72;                                         // a altura de um botão, e de tudo o que se toca
    float body = 30, title = 54, small = 23;                // as letras
    float gap = 14, pad = 28, margin = 28, radius = 10;     // entre uma coisa e outra, dentro da caixa, da caixa à borda da área segura
    float finger_mm = 9;                                    // o menor alvo, de verdade: na tela pequena tudo cresce até `row` ter este tamanho
    float narrow = 130;                                     // lado a lado com menos que isto para cada um, vira um embaixo do outro
};

// A janela deste quadro. `safe` é a parte sem o recorte da câmera nem as bordas de gesto: quem diz é a plataforma.
struct ScreenSpace {
    float width = 1920, height = 1080;
    Region safe{0, 0, 1920, 1080};
    float scale = 1;                                        // pontos da tela por unidade
    float mm = 96 / 25.4f;                                  // unidades por milímetro
    std::function<Vec2(const std::string&, float height)> measure;  // largura e altura de uma linha de texto
};

// O que chegou neste quadro. As teclas dizem se estão apertadas: quem acha o começo da batida, e a repete quando fica, é `Screens`.
struct ScreenInput {
    std::optional<Vec2> finger;                             // o dedo, ou o mouse apertado
    std::optional<Vec2> mouse;                              // onde está o cursor
    int x = 0, y = 0;                                       // −1, 0 ou 1; para baixo é positivo
    bool confirm = false, back = false, previous = false, next = false;  // os dois últimos trocam de aba
    float wheel = 0;                                        // positivo desce
    float seconds = 0;
    bool lost = false;                                      // a janela perdeu a vez: o que foi solto não conta
};

// O que foi acionado. `value`: o botão manda true; a lista, a linha, contada do um; as abas, o nome da aba; os outros, o valor novo.
struct ScreenEvent { std::string screen, control; Value value; };

// Uma figura que o pincel já tem, e que pedaço dela.
struct ScreenPicture { int picture = 0; Brush::Cut cut{}; };

class Screens {
public:
    ScreenTheme theme;
    ScreenSpace space;
    // Do nome escrito em `figura`, como "arte/pecas.png", para a figura do pincel; nada se não há. Quem hospeda as telas a dá uma vez. É chamada a cada
    // desenho, para cada figura: guarde o que já abriu.
    std::function<std::optional<ScreenPicture>(const std::string& name)> figure;

    // Do texto escrito numa tela para o que aparece: é por aqui que "@menu.jogar" vira a frase no idioma de agora. Sem ela, aparece o que está escrito.
    std::function<std::string(const std::string&)> words;
    std::string say(const std::string& written) const { return words && written.starts_with('@') ? words(written) : written; }

    void put(const std::string& name, GameScreen);          // guarda, sem abrir; a de mesmo nome é trocada
    std::vector<std::string> load(const std::string& folder);  // guarda todo NOME.tela.toml da pasta; devolve os defeitos, com o arquivo e a linha
    GameScreen* find(std::string_view name);
    std::string open(const std::string& name);              // por cima das outras; a que já está aberta vem para cima. Devolve por que não deu, ou nada
    bool close(std::string_view name = {});                 // sem nome, a de cima
    void clear() { known.clear(), opened.clear(), release_all(); }  // esquece todas, abertas e guardadas
    std::string top() const { return opened.empty() ? "" : opened.back().name; }
    bool is_open(std::string_view name) const;
    bool grabs() const { return keys() >= 0; }              // há uma tela que fica com a entrada: o jogo espera
    std::string holder() const { return grabs() ? opened[size_t(keys())].name : ""; }  // que tela fica com ela

    std::vector<ScreenEvent> update(const ScreenInput&);    // uma vez por quadro
    std::vector<Region> touch_areas() const;                // onde o dedo é das telas quando nenhuma prende: os botões do placar

    // ---- onde cada coisa está ----
    struct Spot {
        std::string id;
        Control::Kind kind;
        Region all;                                         // pode passar da caixa que rola
        Region seen;                                        // o pedaço que aparece; vazio se nenhum
        int box = -1;                                       // a caixa de fora, em `Shown::spots`
        float content = 0;                                  // da caixa e da lista: a altura do que há dentro; se passa do espaço, rola
        Region view;                                        // e o espaço
        float row = 0;                                      // da lista: a altura de uma linha
        float letter = 0;                                   // do texto, e da lista que quebra
        std::vector<std::string> lines;                     // as do texto; da lista que quebra, uma por item, com \n onde ela quebra
        std::vector<std::pair<std::string, Region>> tabs;
        int holder = -1, line = 0, column = 0;              // dentro de uma grade ou de uma fileira: qual, em `Shown::spots`, e em que casa
        std::string front;                                  // das abas: a que aparece
        bool rolls() const { return content > view.h + .5f; }
    };
    struct Shown {
        std::string name;
        std::vector<Spot> spots;                            // a caixa antes do que está nela
        std::string focus, first;                           // `first`: o `comeca` que já se seguiu. Mudou com a tela aberta, o foco vai para ele
        std::map<std::string, float, std::less<>> rolled;   // quanto cada caixa e cada lista andou
        std::map<std::string, int, std::less<>> rows;       // em que linha o foco está, em cada lista
        std::map<std::string, int, std::less<>> chosen;     // a linha escolhida da última conta: mudou por fora, a lista vai até ela
        std::string revealed, focus_in;                     // quem já foi trazido à vista, e a caixa de quem tem o foco
        Region focus_at, window;                            // onde ele estava, e em que janela: se ele some, o foco passa ao vizinho
        const Spot* find(std::string_view id) const { for (const Spot& s : spots) if (s.id == id) return &s; return nullptr; }
    };
    void arrange();                                         // refaz as contas; `update` e o desenho já chamam
    const std::vector<Shown>& shown() const { return opened; }  // de baixo para cima
    const Shown* focused() const { return keys() < 0 || !show_focus ? nullptr : &opened[size_t(keys())]; }  // a tela em que o foco aparece
    bool is_pressed(const Shown& s, std::string_view id) const { return press.on && !press.rolling && press.inside && press.screen == s.name && press.id == id; }
    float unit() const;                                     // por quanto se multiplicam as medidas do tema e dos arquivos nesta janela
    Region track(const Region& slider) const;               // por onde o controle deslizante corre

private:
    int keys() const;                                       // a tela que recebe as teclas, ou −1
    void release_all() { held = ScreenInput{.x = 2, .y = 2, .confirm = true, .back = true, .previous = true, .next = true}, press = {}, ignore_finger = true; }
    void lay(Shown&);
    bool aside(const Control& box) const;                   // o que está na caixa vai lado a lado
    float tall(const GameScreen&, const Control&, float width);
    float row_of(const Control& list, float width, std::vector<std::string>* lines = nullptr);  // a altura de cada linha dela; `lines`: como cada uma quebrou
    void place(const GameScreen&, Shown&, const Control&, Region, int box, Region clip);
    void hold(const GameScreen&, Shown&, const Control&, Region, int box, Region clip);  // a grade e a fileira
    struct Cells { float w, h, gap; };
    Cells cells(const Control& grid, float width) const;
    Vec2 card(const Control&, float width) const;           // o tamanho de uma figura na fileira
    const std::vector<std::string>& wrap(const std::string&, float letter, float width);
    void roll(Shown&, const Spot&, float by);
    void reveal(Shown&, const std::string& id);
    bool in_sight(const Shown&) const;                      // aparece ao menos metade de quem tem o foco; na lista, metade da linha
    void step(Shown&, int x, int y, std::vector<ScreenEvent>&);
    void act(Shown&, const std::string& id, std::optional<Vec2> at, std::vector<ScreenEvent>&);
    void slide(Shown&, const Spot&, double value, std::vector<ScreenEvent>&);
    void turn_tab(Shown&, const std::string& id, int by, std::vector<ScreenEvent>&);
    struct Hit { Shown* screen = nullptr; const Spot *spot = nullptr, *roller = nullptr; };
    Hit hit(Vec2);                                          // o que está sob o ponto: para apertar, mover, soltar e para o mouse
    void touch(const ScreenInput&, std::vector<ScreenEvent>&);

    std::map<std::string, GameScreen, std::less<>> known;
    std::vector<Shown> opened;
    bool low = false;                                       // da tela que se arruma agora: uma coluna não cabe na altura, e `linha_baixa` vale
    float squeeze = 1;                                      // da tela que se arruma agora: quanto as grades e as fileiras encolhem para tudo caber
    std::map<std::tuple<std::string, float, float, float>, std::vector<std::string>> wrapped;
    struct { bool on = false, rolling = false, sliding = false, inside = false; std::string screen, id, roller; Vec2 from, at; } press;
    ScreenInput held;                                       // como as teclas estavam no quadro anterior
    float repeat = 0;
    std::optional<Vec2> mouse_was;
    bool show_focus = true, ignore_finger = false;
};
}  // namespace atelie
