// SPDX-License-Identifier: MIT
// As telas do jogo sem janela nem placa de vídeo: o arquivo e os defeitos dele, onde cada coisa cai em janelas de todo tamanho, e a mesma tela usada
// por dedo, mouse, teclado e controle, com a entrada passando pelas ações do motor. E o script, que monta uma tela e recebe o que foi acionado.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>

#include "atelie/image.h"
#include "atelie/screen_keys.h"
#include "atelie/screen_script.h"
#include "atelie/screen_view.h"

// Outro módulo com tipos dos mesmos nomes: se os das telas saíssem do arquivo deles, o ligador juntaria os dois, e estes seriam chamados no lugar.
namespace atelie {
static int stolen = 0;
struct Field { ~Field(); };
struct Painter { void paint(const Screens::Spot&, const Control&); };
Field::~Field() { stolen++; }
void Painter::paint(const Screens::Spot&, const Control&) { stolen++; }
}  // namespace atelie

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool has(const Region& r, Vec2 p) { return p.x >= r.x && p.x < r.x + r.w && p.y >= r.y && p.y < r.y + r.h; }
static bool has(const std::string& text, const std::string& part) { return text.find(part) != text.npos; }
static std::string slurp(const std::string& path) { const auto b = load_file(path); return {b.begin(), b.end()}; }
static Brush brush;
static std::string font;

static const char* const Sample = R"(# uma de cada
[tela]
formato = 1
comeca = "iniciar"
volta = "sair"

[caixa]
tipo = "caixa"
largura = 800

[titulo]
tipo = "texto"
em = "caixa"
texto = "Ação, João e a Maçã"   # com acento
tamanho = "titulo"

[iniciar]
tipo = "botao"
em = "caixa"
texto = "Iniciar"

[partes]
tipo = "abas"
em = "caixa"

[um]
tipo = "aba"
em = "partes"
texto = "Um"

[fases]
tipo = "lista"
em = "um"
itens = ["Praia", "Gruta", "Morro", "Vila", "Farol", "Cais", "Mangue", "Recife"]
linhas = 3

[dois]
tipo = "aba"
em = "partes"
texto = "Dois"

[volume]
tipo = "deslizante"
em = "dois"
texto = "Volume"
de = 0
ate = 1
passo = 0.1
valor = 0.5

[mudo]
tipo = "ligar"
em = "dois"
texto = "Mudo"

[sair]
tipo = "botao"
em = "caixa"
texto = "Sair"
)";

static GameScreen sample() {
    Flaws flaws;
    auto s = GameScreen::read_file(Sample, flaws);
    for (const Flaw& f : flaws) check(false, "a tela de exemplo: " + f.say());
    return s.value_or(GameScreen{});
}

static std::string order(const GameScreen& s, const std::string& in) { std::string o; for (const Control& c : s.controls()) if (c.parent == in) o += c.id; return o; }

// ---- o arquivo ----
static void file() {
    const GameScreen s = sample();
    check(s.controls().size() == 10 && s.first == "iniciar" && s.back == "sair" && s.find("titulo")->text("texto") == "Ação, João e a Maçã", "o arquivo vira a tela, na ordem, com acento");
    check(*s.read("volume", "valor") == Value(.5) && *s.read("fases", "escolhido") == Value(0) && *s.read("caixa", "ancora") == Value("centro") && !s.read("titulo", "valor") && *s.read("tela", "prende") == Value(true), "cada campo se lê, e o que ninguém disse vem com o valor de costume");
    const struct { const char *from, *to, *says; int line; } Wrong[] = {
        {"formato = 1", "formato = 2", "mais novo", 3},
        {"comeca = \"iniciar\"", "comeca = \"titulo\"", "se aciona", 4},
        {"largura = 800", "largura = \"800\"", "é um número", 9},
        {"largura = 800", "larguro = 800", "não tem este campo; tem", 9},
        {"tipo = \"texto\"", "tipo = \"texo\"", "o tipo é um destes", 11},
        {"tamanho = \"titulo\"", "tamanho = \"grande\"", "corpo titulo pequeno", 15},
        {"em = \"um\"", "em = \"outra\"", "não há antes disto", 31},
        {"em = \"um\"", "em = \"partes\"", "dentro de abas só vai aba", 31},
        {"linhas = 3", "linhas = 3.5", "inteiro", 35},
        {"ate = 1\n", "ate = 0\n", "tem de ser maior", 47},
        {"valor = 0.5", "valor = 5", "passa do limite", 49},
        {"[sair]", "[mudo]", "já está na linha", 56},
        {"texto = \"Sair\"", "texto = \"Sair", "aspas", 59},
    };
    for (const auto& w : Wrong) {
        std::string t = Sample;
        t.replace(t.find(w.from), std::string(w.from).size(), w.to);
        Flaws flaws;
        check(!GameScreen::read_file(t, flaws) && !flaws.empty() && has(flaws[0].say(), w.says) && flaws[0].line == w.line, std::string(w.to) + " é recusado, com a linha: " + (flaws.empty() ? "passou" : flaws[0].say()));
    }
    GameScreen t = sample();
    check(has(t.add("outra", "caixa", ""), "já há uma caixa em centro") && t.add("outra", "caixa", "", {{"ancora", "cima"}}).empty() && has(t.change("outra", "ancora", "centro"), "já há uma caixa"), "duas caixas no mesmo canto são recusadas");
    const auto accents = [](int n) { std::string o; while (n--) o += "ã"; return Value(Value::Texts{o}); };
    check(t.change("fases", "itens", accents(400)).empty() && has(t.change("fases", "itens", accents(401)), "400 letras"), "a linha da lista tem até 400 letras, com acento ou sem");
    std::string crowd = "[tela]\nformato = 1\n";
    for (int i = 0; i < 20000; i++) crowd += "[n" + std::to_string(i) + "]\n";
    Flaws much;
    check(!GameScreen::read_file(crowd, much) && much.size() == 1 && has(much[0].say(), "500 coisas"), "o arquivo com trechos demais para na hora, com um defeito só: " + std::to_string(much.size()));
    GameScreen deep;
    std::string in, why;
    int levels = 0;
    for (; levels < 20 && why.empty(); levels++) { const std::string id = "n" + std::to_string(levels); why = deep.add(id, "caixa", in), in = id; }
    check(levels == 10 && has(why, "até 8"), "uma coisa fica dentro de até oito: parou na " + std::to_string(levels) + ", " + why);
    check(t.remove("partes").empty() && !t.find("volume") && t.find("sair") && t.remove("sair").empty() && t.back.empty(), "tirar leva o que está dentro, e quem apontava para ele");
    check(t.change("iniciar", "texto", "\xFF").size() && t.change("iniciar", "texto", 3).size() && t.find("iniciar")->text("texto") == "Iniciar", "o que é recusado não muda nada");
}

// ---- onde cada coisa cai ----
namespace {
struct Window { int w, h; float mm; Region cut; };         // `cut`: quanto se perde à esquerda, em cima, à direita e embaixo
}  // namespace
static void fit(Screens& s, const Window& w) {
    brush.begin(w.w, w.h);
    s.space = screen_space(brush, {w.cut.x, w.cut.y, float(w.w) - w.cut.x - w.cut.w, float(w.h) - w.cut.y - w.cut.h}, w.mm);
}
static const Window Desk{1920, 1080, 96 / 25.4f, {}};
static const std::vector<Window> Windows = {
    Desk, {3840, 2160, 7, {}}, {1280, 720, 3.78f, {}}, {800, 600, 3.78f, {}}, {640, 360, 3.78f, {}}, {450, 900, 3.78f, {0, 60, 0, 30}}, {2400, 1080, 16, {130, 0, 60, 50}}, {1080, 2400, 16, {0, 130, 0, 60}},
    {300, 300, 3.78f, {20, 20, 20, 20}}, {1000, 240, 3.78f, {}}, {5000, 900, 3.78f, {}},
};
static bool in(const Region& a, const Region& b) { return a.x >= b.x - .5f && a.y >= b.y - .5f && a.x + a.w <= b.x + b.w + .5f && a.y + a.h <= b.y + b.h + .5f; }
static bool meet(const Region& a, const Region& b) { return std::min(a.x + a.w, b.x + b.w) - std::max(a.x, b.x) > .5f && std::min(a.y + a.h, b.y + b.h) - std::max(a.y, b.y) > .5f; }

