// SPDX-License-Identifier: MIT
// O painel dos eventos: montar um evento e uma conversa sem código. À esquerda, a lista; no meio, as páginas em abas e os comandos em português; à direita,
// os campos do que está escolhido, todos tirados da lista única dos comandos. Aqui estão as contas e o desenho com o pincel: cada coisa que se vê é um
// `Spot`, com o que um toque nela faz. Toda mudança é um comando de `EventDesk`, o mesmo do agente, e a recusa dele fica em `message`. Não conhece janela
// nem placa de vídeo. Guia em docs/eventos.md.
//     EventPanel events(editor, "meu-jogo", "cenas/vila.cena.toml");
//     events.paint(brush, body);                           // a cada quadro: monta e desenha
//     if (tapped) events.tap(x, y);                        // no que se viu no quadro passado
//     events.write(typed), events.press(EventPanel::Key::Enter);
#pragma once
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "atelie/brush.h"
#include "atelie/dock.h"
#include "atelie/event_desk.h"
#include "atelie/talk.h"

namespace atelie {
class EventPanel {
public:
    enum class Tab { Events, Pieces, Names, Flaws, Tests };
    enum class Key { Enter, Escape, Tab, Up, Down, Left, Right, Home, End, PageUp, PageDown, Delete };
    struct Held { bool ctrl = false, shift = false, alt = false; };
    struct Spot {
        std::string id;                                     // o nome dele para os testes
        Rect box;
        std::string text;
        bool lit = false;
        std::function<void()> act;
        bool keeps = false;                                 // tocá-lo não fecha o campo aberto
        int line = -1;                                      // é esta linha do evento
        std::string same = {};                              // de que uso se trata
    };

    EventPanel(Editor&, std::string folder, std::string scene);  // o editor vive mais que o painel
    EventDesk desk;

    // ---- o que a janela liga ----
    std::string chosen;                                     // a peça escolhida na cena
    std::function<void(const std::string&)> choose_piece;   // a pessoa escolheu outra por aqui
    std::function<Answer(const std::vector<std::string>&)> run_scene;  // comandos da cena e das fichas; sem isto, o editor direto
    std::function<void()> save_scene;                       // o botão de gravar a cena, que aparece quando uma troca de nome ainda não está nela; sem isto, só o aviso
    int card_changes = 0;                                   // sobe quando o painel cria uma ficha: é a hora de quem usa gravar
    float letter = 18, line = 30;                           // 18 são 12 pontos numa janela de 1280 × 720

    void paint(Brush&, Rect body);
    const std::vector<Spot>& spots() const { return shown; }
    std::string message;                                    // a última recusa, com o motivo, ou o que aconteceu
    bool refused = false;

    bool tap(float x, float y);                             // verdadeiro se era do painel
    bool tap(std::string_view id);                          // o mesmo, pelo nome: falso se ele não está à vista
    void scroll(float x, float y, int lines);               // positivo desce
    void write(const std::vector<char32_t>& typed);         // as letras, como vêm de `TextInput::read`
    void paste(const std::string& text);                    // num campo aberto
    void press(Key k) { press(k, Held()); }
    void press(Key, Held);
    void mark_all();                                        // Ctrl+A num campo aberto: o que se escrever toma o lugar de tudo
    void copy(), cut(), paste_lines(), twice();             // Ctrl+C, X, V e D, no comando escolhido
    void leave();                                           // a vez passou a outro painel: o que se escrevia vale
    void update(float seconds);                             // olha o disco uma vez por segundo, e confere tudo quando a pessoa para
    void look_outside();                                    // o disco, já: `update` o faz a cada segundo, e quem vai desfazer, antes
    void followed(const std::string& what, bool back);      // quem usa desfez, ou refez; sem nome, não havia o quê
    // Ao gravar e ao fechar: o campo aberto vale, e o que não foi para o disco tenta de novo. Por que não deu, ou nada. Com `closing`, a cena não se grava
    // depois, e o nome que ela usa não troca: fica no campo, e `leftover` o conta.
    std::string keep(bool closing = false);
    std::string leftover();                                 // tudo o que a pessoa escreveu e não está no disco nem na cena, e a cena que ficou com nomes velhos, para quem fecha mesmo assim
    const std::vector<std::string>& aside() const { return lost; }  // o que se escrevia em lugares que sumiram
    const GameScreen* talk_box() { return talk.find("conversa"); }  // a caixa da prévia, como a do jogo
    bool typing() const { return open.has_value(); }

