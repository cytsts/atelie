// SPDX-License-Identifier: MIT
// A arrumação dos painéis de uma janela: uma árvore de divisões, lado a lado ou em pilha, com abas em cada folha. Aqui estão só as contas: onde fica
// cada painel, onde cai o que se arrasta, até onde a divisória anda, e o arquivo de texto que guarda tudo. Não conhece janela nem placa de vídeo; quem
// desenha é `dock_view.h`. Guia em docs/paineis.md.
//     Dock dock({{"cena", "Cena"}, {"vista", "Vista"}}, "atelie-paineis 1\nlado 0.25\nabas 0 cena\nabas 0 vista\n");
//     dock.load(folder);                                  // a de antes; se não houver, ou estiver estragada, fica a padrão
//     dock.place({0, 0, 1920, 1080});                     // a cada quadro, com o tamanho da janela
//     if (dock.drag(held, from_x, from_y, x, y)) dock.save(folder);
#pragma once
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace atelie {
struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    bool has(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};
enum class Side { Left, Right, Top, Bottom, Middle };       // `Middle`: no mesmo lugar, como mais uma aba

class Dock {
public:
    struct Panel { std::string id, title; };                // `id` vai para o arquivo e não tem espaço; `title` é o que aparece na aba
    // Um lugar da janela, com uma aba por painel que mora nele.
    struct Pane {
        Rect all, bar, body;                                // tudo, a faixa das abas e o miolo do painel escolhido
        std::vector<std::string> tabs;
        int active = 0;
        Rect tab(int i) const;                              // as abas dividem a faixa, e nenhuma passa de `tab_width`
        float tab_width = 0;
    };
    struct Divider { Rect rect; bool stacked = false; };    // `stacked`: separa o de cima do de baixo, e anda na vertical
    struct Drop { bool valid = false; std::string beside; Side side = Side::Middle; Rect rect; };  // `beside` vazio é a borda da janela

    inline static const std::string Header = "atelie-paineis 1\n", File = "paineis.txt";
    static constexpr size_t MaxFile = 1 << 16;              // arquivo maior que isto não é uma arrumação
    // As medidas, na unidade de quem chama `place`. O mínimo é de cada lugar, sem contar a faixa das abas.
    float bar = 34, gap = 6, grip = 4, edge = 16, tab_width = 190, min_width = 160, min_height = 120;

    // `standard` é a arrumação padrão, escrita como o arquivo. Painel que faltar nela entra como aba do primeiro lugar;
    // o que faltar num arquivo lido, junto de quem divide o lugar com ele na padrão.
    Dock(std::vector<Panel> panels, std::string standard);
    ~Dock();

    // ---- guardar e ler ----
    std::string write() const;
    bool read(const std::string& text);                     // falso se não se entende ou é de outra versão: aí nada muda
    bool save(const std::filesystem::path& folder) const;   // em <folder>/paineis.txt, criando a pasta; falso se não deu para gravar
    bool load(const std::filesystem::path& folder);         // falso se não havia arquivo que se entenda: aí fica a arrumação padrão
    void reset();                                           // volta à arrumação padrão

    // ---- onde está cada coisa ----
    void place(Rect area);                                  // a cada mudança de tamanho; pode ser a cada quadro
    const std::vector<Pane>& panes() const { return placed; }
    const std::vector<Divider>& dividers() const { return bars; }
    const Pane* pane(const std::string& panel) const;       // o lugar onde o painel mora; nulo se não há painel com esse nome
    const std::string& title(const std::string& panel) const;

    // ---- mudar ----
    // Tira o painel de onde está e o encaixa ao lado de `beside`, ou na borda da janela se `beside` for vazio. Falso, sem mudar nada, se não faz sentido.
    bool dock(const std::string& panel, const std::string& beside, Side);
    bool select(const std::string& panel);                  // traz a aba dele para a frente; verdadeiro se ela não estava

    // ---- o ponteiro: mouse ou dedo ----
    bool tap(float x, float y);                             // um toque: escolhe a aba. Verdadeiro se a arrumação mudou
    // A cada quadro, com o arrasto como vem de `Actions::drag`: `held` enquanto dura, onde começou e onde está. Quem começa numa divisória a leva;
    // quem começa numa aba leva o painel, e o solta em `aim()`. Verdadeiro no quadro em que a arrumação mudou: é a hora de guardar. A aba levada fica
    // à frente só enquanto dura o arrasto: se ela não cai em outro lugar, volta a que estava, e nada mudou.
    bool drag(bool held, float from_x, float from_y, float x, float y);
    void cancel();                                          // larga o que estiver sendo arrastado: a divisória volta para onde estava, e a aba que estava à frente, também
    const std::string& carried() const { return carrying; } // o painel que está sendo arrastado; vazio se nenhum
    const Drop& aim() const { return target; }              // onde ele cai se for solto agora; `valid` falso se ali não cabe
    Drop aim_at(const std::string& panel, float x, float y) const;  // o mesmo, para um painel e um ponto quaisquer
    float pointer_x = 0, pointer_y = 0;                     // onde o arrasto está

private:
    struct Node;
    struct Size { float w, h; };
    static std::unique_ptr<Node> tree(const std::string& text);  // o arquivo inteiro; nulo se não se entende
    static std::unique_ptr<Node> parse(const std::vector<std::vector<std::string>>& lines, size_t& at, int depth);
    static void emit(const Node&, int depth, std::string& out);
    static Node* find(Node* top, const std::string& panel);  // o lugar onde o painel mora
    static Node* parent_of(Node* top, const Node* child);
    std::unique_ptr<Node>& slot(Node*);                     // quem segura este nó: a raiz ou o pai dele
    Size least(const Node&) const;                          // o menor tamanho em que cabem todos os que estão ali
    void arrange(Node&, Rect);
    void resize(float x, float y);
    bool known(const std::string& panel) const;

    std::vector<Panel> panels;
    std::string standard;
    std::unique_ptr<Node> root;
    Rect area;
    std::vector<Pane> placed;
    std::vector<Divider> bars;
    std::vector<Node*> split_of;                            // de quem é cada divisória, na ordem de `bars`
    enum class Mode { Idle, Sizing, Carrying, Ignored } mode = Mode::Idle;
    Node* sizing = nullptr;
    float share_before = 0;                                 // a parte que a divisória tinha, para voltar se o arrasto for largado
    std::string carrying, front_before;                     // `front_before`: a aba que estava à frente onde o painel levado mora, para voltar se ele não sair dali
    Drop target;
};
}  // namespace atelie