static void places(const std::string& folder) {
    for (const Window& w : Windows) for (const std::string name : {"sample", "nine", "inicio", "opcoes", "placar"}) {
        Screens s;
        const auto wrong = s.load(folder);
        check(wrong.empty(), "as telas do exemplo são lidas: " + (wrong.empty() ? "" : wrong[0]));
        s.put("sample", sample());
        GameScreen nine;                                    // uma caixa em cada um dos nove lugares
        for (const char* a : {"centro", "cima", "baixo", "esquerda", "direita", "cima-esquerda", "cima-direita", "baixo-esquerda", "baixo-direita"}) {
            check(nine.add(a, "caixa", "", {{"ancora", a}, {"largura", 500}, {"linha", a == std::string("baixo")}}).empty(), "uma caixa em cada lugar");
            for (const char* k : {"-a", "-b", "-c"}) nine.add(std::string(a) + k, "botao", a, {{"texto", "Botão com nome comprido"}});
        }
        s.put("nine", nine);
        fit(s, w), check(s.open(name).empty(), "abre"), s.update({});
        const std::string where = name + " em " + std::to_string(w.w) + "x" + std::to_string(w.h) + ": ";
        const auto spots = [&]() -> const std::vector<Screens::Spot>& { return s.shown()[0].spots; };
        bool safe = true, apart = true, big = true, wide = true;
        for (const auto& a : spots()) {
            safe = safe && (a.seen.w <= 0 || in(a.seen, s.space.safe)) && (a.box >= 0 || in(a.all, s.space.safe));
            if (s.find(name)->find(a.id)->acts()) big = big && a.all.h * s.space.scale >= 9 * w.mm - .5f;
            if (a.box >= 0) wide = wide && a.all.x >= spots()[size_t(a.box)].view.x - .5f && a.all.x + a.all.w <= spots()[size_t(a.box)].view.x + spots()[size_t(a.box)].view.w + .5f;
            for (const auto& b : spots()) if (&a != &b && a.box == b.box && a.kind != Control::Tabs && b.kind != Control::Tabs) apart = apart && !meet(a.all, b.all);
        }
        check(safe, where + "nada sai da área segura");
        check(apart, where + "nada passa por cima de outra coisa");
        check(big, where + "tudo o que se toca tem nove milímetros de altura");
        check(wide, where + "nada passa dos lados da caixa");
        if (!s.grabs()) continue;
        // Só com as setas se chega a tudo, a partir de qualquer um, e o que ganha o foco aparece.
        std::vector<std::string> reached{s.shown()[0].focus};
        bool shown = true;
        for (size_t i = 0; i < reached.size(); i++) for (const auto& [x, y] : {std::pair{0, 1}, std::pair{0, -1}, std::pair{1, 0}, std::pair{-1, 0}}) {
            if (reached[i].empty()) continue;
            s.find(name)->change("tela", "comeca", reached[i]), s.open(name), s.update({});
            const auto* f = s.shown()[0].find(reached[i]);
            shown = shown && f && f->seen.h >= std::min(f->all.h, s.theme.row * s.unit()) * .5f;
            for (int k = 0; k < 14; k++) {
                const std::string was = s.shown()[0].focus;
                s.update({.x = x, .y = y}), s.update({}), s.arrange();
                const auto& o = s.shown()[0];
                const auto* f = o.find(o.focus);
                if (o.focus == was || !f) continue;
                shown = shown && f->seen.h >= std::min(f->all.h, s.theme.row * s.unit()) * .5f;
                if (std::find(reached.begin(), reached.end(), o.focus) == reached.end()) reached.push_back(o.focus);
            }
        }
        for (const auto& a : spots()) if (s.find(name)->find(a.id)->on()) check(std::find(reached.begin(), reached.end(), a.id) != reached.end(), where + "as setas chegam a " + a.id);
        check(shown, where + "quem tem o foco está à vista");
    }
    // O texto: nenhuma linha passa da largura, e nenhuma letra se perde.
    Screens s;
    GameScreen t;
    const std::string words = "A maré sobe às seis. Otorrinolaringologistaçãoquenãocabenumalinhasódetãocomprida, e pronto.\n\nFim.";
    t.add("c", "caixa", "", {{"largura", 400}}), t.add("t", "texto", "c", {{"texto", words}}), s.put("t", t), fit(s, Desk), s.open("t"), s.arrange();
    const auto& p = *s.shown()[0].find("t");
    bool inside = true;
    std::string all, want;
    for (const auto& line : p.lines) inside = inside && brush.measure(line, p.letter).x <= p.all.w + 2, all += line;
    for (const char c : words) if (c != ' ' && c != '\n') want += c;
    std::erase(all, ' ');
    check(inside && p.lines.size() > 4 && all == want, "o texto quebra na largura da caixa, sem perder letra nem partir acento");
}

// ---- usar ----
// Uma pessoa diante da tela: cada gesto vira momentos, como os que o motor manda, e passa pelas ações.
namespace {
struct Person {
    Screens s;
    Actions actions;
    ScreenKeys keys{actions};
    Moment now;
    std::vector<ScreenEvent> got;
    std::optional<Vec2> mouse;
    enum { GameTap, GameDrag };

    explicit Person(const Window& w = Desk) {
        s.put("t", sample()), fit(s, w), check(s.open("t").empty(), "abre");
        now.width = w.w, now.height = w.h, now.mm = w.mm, now.seconds = 1 / 60.f;
        actions.bind(GameTap, {Source::tap()});
        frame(), frame();
    }
    void frame() { actions.read(now); for (auto& e : s.update(keys.read(s, now.seconds, mouse))) got.push_back(e); s.arrange(); }
    void tap(InputEnum k) { now.held = {k}, frame(), now.held.clear(), frame(); }
    void push(InputEnum axis, float v) { now.sticks = {{axis, v}}, frame(), now.sticks.clear(), frame(); }
    void finger(Vec2 from, Vec2 to, int steps = 1, int id = 1) {
        const float k = s.space.scale;
        for (int i = 0; i <= steps; i++) now.fingers = {{id, (from.x + (to.x - from.x) * float(i) / float(steps)) * k, (from.y + (to.y - from.y) * float(i) / float(steps)) * k}}, frame();
        now.fingers.clear(), frame();
    }
    Vec2 middle(const std::string& id) const { const auto* p = s.shown().back().find(id); return p ? Vec2{p->seen.x + p->seen.w / 2, p->seen.y + p->seen.h / 2} : Vec2{-1, -1}; }
    void touch(const std::string& id) { finger(middle(id), middle(id)); }
    std::string focus() const { return s.shown().back().focus; }
    std::string said() { std::string o; for (const auto& e : got) o += e.control + "=" + e.value.write() + " "; got.clear(); return o; }
    float rolled(const std::string& id) const { const auto& r = s.shown().back().rolled; const auto i = r.find(id); return i == r.end() ? 0 : i->second; }
};
}  // namespace