    // ---- onde se está ----
    Tab tab = Tab::Events;
    const std::string& event() const { return now; }
    const std::string& page() const { return leaf; }
    int at() const { return row; }                          // o comando escolhido, do zero; −1 é a página
    void show(const std::string& event, const std::string& page = "", int row = -1);
    void go(const std::string& file, int line, const std::string& piece = "");  // ao que um defeito, ou um uso, aponta

private:
    struct Choice { std::string value, title, about; std::function<std::string()> make = {}; };  // `make`: cria antes de escolher; por que não deu, ou nada
    using Give = std::function<std::string(const std::string& text)>;  // usa o que se escreveu; por que não serve, ou nada
    struct Place {                                          // `row`: o comando, do zero, ou um destes
        static constexpr int Page = -1, Menu = -2, Event = -3;
        Tab tab = Tab::Events;
        std::string of, in;
        int row = Page;
        bool draft = false;
        bool operator==(const Place&) const = default;
    };
    struct Open {
        std::string id, text, all;                          // `all`: o valor que há embaixo agora
        size_t caret = 0;
        bool many = false, fresh = true, live = false, marked = false;
        Give give;
        std::vector<Choice> choices;
        std::function<Choice(const std::string&)> create;
        int pick = -1;
        Rect box;
        std::vector<std::pair<size_t, size_t>> lines;
        Place at;
        std::optional<EventLine> seen;                      // o comando dele
        bool changed = false;                               // outro programa mexeu ali, e `theirs` é como ficou
        std::string theirs, why, base;                      // `why`: por que foi recusado; `base`: o que havia antes do texto guardado que se pôs
        std::vector<std::string> kept;                      // os guardados que se puseram aqui
    };
    struct Draft { std::string event, page; int at = 0; bool fresh = true; EventLines lines; std::string why; };  // um comando que ainda não serve
    enum class Look { Plain, Row, Button, Quiet, Tab, Title, Bad };
    struct Wheel { std::string id; Rect box; };

    // o desenho
    void spot(const std::string& id, Rect, const std::string& text, Look, bool lit, std::function<void()> act, int indent = 0, bool keeps = false);
    void label(const std::string&, Color, Rect, float size = 0, Face = Face::Body);
    float paragraph(const std::string&, Color, Rect, float size = 0);  // quebra em linhas; devolve a altura
    std::vector<std::pair<size_t, size_t>> wrap(const std::string&, float width, float size);
    void list(const std::string& id, Rect, size_t count, const std::function<void(size_t, Rect)>& one);
    void clip(size_t quads, size_t spots, Rect);
    // o formulário: tudo um embaixo do outro, e rola
    void form(const std::string& id, Rect, const std::function<void()>& inside);
    void words(const std::string&, bool quiet = true), heading(const std::string&), button(const std::string& id, const std::string& text, std::function<void()> act, bool keeps = false);
    void field(const std::string& id, const std::string& title, const std::string& about, const std::string& text, Give, std::vector<Choice> choices = {}, bool many = false, std::function<Choice(const std::string&)> create = {});
    void field(const std::string& id, const EventField&, const Value*, Give);
    void popup();
    void open_field(const std::string& id, const std::string& text, Give, std::vector<Choice>, bool many, std::function<Choice(const std::string&)>);
    bool commit(), still_there() const;
    void used_up(const Open&), put_back();
    std::optional<int> line_now(const EventLines& was, const EventLines& is, int at) const;
    std::string same_use(const EventUse&) const;
    void go_to(const Flaw&), recheck();
    void meet(const std::string& text, const Give&), set_aside(), set_aside(const std::string& text);
    std::string search(const std::string& what, const std::string& title);
    void touch(Spot), follow(bool outside), again(bool outside), remember();
    Place here() const;
    std::vector<const Choice*> matching() const;
    void pick(const Choice&);