static void used() {
    // A mesma volta pela tela inteira, por teclado, por controle e por alavanca: o que se aciona é igual.
    const std::string Tour = "iniciar=true fases=3 partes=\"dois\" volume=0.6 mudo=true sair=true ";
    struct Device { const char* name; InputEnum up, down, left, right, ok; bool stick; };
    for (const Device& w : {Device{"teclado", K_UPARROW, K_DOWNARROW, K_LEFTARROW, K_RIGHTARROW, K_ENTER, false}, Device{"controle", GPAD_UP, GPAD_DOWN, GPAD_LEFT, GPAD_RIGHT, GPAD_A, false}, Device{"alavanca", INPUT_NONE, INPUT_NONE, INPUT_NONE, INPUT_NONE, GPAD_A, true}}) {
        Person p;
        const auto down = [&] { if (w.stick) p.push(GPAD_LY, -1); else p.tap(w.down); };
        const auto right = [&] { if (w.stick) p.push(GPAD_LX, 1); else p.tap(w.right); };
        check(p.focus() == "iniciar", std::string(w.name) + ": o foco começa em quem o arquivo diz");
        p.tap(w.ok), down(), check(p.focus() == "partes", std::string(w.name) + ": o foco desce"), down(), down(), down(), p.tap(w.ok);
        for (int i = 0; i < 3; i++) { if (w.stick) p.push(GPAD_LY, 1); else p.tap(w.up); }
        right(), down(), right(), down(), p.tap(w.ok), down(), p.tap(w.ok);
        const std::string said = p.said();
        check(said == Tour, std::string(w.name) + ": a volta pela tela aciona " + said);
    }
    {
        Person p;
        p.touch("iniciar"), p.finger({p.middle("fases").x, p.s.shown()[0].find("fases")->view.y + 2.5f * p.s.theme.row}, {p.middle("fases").x, p.s.shown()[0].find("fases")->view.y + 2.5f * p.s.theme.row});
        const Region tab = p.s.shown()[0].find("partes")->tabs[1].second;
        p.finger({tab.x + 20, tab.y + 20}, {tab.x + 20, tab.y + 20});
        const Region k = p.s.track(p.s.shown()[0].find("volume")->all);
        p.finger({k.x + k.w * .61f, k.y + 2}, {k.x + k.w * .61f, k.y + 2}), p.touch("mudo"), p.touch("sair");
        const std::string said = p.said();
        check(said == Tour && !p.s.focused(), "dedo, ou mouse apertado: a mesma volta aciona " + said);
        p.finger(p.middle("volume"), p.middle("volume")), p.said();
        p.finger({k.x + k.w * .1f, k.y}, {k.x + k.w * 1.4f, k.y + 3}, 10), check(*p.s.find("t")->read("volume", "valor") == Value(1.) && has(p.said(), "volume=0.5 "), "arrastar o controle deslizante passa pelos valores e para no fim");
    }
    {   // no nome e no número do controle deslizante o dedo só dá o foco, também arrastando
        Person p;
        p.tap(K_E), p.said();
        const Region a = p.s.shown()[0].find("volume")->all, k = p.s.track(a);
        const float y = a.y + a.h / 2;
        for (const auto& [from, to] : {std::pair{a.x + 30, a.x + 30}, std::pair{a.x + a.w - 20, a.x + a.w - 20}, std::pair{a.x + 30, a.x + 250}}) p.finger({from, y}, {to, y}, 10);
        check(p.said().empty() && p.focus() == "volume", "tocar ou arrastar no nome e no número do controle deslizante só dá o foco");
        p.finger({k.x - 10, y}, {k.x - 10, y}), check(p.said() == "volume=0 ", "a folga na ponta do trilho ainda vale");
    }
    {   // o dedo que desiste, o que segura muito e o que sai com a janela
        Person p;
        const Vec2 a = p.middle("iniciar");
        p.finger(a, {a.x, a.y + 400}, 8), check(p.said().empty(), "sair do botão antes de soltar não o aciona");
        p.finger(a, a, 60), check(p.said() == "iniciar=true ", "segurar um segundo e soltar em cima aciona uma vez");
        p.now.fingers = {{1, a.x, a.y}}, p.frame(), check(p.s.is_pressed(p.s.shown()[0], "iniciar"), "enquanto o dedo está em cima, o botão está apertado");
        p.now.lost = true, p.now.fingers.clear(), p.frame(), p.now.lost = false, p.frame(), check(p.said().empty(), "a janela que perde a vez não aciona o que estava apertado");
    }
    {   // a lista: arrastar rola e não escolhe; a roda também rola
        Person p;
        const Vec2 a = p.middle("fases");
        p.finger(a, {a.x + 3, a.y - 150}, 10), check(p.said().empty() && std::fabs(p.rolled("fases") - 150) < 1, "arrastar a lista a rola, e não escolhe");
        p.finger(a, a), check(p.said() == "fases=4 ", "e o toque seguinte escolhe a linha que está ali agora");
        p.finger(a, {a.x, a.y - 5000}, 10), check(p.rolled("fases") == 5 * p.s.theme.row, "a lista para no fim");
        p.mouse = Vec2{a.x, a.y}, p.frame(), p.tap(MOUSE_WHEEL_UP), check(p.rolled("fases") == 4 * p.s.theme.row, "a roda do mouse rola o que está debaixo do cursor");
        p.mouse = Vec2{a.x, a.y + 2}, p.frame(), check(p.focus() == "fases" && p.s.shown()[0].rows.at("fases") == 5 && p.s.focused(), "passar o mouse por cima dá o foco, na linha certa");
        p.tap(K_ENTER), check(p.said() == "fases=6 ", "e o Enter escolhe ela");
    }
    {   // o script escolhe uma linha que não está à vista
        Person p;
        p.s.find("t")->change("fases", "escolhido", 8), p.frame(), check(p.s.shown()[0].rows.at("fases") == 7 && p.rolled("fases") == 5 * p.s.theme.row, "mudar o escolhido leva o foco da lista e a rola até ele");
    }
    {   // segurar a direção
        Person p;
        p.tap(K_DOWNARROW), p.tap(K_DOWNARROW), p.now.held = {K_DOWNARROW};
        for (int i = 0; i < 20; i++) p.frame();
        check(p.s.shown()[0].rows.at("fases") == 1, "antes de quatro décimos de segundo, a direção segurada anda uma vez só");
        for (int i = 0; i < 20; i++) p.frame();
        const int rows = p.s.shown()[0].rows.at("fases");
        check(rows >= 3 && rows <= 5 && p.rolled("fases") > 0, "depois, ela se repete, e a lista rola atrás do foco: linha " + std::to_string(rows));
        p.now.held.clear(), p.frame(), p.tap(K_E), check(p.said() == "partes=\"dois\" " && p.s.shown()[0].find("volume") && !p.s.shown()[0].find("fases"), "E troca de aba, de onde o foco estiver");
        p.tap(GPAD_L1), check(p.said() == "partes=\"um\" ", "e o L1 volta");
        p.tap(K_ESCAPE), check(p.said() == "sair=true ", "Esc aciona quem a tela diz");
    }
    {   // desligado não se usa nem ganha foco
        Person p;
        p.s.find("t")->change("iniciar", "ativo", false), p.frame(), check(p.focus() == "partes", "o que é desligado perde o foco");
        p.touch("iniciar"), p.tap(K_UPARROW), check(p.said().empty() && p.focus() == "partes", "e não atende a dedo nem a seta");
    }
}

// Quem tem o foco está à vista antes de o Enter o acionar: ao abrir, quando o de antes some, quando a janela encolhe e depois da roda.
static void in_sight() {
    GameScreen many;
    many.add("c", "caixa", "");
    for (int i = 1; i <= 30; i++) many.add("b" + std::to_string(i), "botao", "c");
    many.change("tela", "comeca", "b25");
    Person p;
    p.s.put("muitos", many), p.s.open("muitos"), p.frame(), p.frame();
    const auto whole = [&] { const auto* f = p.s.shown().back().find(p.focus()); return f && f->seen.h > f->all.h - 1; };
    check(p.focus() == "b25" && whole(), "quem começa com o foco já aparece, mesmo abaixo da dobra");
    p.s.find("muitos")->change("b25", "ativo", false), p.frame(), check((p.focus() == "b24" || p.focus() == "b26") && whole(), "o foco de quem foi desligado passa ao vizinho, à vista: " + p.focus());
    const std::string now = p.focus();
    fit(p.s, {1280, 400, 3.78f, {}}), p.now.width = 1280, p.now.height = 400, p.frame(), check(p.focus() == now && whole(), "na janela que encolheu, continua à vista");
    for (int i = 0; i < 40; i++) p.tap(MOUSE_WHEEL_UP);
    check(p.focus() == now && !whole(), "a roda o leva embora");
    p.tap(K_ENTER), check(p.said().empty() && whole(), "e o Enter primeiro o traz de volta, sem acionar");
    p.tap(K_ENTER), check(p.said() == now + "=true ", "o seguinte aciona");
}

// Abrir, fechar e o placar por cima do jogo.
static void stack() {
    Person p;
    GameScreen ask, board;
    ask.add("c", "caixa", ""), ask.add("sim", "botao", "c", {{"texto", "Sim"}}), p.s.put("pergunta", ask);
    board.grabs = false, board.add("c", "caixa", "", {{"ancora", "cima-direita"}, {"largura", 300}}), board.add("pausa", "botao", "c", {{"texto", "Pausa"}}), p.s.put("placar", board);
    p.now.held = {K_ENTER}, p.now.fingers = {{1, 960, 540}};
    p.frame(), p.got.clear(), p.s.open("pergunta");
    for (int i = 0; i < 5; i++) p.frame();
    check(p.got.empty(), "a tecla e o dedo que já estavam apertados quando a tela abriu não a acionam");
    p.now.held.clear(), p.now.fingers.clear(), p.frame(), check(p.said().empty(), "nem quando soltam"), p.tap(K_ENTER), check(p.said() == "sim=true ", "a batida seguinte, sim");
    p.tap(K_ESCAPE), check(p.s.top() == "t" && p.said().empty(), "sem dizer quem volta, Esc fecha a de cima e fica a de baixo");
    p.tap(K_ESCAPE), check(p.said() == "sair=true " && p.s.top() == "t", "e a última não se fecha sozinha");
    for (int i = 0; i < 10; i++) p.tap(K_UPARROW);
    const std::string before = p.focus();
    p.s.find("t")->change("tela", "comeca", "fases"), p.frame(), check(before != "fases" && p.focus() == "fases", "mudar quem começa leva o foco, também na tela já aberta: " + before + ", " + p.focus());
    for (int i = 0; i < 10; i++) p.tap(K_UPARROW);
    check(p.focus() == before, "e uma vez só: depois, ele anda: " + p.focus());
    p.s.find("t")->change("tela", "comeca", "iniciar"), p.frame();
    p.s.open("pergunta"), p.frame(), p.tap(GPAD_START), check(p.s.top() == "t", "o Start também volta: o que abriu a pausa a fecha"), p.got.clear();
    check(p.s.open("nada") == "não há uma tela chamada nada" && !p.s.close("nada"), "tela que não existe não abre nem fecha");

    p.s.close(), p.s.open("placar"), p.frame(), p.frame(), check(!p.s.grabs(), "o placar não prende");
    const auto touch = [&](Vec2 at) { const float k = p.s.space.scale; bool game = false; p.now.fingers = {{1, at.x * k, at.y * k}}; for (int i = 0; i < 3; i++) p.frame(), game |= p.actions.pressed(Person::GameTap); p.now.fingers.clear(), p.frame(); return game || p.actions.pressed(Person::GameTap); };
    check(touch({900, 700}) && p.said().empty(), "fora do botão, o toque é do jogo");
    check(!touch(p.middle("pausa")) && p.said() == "pausa=true ", "no botão do placar, é da tela, e o jogo não o vê");
    p.tap(K_ENTER), p.tap(K_ESCAPE), check(p.said().empty() && p.s.top() == "placar", "e as teclas continuam do jogo");
    p.s.open("t"), p.frame(), p.frame(), check(p.s.grabs() && !touch({5, 5}) && !touch(Vec2{1800, 40}) && p.said().empty(), "com uma tela que prende por cima, nem o jogo nem o placar veem o toque");
}

// ---- o script ----
static void scripted(const std::string& guide) {
    Person p;
    p.s.close();
    std::vector<std::string> said;
    Editor e;
    auto list = script_functions(e, [&](const std::string& line) { said.push_back(line); });
    for (auto& f : screen_functions(p.s)) list.push_back(std::move(f));
    const auto names = list;
    const auto script = lua_script(std::move(list));
    const char* text = R"(criar_tela("loja")
por_na_tela("quadro", "caixa")
)";
    const bool loaded = script->load(text, "loja.lua");
    check(!loaded && script->error()->line == 2 && has(script->error()->what, "não há tela aberta"), "sem dizer a tela nem ter uma aberta, o erro diz a linha: " + (loaded ? "passou" : script->error()->say()));
    const bool built = script->load(R"(
function comeco()
  criar_tela("loja")
  abrir_tela("loja")
  por_na_tela{nome = "quadro", tipo = "caixa", largura = 700}
  por_na_tela{nome = "itens", tipo = "lista", em = "quadro", itens = {"Poção", "Maçã"}}
  por_na_tela("sair", "botao", "quadro")
  mudar_na_tela("sair", "texto", "Até já")
  assert(ler_da_tela("sair", "texto") == "Até já" and ler_da_tela("sair", "itens") == nil and tela_aberta() == "loja")
  local ok, why = pcall(mudar_na_tela, "sair", "ligado", true)
  assert(not ok and why:find("botao não tem este campo", 1, true), why)
end
function acionou(nome, valor, tela)
  dizer(nome .. " " .. tostring(valor) .. " " .. tela)
  if nome == "itens" then mudar_na_tela("itens", "itens", {"Maçã"}) end
  if nome == "sair" then fechar_tela() end
end
)", "loja.lua") && script->send(Script::Start);
    check(built, "o script monta a tela: " + (script->error() ? script->error()->say() : ""));
    p.frame(), p.frame(), p.tap(K_DOWNARROW), p.tap(K_ENTER), check(send(*script, p.got), "o aviso chega"), p.got.clear();
    check(p.s.find("loja")->find("itens")->items().size() == 1 && *p.s.find("loja")->read("itens", "escolhido") == Value(0), "e o script muda a tela na hora: a linha que sumiu deixa de estar escolhida");
    p.frame(), p.tap(K_DOWNARROW), p.tap(K_ENTER), check(send(*script, p.got) && p.s.top().empty(), "e a fecha");
    check(said == std::vector<std::string>{"itens 2 loja", "sair true loja"}, "acionou recebe o nome, o valor e a tela");
    // O guia diz tudo o que há.
    for (const ControlField& f : control_fields()) check(has(guide, "| `" + std::string(f.name) + "` |"), "docs/telas.md não diz o campo " + std::string(f.name));
    for (const auto& f : names) if (has(f.name, "tela")) check(has(guide, "| `" + f.name + "` |"), "docs/telas.md não diz a função " + f.name);
    const size_t from = guide.find("```toml\n"), to = guide.find("```", from + 8);
    Flaws flaws;
    check(from != guide.npos && GameScreen::read_file(guide.substr(from + 8, to - from - 8), flaws) && flaws.empty(), "o exemplo de docs/telas.md é uma tela que serve" + (flaws.empty() ? "" : ": " + flaws[0].say()));
    // O jogo da velha do guia: o script do texto, jogado com o dedo.
    const size_t part = guide.find("## Tabuleiro e cartas"), lua = guide.find("```lua\n", part), end = guide.find("```", lua + 7);
    check(part != guide.npos && lua != guide.npos && script->load(guide.substr(lua + 7, end - lua - 7), "telas.md") && script->send(Script::Start), "o script do tabuleiro de docs/telas.md roda: " + (script->error() ? script->error()->say() : ""));
    const auto touch = [&](const char* id) { p.frame(), p.frame(), p.got.clear(), p.touch(id), check(send(*script, p.got), std::string(id) + " atende"), p.frame(); };
    touch("casa5"), touch("casa1"), touch("casa5");
    const GameScreen& velha = *p.s.find("velha");
    check(velha.find("peca5") && velha.find("peca1") && *velha.read("peca1", "recorte") == Value(Value::Numbers{256, 0, 128, 128}), "no exemplo do guia, o toque na casa põe o xis e depois a bola");
    touch("carta2"), check(*velha.read("carta2", "escolhido") == Value(true) && order(velha, "mao") == "carta2carta1carta3", "e a carta tocada vai para a frente, com a marca: " + order(velha, "mao"));
}

// A aba que o arquivo escolhe pode estar escondida, ou não existir mais: a marcada é a que aparece.
static void front() {
    for (const char* chosen : {"dois", "nenhuma"}) {
        Screens s;
        GameScreen t;
        t.add("c", "caixa", ""), t.add("abas", "abas", "c", {{"escolhida", chosen}}), t.add("um", "aba", "abas"), t.add("dois", "aba", "abas", {{"visivel", false}}), t.add("tres", "aba", "abas");
        s.put("t", t), fit(s, Desk), s.open("t"), draw_screens(brush, s);
        const Region& first = s.shown()[0].find("abas")->tabs[0].second;
        const Color a = s.theme.accent;
        check(std::any_of(brush.quads.begin(), brush.quads.end(), [&](const Brush::Quad& q) { return q.textured == 0 && q.color[0] == a.r && q.color[1] == a.g && q.center[0] > first.x && q.center[0] < first.x + first.w && q.size[1] < 8; }), std::string("com a aba escolhida ") + chosen + ", a da frente é marcada");
    }
}