    // as partes
    void paint_events(Rect), paint_pieces(Rect), paint_names(Rect), paint_flaws(Rect), paint_tests(Rect);
    void paint_commands(Rect), paint_tabs(Rect), paint_tools(Rect), paint_menu(), paint_line(), paint_page(), paint_event(), paint_piece();
    void paint_look(const EventPage&, const std::function<Give(const std::string&, const EventField&)>&);
    struct Said { std::string text, who, face; std::vector<std::string> options; bool number = false; };
    Said said(const Arguments& own, const std::function<std::string(const std::string&)>& words) const;
    void paint_talk(Rect), paint_talk_bar(Rect, bool last_page, bool short_of), paint_words(const std::string& id, const EventField&, const std::string& text, Give);
    bool talks() const;
    const EventFile* file() const;
    const EventPage* sheet() const;
    const EventLine* picked() const;                        // o comando escolhido, ou o que está pela metade
    const EventPage* page_of(const std::string& event, const std::string& page) const;
    const EventLine* marked() const;                        // o mesmo, se é dele que as teclas falam: com o título escolhido, nenhum
    bool drafting() const;                                  // o que se vê à direita é o que está pela metade
    std::vector<Choice> choices(const EventField&);
    std::function<Choice(const std::string&)> maker(const EventField&);

    // o que se faz
    bool run(const std::vector<std::string>& lines);        // no evento aberto; diz em `message`
    Answer on_scene(const std::vector<std::string>& lines);
    std::string say(const Answer&);
    std::string head() const;                               // a linha `evento nome=...` de antes dos comandos
    void put_line(EventLine);
    void insert(EventLines), put_part(const std::string& name), start(const EventCommand&), erase(), move(bool up);
    void new_event(const std::string& title, const std::string& piece), new_page(), link(const std::string& piece, const std::string& event);
    void new_piece();
    std::string new_item(const std::string& title, std::string& id);
    std::string rename(const std::string& kind, const std::string& from, const std::string& to);
    void select(int row);
    void test(const std::string& event);
    const std::string* wrong(int line) const;               // o defeito desta linha do evento aberto

    Editor& editor;
    Brush* brush = nullptr;
    Rect area;
    std::vector<Spot> shown;
    std::vector<Wheel> wheels;
    std::map<std::string, float> rolled, tall;              // de cada lista e de cada formulário: quanto andou, e a altura do que há dentro
    std::map<std::string, size_t> to_reveal;
    std::vector<std::string> order, last_order;             // os campos do formulário, para o Tab
    std::string wanted;                                     // o campo que abre sozinho quando aparecer
    Rect column;                                            // do formulário que se monta: o que falta dele
    std::optional<Open> open;
    std::optional<Draft> draft;
    struct Last { size_t version = 0; std::string event, page, draft_at; EventLines lines, drafted; } last;  // a página como se viu por último, para achar cada linha depois de uma mudança de fora
    std::vector<std::string> lost;
    size_t lost_at = 0;                                     // o que se vê no rodapé
    int put_at = -1;                                        // onde o último comando novo entrou
    bool drawn = false, from_outside = false;               // o campo aberto apareceu neste quadro; o que se desenha agora veio de outro programa
    const EventCommand* first_found = nullptr;              // do menu dos comandos
    bool on_draft = false, menu = false, about_event = false, own_here = false;  // `own_here`: os campos que se montam são do evento, e neles cabe um valor da peça
    std::string now, leaf, kind, name;                      // o evento e a página; a chave ou a variável
    int row = -1;
    size_t first_tab = 0;
    std::map<std::string, std::string> searches;
    EventLines board;                                       // o que se copiou
    Flaws flaws;
    std::map<std::pair<std::string, int>, std::string> flaw_at;
    size_t checked = 0;
    float idle = 0, since = 0;
    std::string report;
    Screens talk;
    std::string talk_of, language;
    std::vector<TalkPage> talk_split;
    Said talk_said;
    int talk_page_at = 0;
    std::map<std::string, int> figures;
};
}  // namespace atelie