// O texto que passa um pouco da largura de um botão encolhe, e não perde o fim; o que passa muito é cortado.
static void tight() {
    Screens s;
    GameScreen t;
    t.add("q", "caixa", "", {{"largura", 1180}}), t.add("c", "caixa", "q", {{"linha", true}, {"moldura", false}}), t.add("nome", "texto", "c", {{"texto", "Esquerda"}}), t.add("a", "botao", "c"), t.add("b", "botao", "c");
    s.put("t", t), fit(s, Desk), s.open("t");
    const auto letters = [&](const std::string& words, const Window& w) {
        s.find("t")->change("b", "texto", words), fit(s, w), s.update({}), brush.begin(w.w, w.h), draw_screens(brush, s);
        const Region r = s.shown()[0].find("b")->all;
        return std::count_if(brush.quads.begin(), brush.quads.end(), [&](const Brush::Quad& q) { return q.textured == 1 && q.center[0] / brush.scale > r.x && q.center[0] / brush.scale < r.x + r.w; });
    };
    const Window phone{480, 800, 96 / 25.4f, {}};
    const std::string words = "Direcional para baixo";
    check(letters(words, phone) == letters(words, Desk), "o texto inteiro cabe, com a letra menor: " + std::to_string(letters(words, phone)) + " de " + std::to_string(letters(words, Desk)));
    const std::string big(80, 'm');
    check(letters(big, phone) < 60, "e o comprido demais continua cortado");
}

// Na tela baixa, em que uma coluna não cabe, a caixa com `linha_baixa` usa a largura. Nas outras, e sem o campo, nada muda.
static void low() {
    Screens s;
    GameScreen t;
    t.add("q", "caixa", "", {{"largura", 560}, {"largura_baixa", 1100}, {"linha_baixa", true}}), t.add("nome", "texto", "q", {{"texto", "Jogo"}, {"tamanho", "titulo"}}), t.add("b", "caixa", "q", {{"moldura", false}});
    for (const char* id : {"um", "dois", "tres", "quatro"}) t.add(id, "botao", "b", {{"texto", id}, {"destaque", id[0] != 't'}});
    t.change("um", "ativo", false), s.put("t", t), fit(s, Desk), s.open("t");
    const auto& now = s.shown()[0];
    const Window wide{2400, 1080, 420 / 25.4f, {}}, tall{1080, 2400, 420 / 25.4f, {}};
    ScreenInput down;
    down.y = 1, s.update(down);
    const std::string kept = now.focus;
    for (const Window& w : {Desk, Window{1280, 720, 3.78f, {}}, tall, wide, tall}) {
        fit(s, w), s.update({});
        const Region name = now.find("nome")->all, one = now.find("um")->all;
        const bool side = one.x >= name.x + name.w;
        check(side == (w.w == 2400) && !now.find("q")->rolls() && now.focus == kept, std::to_string(w.w) + " por " + std::to_string(w.h) + ": o menu cabe sem rolar, ao lado do título só na baixa, com o mesmo foco");
    }
    t.change("q", "linha_baixa", false), t.change("q", "largura_baixa", 0), s.put("t", t), fit(s, wide), s.update({});
    check(now.find("q")->rolls(), "sem o campo, a caixa continua a rolar");
    // Dois botões principais que podem ser usados: só o primeiro tem a cor.
    fit(s, Desk), s.update({}), draw_screens(brush, s);
    const auto lit = [&](const char* id) { const Region r = now.find(id)->all; return std::any_of(brush.quads.begin(), brush.quads.end(), [&](const Brush::Quad& q) { return q.textured == 0 && q.color[0] == s.theme.accent.r && q.color[1] == s.theme.accent.g && q.size[0] > r.w / 4 && q.center[0] > r.x && q.center[0] < r.x + r.w && std::abs(q.center[1] - r.y - r.h / 2) < 3; }); };
    check(!lit("um") && lit("dois") && !lit("tres") && !lit("quatro"), "o botão principal é o primeiro que pode ser usado");
}

// O script do exemplo: a partida nova começa com o placar zerado.
static void example(const std::string& folder) {
    Editor e;
    Screens s;
    s.load(folder), fit(s, Desk);
    auto list = script_functions(e);
    for (auto& f : screen_functions(s)) list.push_back(std::move(f));
    const auto script = lua_script(std::move(list));
    const auto use = [&](const char* name) { send(*script, {{s.top(), name, true}}); };
    script->open(folder + "/../telas.lua"), script->send(Script::Start), use("jogar"), script->send("colheu"), script->send("colheu");
    check(s.find("placar")->find("pontos")->text("texto") == "Limões: 2", "no exemplo, cada limão conta");
    use("pausa"), use("largar"), use("jogar");
    check(s.top() == "placar" && s.find("placar")->find("pontos")->text("texto") == "Limões: 0", "e a partida nova começa do zero: " + s.find("placar")->find("pontos")->text("texto"));
    // A mesa: jogar nas casas, escolher, descartar, comprar e ordenar a mão.
    use("pausa"), use("largar"), use("mesa");
    GameScreen& m = *s.find("mesa");
    use("casa5"), use("casa5"), use("casa1");
    check(m.find("peca5") && m.find("peca1") && *m.read("peca5", "recorte") != *m.read("peca1", "recorte") && order(m, "mao") == "carta1carta2carta3carta4carta5", "na mesa do exemplo, cada toque põe uma peça, uma vez só por casa");
    use("carta2"), use("carta4"), check(*m.read("carta2", "escolhido") == Value(true), "a carta tocada fica escolhida"), use("descartar");
    check(order(m, "mao") == "carta1carta3carta5", "descartar tira as escolhidas"), use("comprar");
    check(order(m, "mao") == "carta6carta1carta3carta5", "a comprada entra na frente"), use("ordenar");
    std::string row;
    for (const Control& c : m.controls()) if (c.parent == "mao") row += c.text("texto") + " ";
    check(row == "2 4 7 J ", "ordenar muda as cartas de lugar: " + row);
    use("levantar"), check(s.top() == "inicio" && !m.find("peca5") && m.find("casa5"), "levantar tira as peças, deixa as casas e volta ao começo");
    check(!script->error(), "sem erro: " + (script->error() ? script->error()->say() : ""));
}

// A figura diminuída guarda a cor e a transparência do que a formou.
static void shrunk() {
    const auto folder = std::filesystem::temp_directory_path() / "atelie-figura";
    std::filesystem::create_directories(folder);
    std::vector<uint8_t> dots;
    for (int i = 0; i < 64 * 64; i++) for (const int c : {200, 100, 50, 128}) dots.push_back(uint8_t(c));
    const auto png = encode_png(dots.data(), 64, 64, 4);
    save_file((folder / "7.png").string(), png.data(), png.size());
    Brush b;
    b.open({font}, folder.string()), b.begin(1920, 1080), b.picture(7, 0, 0, 20, 20, false);
    const auto& q = b.quads.at(0);
    const uint32_t dot = b.sheet[size_t(q.on_sheet[1] + 10) * Brush::SheetSide + size_t(q.on_sheet[0] + 10)];
    check(dot == (128u << 24 | 50u << 16 | 100u << 8 | 200u), "a figura diminuída fica com a mesma cor e a mesma transparência: " + std::to_string(dot >> 24) + " " + std::to_string(dot & 255));
    std::filesystem::remove_all(folder);
    // Dada pela memória, e só um pedaço dela: metade vermelha e metade azul.
    const auto half = [](bool swapped) { std::vector<uint8_t> o; for (int i = 0; i < 32 * 16; i++) { const bool red = (i % 32 < 16) != swapped; for (const int c : {red ? 255 : 0, 0, red ? 0 : 255, 255}) o.push_back(uint8_t(c)); } return o; };
    const auto shows = [&](Brush::Cut cut) {                // todos os pontos do pedaço, da mesma cor: a beira não puxa a do vizinho
        b.quads.clear(), b.picture(9, 0, 0, 20, 20, false, 1, cut);
        const auto& k = b.quads.at(0);
        uint32_t same = b.sheet[size_t(k.on_sheet[1]) * Brush::SheetSide + size_t(k.on_sheet[0])];
        for (int y = 0; y < 20; y++) for (int x = 0; x < 20; x++) if (b.sheet[size_t(k.on_sheet[1] + float(y)) * Brush::SheetSide + size_t(k.on_sheet[0] + float(x))] != same) same = 0;
        return same;
    };
    b.set_picture(9, 32, 16, half(false));
    check(b.has_picture(9) && shows({0, 0, 16, 16}) == 0xFF0000FF && shows({16, 0, 16, 16}) == 0xFFFF0000, "o pedaço da figura mostra só o que é dele");
    check(shows({16, 0, 900, 900}) == 0xFFFF0000, "o pedaço que passa da beira para nela");
    b.set_picture(9, 32, 16, half(true)), check(shows({0, 0, 16, 16}) == 0xFFFF0000, "a figura trocada aparece na hora");
}

// Pôr no meio, mudar de lugar e tirar: a ordem entre irmãos, com o que cada um tem dentro.
static void orders() {
    GameScreen t;
    t.add("c", "caixa", "");
    for (const char* id : {"a", "b", "d"}) t.add(id, "caixa", "c"), t.add(std::string(id) + "1", "botao", id);
    check(t.add("x", "botao", "c", {}, 1).empty() && t.add("y", "botao", "c", {}, 3).empty() && t.add("z", "botao", "c", {}, 6).empty() && order(t, "c") == "xaybdz", "põe no começo, no meio e no fim: " + order(t, "c"));
    check(has(t.add("w", "botao", "c", {}, 8), "vai de 1 a 7") && !t.find("w"), "fora da conta é recusado");
    check(t.move("d", 1).empty() && order(t, "c") == "dxaybz" && t.move("d", 6).empty() && order(t, "c") == "xaybzd" && t.move("x", 2).empty() && order(t, "c") == "axybzd", "muda de lugar: " + order(t, "c"));
    check(t.move("a", 7).size() && t.move("nada", 1).size() && order(t, "a") == "a1" && order(t, "d") == "d1", "o que está dentro vai junto");
    bool before = true;
    for (size_t i = 0; i < t.controls().size(); i++) for (size_t k = 0; k < i; k++) before = before && t.controls()[k].parent != t.controls()[i].id;
    check(before, "e a caixa continua antes do que está nela");
}

// ---- tabuleiro e cartas ----
// Uma folha com um quadrado vermelho, um verde e um azul, de 16 pontos cada.
static std::vector<std::string> asked;
static void give_art(Screens& s) {
    std::vector<uint8_t> dots;
    for (int i = 0; i < 48 * 16; i++) for (int k = 0; k < 4; k++) dots.push_back(k == 3 || k == i % 48 / 16 ? 255 : 0);
    brush.set_picture(50, 48, 16, std::move(dots));
    s.figure = [](const std::string& name) { asked.push_back(name); return name == "arte/verde.png" ? std::optional(ScreenPicture{50, {16, 0, 16, 16}}) : name == "arte/folha.png" ? std::optional(ScreenPicture{50, {}}) : std::nullopt; };
}
static Value piece(int i) { return Value::Numbers{double(i) * 16, 0, 16, 16}; }
// A cor da folha no meio do que foi desenhado sobre este ponto: a do último, que é o que se vê. Zero se não há figura ali.
static uint32_t dot_at(Vec2 at) {
    uint32_t o = 0;
    for (const auto& q : brush.quads) if (q.textured == 1 && q.size[0] > 20 && std::fabs(q.center[0] - at.x * brush.scale) < q.size[0] / 2 && std::fabs(q.center[1] - at.y * brush.scale) < q.size[1] / 2) o = brush.sheet[size_t(q.on_sheet[1] + q.on_sheet[3] / 2) * Brush::SheetSide + size_t(q.on_sheet[0] + q.on_sheet[2] / 2)];
    return o;
}
static void figures() {
    Person p;
    give_art(p.s);
    GameScreen t;
    t.add("c", "caixa", "");
    check(t.add("carta", "botao-figura", "c", {{"figura", "arte/folha.png"}, {"recorte", piece(1)}, {"largura", 200}, {"altura", 300}}).empty() && t.add("lisa", "botao-figura", "c", {{"texto", "8"}}).empty(), "o botão-figura entra na caixa");
    check(has(t.change("carta", "figura", "../fora.png"), "dentro da pasta") && has(t.change("carta", "figura", "/etc/x"), "dentro da pasta") && t.change("carta", "figura", 2.5).size() && t.change("carta", "figura", true).size() && t.change("carta", "recorte", Value::Numbers{1, 2, 3}).size() && t.change("carta", "recorte", Value::Numbers{-1, 0, 5, 5}).size() && t.change("carta", "recorte", Value::Numbers{0, 0, 0, 5}).size(), "caminho que sai da pasta e recorte torto são recusados");
    p.s.put("m", t), p.s.open("m"), p.frame(), p.frame();
    const auto paint = [&] { brush.begin(1920, 1080), draw_screens(brush, p.s); };
    const auto* spot = p.s.shown().back().find("carta");
    check(std::fabs(spot->all.w - 200) < .1f && std::fabs(spot->all.h - 300) < .1f, "ele tem a largura e a altura pedidas");
    p.touch("carta"), check(p.said() == "carta=true ", "e atende ao dedo"), p.tap(K_ENTER), check(p.said() == "carta=true ", "e ao Enter");
    paint(), check(dot_at(p.middle("carta")) == 0xFF00FF00, "mostra o pedaço pedido da folha");
    p.s.find("m")->change("carta", "recorte", piece(2)), paint(), check(dot_at(p.middle("carta")) == 0xFFFF0000, "e o script troca a figura sem refazer a tela");
    const auto colored = [&](Color c) { return std::any_of(brush.quads.begin(), brush.quads.end(), [&](const Brush::Quad& q) { return q.color[0] == c.r && q.color[1] == c.g && q.color[2] == c.b; }); };
    check(!colored(p.s.theme.chosen) && !colored(p.s.theme.hint), "sem marca, nada a mais");
    p.s.find("m")->change("carta", "escolhido", true), p.s.find("m")->change("lisa", "destaque", true), paint(), check(colored(p.s.theme.chosen) && colored(p.s.theme.hint), "escolhido e destaque têm a sua cor");
    p.s.find("m")->change("carta", "ativo", false), p.frame(), paint();
    check(std::any_of(brush.quads.begin(), brush.quads.end(), [](const Brush::Quad& q) { return q.size[1] > 290 && q.textured == 1 && q.color[3] == 1 && q.color[0] < .6f; }), "o desligado fica escuro, sem deixar ver através");
    p.touch("carta"), check(p.said().empty(), "e não atende");
    p.s.find("m")->change("carta", "ativo", true);
    const auto shows = [&](const char* name, Value::Numbers cut) { p.s.find("m")->change("carta", "figura", name), p.s.find("m")->change("carta", "recorte", std::move(cut)), paint(); return dot_at(p.middle("carta")); };
    check(shows("arte/folha.png", {32, 0, 16, 16}) == 0xFFFF0000 && shows("arte/folha.png", {48, 0, 16, 16}) == 0 && shows("arte/folha.png", {40, 0, 16, 16}) == 0 && shows("arte/folha.png", {0, 8, 16, 16}) == 0, "o recorte que sai da folha, todo ou em parte, mostra o quadro do que falta");
    check(shows("arte/verde.png", {}) == 0xFF00FF00 && shows("arte/verde.png", {8, 0, 8, 16}) == 0xFF00FF00 && shows("arte/verde.png", {16, 0, 16, 16}) == 0 && shows("arte/verde.png", {8, 0, 16, 16}) == 0, "e não passa do pedaço que quem hospeda deu");
    p.s.find("m")->change("carta", "figura", "arte/nao-ha.png"), paint(), check(asked.back() == "arte/nao-ha.png" && brush.quads.size() > 20, "a figura que não há vira uma moldura com o nome dela");
}

// Um tabuleiro com `side` casas de lado e, embaixo, `cards` cartas na mão.
static GameScreen table(int side, int cards) {
    GameScreen t;
    const auto put = [&](const std::string& id, const char* kind, const char* in, const ControlFields& with) { const std::string why = t.add(id, kind, in, with); check(why.empty(), id + " entra na mesa: " + why); };
    put("c", "caixa", "", {{"largura", 1400}}), put("aviso", "texto", "c", {{"texto", "Sua vez"}});
    put("mesa", "grade", "c", {{"linhas", side}, {"colunas", side}, {"largura", 1300}}), put("mao", "fileira", "c", {});
    for (int i = 1; i <= side * side; i++) put("casa" + std::to_string(i), "botao-figura", "mesa", {{"figura", "arte/folha.png"}, {"recorte", piece(0)}});
    for (int i = 1; i <= cards; i++) put("carta" + std::to_string(i), "botao-figura", "mao", {{"figura", "arte/folha.png"}, {"recorte", piece(i % 3)}, {"largura", 150}, {"altura", 210}});
    return t;
}
static void boards() {
    for (const Window& w : Windows) for (const auto& [side, cards] : {std::pair{3, 5}, std::pair{8, 20}}) {
        Screens s;
        s.put("t", table(side, cards)), fit(s, w), s.open("t"), s.update({});
        const std::string where = std::to_string(side) + " por " + std::to_string(side) + " em " + std::to_string(w.w) + "x" + std::to_string(w.h) + ": ";
        const auto& o = s.shown()[0];
        const Region first = o.find("casa1")->all, room = o.find("c")->view;
        const float dot = 1 / s.space.scale;
        bool same = true, square = std::fabs(first.w - first.h) < .01f, apart = true, inside = true, kept = true, left = true;
        for (int i = 0; i < side * side; i++) {
            const Region& a = o.find("casa" + std::to_string(i + 1))->all;
            same = same && std::fabs(a.w - first.w) < .01f && std::fabs(a.h - first.h) < .01f && std::fabs(a.x - first.x - first.w * float(i % side)) < .02f && std::fabs(a.y - first.y - first.h * float(i / side)) < .02f;
            apart = apart && std::fabs(a.w / dot - std::round(a.w / dot)) < .01f;
            inside = inside && a.x >= room.x - dot && a.x + a.w <= room.x + room.w + dot;
        }
        for (int i = 1; i <= cards; i++) {
            const Region& a = o.find("carta" + std::to_string(i))->all;
            kept = kept && std::fabs(a.w / a.h - 150.f / 210) < .01f && a.x >= room.x - .5f && a.x + a.w <= room.x + room.w + .5f;
            if (i > 1) left = left && a.x > o.find("carta" + std::to_string(i - 1))->all.x + 1;
        }
        check(same && square, where + "as casas são quadradas, iguais e encostadas");
        check(apart, where + "cada casa tem um número inteiro de pontos da tela: não há risco entre elas");
        check(inside && kept && left, where + "a grade e as cartas cabem na largura, e de cada carta se vê a beira");
        if (w.w >= 1280 && w.h >= 720 && w.mm < 10) check(!o.find("c")->rolls(), where + "a grade encolhe para a mesa caber sem rolar");
        if (side == 8 && w.w == 1280) check(o.find("c")->all.h > s.space.safe.h * .85f && first.w * 8 < 1000, where + "e só encolhe o preciso: a mesa ocupa a altura da janela");
    }
    {   // os lugares: a casa dita, a casa na ordem, a peça por cima, e o que não pode
        GameScreen t = table(3, 2);
        check(has(t.add("mais", "imagem", "mesa"), "9 casas") && has(t.add("mais", "imagem", "mesa", {{"casa", 10}}), "9 casas") && !t.find("mais"), "a grade cheia não recebe mais um sem casa, nem numa casa que não há");
        check(t.add("peca", "imagem", "mesa", {{"casa", 5}}).empty() && has(t.change("peca", "casa", 10), "9 casas") && has(t.change("mesa", "linhas", 2), "6 casas") && *t.read("mesa", "linhas") == Value(3) && *t.read("peca", "casa") == Value(5), "a peça vai por cima, e a grade não encolhe por baixo dela");
        check(has(t.add("z", "botao", "mesa"), "imagem") && has(t.change("carta1", "casa", 2), "grade") && has(t.add("z", "imagem", "c", {{"casa", 2}}), "grade") && has(t.add("z", "imagem", "carta1"), "não guarda"), "na grade só vai figura, e casa só há na grade");
        Screens s;
        t.change("mesa", "proporcao", .5), t.change("mesa", "vao", 10), t.add("torre", "imagem", "mesa", {{"casa", 1}, {"largura", 50}, {"altura", 50}});
        s.put("t", t), fit(s, Desk), s.open("t"), s.update({});
        const auto at = [&](const char* id) { return s.shown()[0].find(id)->all; };
        check(std::fabs(at("casa1").w * 2 - at("casa1").h) < 2 && at("casa2").x - at("casa1").x - at("casa1").w > 2 && at("peca") == at("casa5"), "a casa pode ser comprida e ter vão, e a peça ocupa a casa dela");
        check(std::fabs(at("torre").w - at("torre").h) < .1f && std::fabs(at("torre").w - at("casa1").w) < .1f && std::fabs(at("torre").y + at("torre").h / 2 - at("casa1").y - at("casa1").h / 2) < .1f, "com largura e altura, a peça guarda a proporção dela, no meio da casa");
    }
    {   // as setas andam casa a casa, e saem da grade para a mão
        Person p;
        p.s.put("m", table(3, 8)), p.s.open("m"), p.frame(), p.frame();
        const auto walk = [&](InputEnum k, const char* to) { p.tap(k), check(p.focus() == to, std::string("o foco vai a ") + to + ", e foi a " + p.focus()); };
        check(p.focus() == "casa1", "o foco começa na primeira casa");
        walk(K_RIGHTARROW, "casa2"), walk(K_DOWNARROW, "casa5"), walk(GPAD_LEFT, "casa4"), walk(GPAD_DOWN, "casa7"), walk(K_RIGHTARROW, "casa8"), walk(K_RIGHTARROW, "casa9"), walk(K_RIGHTARROW, "casa9"), walk(K_UPARROW, "casa6");
        p.tap(K_ENTER), check(p.said() == "casa6=true ", "o Enter aciona a casa");
        GameScreen& t = *p.s.find("m");
        t.add("rei", "botao-figura", "mesa", {{"casa", 6}}), p.frame(), check(p.focus() == "rei", "a peça posta por cima recebe o foco");
        p.touch("casa6"), check(p.said() == "rei=true ", "e o dedo");
        t.change("rei", "casa", 2), p.frame(), check(p.focus() == "rei" && p.s.shown().back().find("rei")->all == p.s.shown().back().find("casa2")->all, "ela anda com o foco, só com a mudança da casa");
        t.remove("rei"), p.frame(), check(p.focus() == "casa2", "e quando sai, o foco fica na casa: " + p.focus());
        t.change("casa5", "ativo", false), walk(K_DOWNARROW, "casa4"), walk(K_RIGHTARROW, "casa6");
        walk(K_DOWNARROW, "casa9"), p.tap(K_DOWNARROW);
        check(p.focus().starts_with("carta"), "da última linha, desce para a mão: " + p.focus());
        while (p.focus() != "carta1") { const std::string was = p.focus(); p.tap(K_LEFTARROW); if (p.focus() == was) break; }
        check(p.focus() == "carta1", "as setas andam na mão"), walk(K_RIGHTARROW, "carta2"), walk(K_RIGHTARROW, "carta3");
        t.remove("carta3"), p.frame(), check(p.focus() == "carta2" || p.focus() == "carta4", "a carta jogada passa o foco à vizinha: " + p.focus());
    }
    {   // cartas que se cobrem: quem decide é a que aparece sob o ponto, ao apertar, ao mover, ao soltar e com o mouse
        Person p;
        p.s.put("m", table(3, 20)), p.s.open("m"), p.frame(), p.frame();
        GameScreen& t = *p.s.find("m");
        const Region a = p.s.shown().back().find("carta5")->all, b = p.s.shown().back().find("carta6")->all;
        const Vec2 on_a{a.x + 4, a.y + a.h / 2}, on_b{b.x + 4, b.y + b.h / 2};
        check(on_b.x < a.x + a.w - 4, "as vinte cartas se cobrem");
        p.finger(on_b, on_b), check(p.said() == "carta6=true " && p.focus() == "carta6", "onde duas cartas se cobrem, o toque é da que está por cima");
        p.finger(on_a, on_b, 6), check(p.said().empty(), "apertar uma carta e soltar na vizinha que a cobre não aciona nenhuma");
        p.finger(on_a, on_a), check(p.said() == "carta5=true ", "a de baixo atende no pedaço dela que aparece");
        const auto blocked = [&](const std::string& what) {
            p.touch("casa1"), p.said();
            p.finger(on_b, on_b), check(p.said().empty() && p.focus() == "casa1", what + ": o toque nela não aciona a de baixo nem muda o foco, que está em " + p.focus());
            p.finger(on_a, on_b, 6), check(p.said().empty(), what + ": nem soltar nela o que se apertou na de baixo");
            p.mouse = p.middle("casa1"), p.frame(), p.mouse = p.middle("casa2"), p.frame(), p.mouse = on_b, p.frame(), check(p.focus() == "casa2", what + ": o mouse também não dá o foco à de baixo, e sim a " + p.focus()), p.mouse.reset(), p.frame();
        };
        t.change("carta6", "ativo", false), blocked("carta desligada");
        t.remove("carta6"), t.add("figurinha", "imagem", "mao", {{"largura", 150}, {"altura", 210}}, 6), p.frame(), blocked("imagem por cima");
    }
    {   // na grade, o que não atende deixa passar para a casa: a imagem e a peça desligada
        Person p;
        GameScreen t = table(3, 0);
        t.add("figura", "imagem", "mesa", {{"casa", 4}}), t.add("rei", "botao-figura", "mesa", {{"casa", 5}, {"ativo", false}});
        p.s.put("m", t), p.s.open("m"), p.frame(), p.frame();
        p.touch("figura"), p.touch("rei"), check(p.said() == "casa4=true casa5=true ", "o toque passa da imagem e da peça desligada para a casa");
        p.mouse = p.middle("casa9"), p.frame(), p.mouse = p.middle("rei"), p.frame(), check(p.focus() == "casa5", "o mouse também");
        p.mouse.reset(), p.tap(K_RIGHTARROW), p.tap(K_LEFTARROW), check(p.focus() == "casa5", "e as setas");
        p.finger(p.middle("casa6"), p.middle("rei"), 6), check(p.said().empty(), "soltar noutra casa não aciona nenhuma");
    }
    {   // o placar por cima de uma tela que prende: o botão dele tapa o que está embaixo
        Person p;
        GameScreen over;
        over.grabs = false, over.add("c", "caixa", ""), over.add("x", "botao", "c"), p.s.put("m", table(3, 0)), p.s.put("placar", over);
        p.s.open("m"), p.s.open("placar"), p.frame(), p.frame();
        const Vec2 x = p.middle("x"), cell = {p.s.shown()[1].find("casa4")->all.x + 20, p.s.shown()[1].find("casa4")->all.y + 20};
        const auto focus = [&] { return p.s.shown()[1].focus; };
        check(has(p.s.shown()[1].find("casa5")->all, x), "o botão do placar está sobre a casa do meio");
        p.mouse = cell, p.frame(), p.mouse = Vec2{cell.x + 1, cell.y}, p.frame(), p.mouse = x, p.frame(), check(focus() == "casa4", "o mouse no botão do placar não dá o foco ao que ele tapa, e sim a " + focus());
        p.mouse.reset(), p.finger(x, x), check(p.said() == "x=true ", "e o toque é dele");
    }
    {   // damas: só as casas escuras atendem, e as setas chegam a todas
        Screens s;
        GameScreen t = table(8, 0);
        for (int i = 0; i < 64; i++) if ((i / 8 + i % 8) % 2 == 0) t.change("casa" + std::to_string(i + 1), "ativo", false);
        s.put("t", t), fit(s, Desk), s.open("t"), s.update({});
        std::vector<std::string> reached{s.shown()[0].focus};
        for (size_t i = 0; i < reached.size(); i++) for (const auto& [x, y] : {std::pair{0, 1}, std::pair{0, -1}, std::pair{1, 0}, std::pair{-1, 0}}) {
            s.find("t")->change("tela", "comeca", reached[i]), s.open("t"), s.update({}), s.update({.x = x, .y = y});
            if (const std::string& f = s.shown()[0].focus; std::find(reached.begin(), reached.end(), f) == reached.end()) reached.push_back(f);
        }
        check(reached.size() == 32, "no tabuleiro de damas as setas chegam às 32 casas: " + std::to_string(reached.size()));
    }
}

// O corte do pincel: o que passa da caixa some, e o que fica mostra o mesmo pedaço da folha.
// O placar não prende a entrada, e por baixo dele há um botão. A carta desligada que fica por cima dos dois para o toque nela mesma.
static void covered() {
    Screens s;
    GameScreen below, above;
    check(below.add("c", "caixa", "", {{"largura", 1400}}).empty() && below.add("embaixo", "botao-figura", "c", {{"largura", 1300}, {"altura", 900}}).empty(), "a de baixo se monta");
    check(above.change("tela", "prende", false).empty() && above.add("c", "caixa", "", {{"largura", 400}, {"moldura", false}}).empty() && above.add("mao", "fileira", "c").empty(), "a de cima se monta");
    for (const char* id : {"um", "dois"}) check(above.add(id, "botao-figura", "mao", {{"largura", 300}, {"altura", 300}, {"ativo", std::string(id) == "um"}}).empty(), "a carta entra");
    s.put("baixo", below), s.put("cima", above), fit(s, Desk), s.open("baixo"), s.open("cima"), s.update({}), s.update({});
    const Region dead = s.shown()[1].find("dois")->all, live = s.shown()[1].find("um")->all;
    const auto touch = [&](Vec2 at) { s.update({.finger = at}); std::string o; for (const auto& e : s.update({})) o += e.screen + " " + e.control; return o; };
    check(touch({dead.x + dead.w / 2, dead.y + dead.h / 2}).empty(), "a carta desligada não deixa o toque cair na tela de baixo");
    check(touch({live.x + 5, live.y + 5}) == "cima um" && touch({live.x + 5, live.y - 40}) == "baixo embaixo", "a ligada atende, e fora das duas o toque é da tela de baixo");
    bool mine = false;
    for (const Region& r : s.touch_areas()) mine = mine || (r.x == dead.x && r.w == dead.w);
    check(mine, "e o dedo que encosta nela é da tela, e não do jogo");
}
static void cut() {
    brush.begin(1920, 1080);
    brush.rect(hex(0xFFFFFF), 0, 0, 50, 50), brush.rect(hex(0xFFFFFF), 80, 0, 100, 100), brush.rect(hex(0xFFFFFF), 300, 0, 10, 10), brush.symbol(Symbol::Disc, hex(0xFFFFFF), 90, 0, 40, 40), brush.box(hex(0xFFFFFF), 100, 0, 40, 40, 10, true);
    const auto before = brush.quads;
    brush.cut(1, 100, 10, 50, 1000);
    const auto& q = brush.quads;
    check(q[0].size[0] == 50 && q[1].center[0] == 125 && q[1].size[0] == 50 && q[1].center[1] == 55 && q[1].size[1] == 90, "o corte aparta o retângulo e não mexe no que veio antes");
    check(q[2].size[0] == 30 && q[2].on_sheet[0] == before[3].on_sheet[0] + 10 && q[2].on_sheet[2] == 30 && q[2].on_sheet[1] == before[3].on_sheet[1] + 10 && q.size() < before.size(), "e a figura cortada continua no lugar certo da folha; a que está toda fora some");
    brush.begin(1920, 1080), brush.box(hex(0xFFFFFF), 0, 0, 40, 40, 10, true);
    const auto corner = brush.quads.back();                 // o canto de baixo à direita: espelhado nos dois sentidos
    brush.cut(0, 0, 0, 35, 40);
    check(brush.quads.back().on_sheet[0] == corner.on_sheet[0] + 5 && brush.quads.back().on_sheet[2] == 5, "na figura espelhada, o corte tira do outro lado da folha");
}

// Quanto custa um quadro de uma tela cheia de coisas: é o número de docs/telas.md. Só diz, não reprova: depende da máquina.
static void cost(const std::string& folder) {
    Screens board;
    GameScreen chess = table(8, 0);
    for (int i = 0; i < 32; i++) chess.add("peca" + std::to_string(i), "imagem", "mesa", {{"casa", i < 16 ? i + 1 : i + 33}, {"figura", "arte/folha.png"}, {"recorte", piece(1 + i / 16)}});
    give_art(board), board.put("t", chess), fit(board, Desk), board.open("t");
    const auto before = std::chrono::steady_clock::now();
    for (int i = 0; i < 500; i++) brush.begin(1920, 1080), board.update({}), draw_screens(brush, board);
    printf("um quadro do tabuleiro de xadrez, 64 casas e 32 peças: %.1f µs\n", std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - before).count() / 500);
    Screens s;
    s.load(folder), fit(s, Desk), s.open("opcoes");
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 2000; i++) brush.begin(1920, 1080), s.update({}), draw_screens(brush, s);
    printf("um quadro da tela de opções, entrada, contas e desenho: %.1f µs\n", std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / 2000);
}

int main(int, char** argv) {
    if (!brush.open({font = argv[1]})) return 1;
    file(), places(argv[2]), used(), in_sight(), stack(), scripted(slurp(argv[3])), front(), tight(), low(), orders(), shrunk(), figures(), boards(), covered(), cut(), example(argv[2]), cost(argv[2]);
    check(stolen == 0, "os tipos de dentro das telas não se misturam com os de outro módulo: " + std::to_string(stolen) + " chamadas trocadas");
    printf("%d conferências, %d erro(s)\n", done, errors);
    return errors ? 1 : 0;
}
