// SPDX-License-Identifier: MIT
// A arrumação dos painéis, sem janela nem placa de vídeo: encaixar, arrastar, guardar, ler de volta e não cair com arquivo estragado.
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

#include "atelie/dock.h"
#include "atelie/dock_view.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }

static const std::vector<Dock::Panel> Panels = {{"pecas", "Peças"}, {"vista", "Vista"}, {"propriedades", "Propriedades"}, {"arquivos", "Arquivos"}, {"conversa", "Conversa"}};
static const std::string Usual = "atelie-paineis 1\nlado 0.2\n  abas 0 pecas\n  pilha 0.72\n    lado 0.75\n      abas 0 vista\n      abas 0 propriedades\n    abas 0 arquivos conversa\n";
static const Rect Window = {0, 0, 1920, 1080};
static bool near(float a, float b) { return std::fabs(a - b) < .05f; }
static bool same(Rect a, Rect b) { return near(a.x, b.x) && near(a.y, b.y) && near(a.w, b.w) && near(a.h, b.h); }
static Rect at(const Dock& d, const std::string& panel) { const Dock::Pane* p = d.pane(panel); return p ? p->all : Rect{}; }
static std::string front(const Dock& d, const std::string& panel) { const Dock::Pane* p = d.pane(panel); return p ? p->tabs[size_t(p->active)] : ""; }
static float middle_x(Rect r) { return r.x + r.w / 2; }
static float middle_y(Rect r) { return r.y + r.h / 2; }
// Os lugares e as divisórias cobrem a área inteira, sem um entrar no outro e sem medida que não seja número.
static bool tiles(const Dock& d, Rect area) {
    std::vector<Rect> all;
    for (const auto& p : d.panes()) all.push_back(p.all);
    for (const auto& b : d.dividers()) all.push_back(b.rect);
    float covered = 0;
    for (size_t i = 0; i < all.size(); i++) {
        const Rect& a = all[i];
        if (!std::isfinite(a.x + a.y + a.w + a.h) || a.w < 0 || a.h < 0 || a.x < area.x - .05f || a.y < area.y - .05f || a.x + a.w > area.x + area.w + .05f || a.y + a.h > area.y + area.h + .05f) return false;
        covered += a.w * a.h;
        for (size_t k = i + 1; k < all.size(); k++) if (std::min(a.x + a.w, all[k].x + all[k].w) - std::max(a.x, all[k].x) > .05f && std::min(a.y + a.h, all[k].y + all[k].h) - std::max(a.y, all[k].y) > .05f) return false;
    }
    return std::fabs(covered - area.w * area.h) < area.w * area.h * 1e-4f;
}
// Arrasta do primeiro ponto ao segundo, em passos, e solta. Devolve o que `drag` disse ao soltar.
static bool pull(Dock& d, float from_x, float from_y, float x, float y) {
    for (int i = 0; i <= 4; i++) d.drag(true, from_x, from_y, from_x + (x - from_x) * float(i) / 4, from_y + (y - from_y) * float(i) / 4);
    return d.drag(false, 0, 0, 0, 0);
}

static void standard() {
    Dock d(Panels, Usual);
    d.place(Window);
    check(d.panes().size() == 4 && d.dividers().size() == 3 && tiles(d, Window), "a arrumação padrão tem quatro lugares e três divisórias, e cobre a janela");
    check(same(at(d, "pecas"), {0, 0, 382.8f, 1080}) && same(at(d, "vista"), {388.8f, 0, 1143.9f, 773.28f}), "cada painel fica com a parte que o arquivo diz");
    check(d.pane("arquivos") == d.pane("conversa") && front(d, "conversa") == "arquivos" && near(at(d, "arquivos").y, 779.28f), "dois no mesmo lugar são duas abas, e a primeira está à frente");
    const Dock::Pane& p = *d.pane("arquivos");
    check(same(p.bar, {p.all.x, p.all.y, p.all.w, 34}) && near(p.body.y, p.all.y + 34) && near(p.body.h, p.all.h - 34) && same(p.tab(1), {p.all.x + 190, p.all.y, 190, 34}), "o lugar tem a faixa das abas em cima e o miolo embaixo");
    check(d.title("pecas") == "Peças" && d.title("nada") == "nada" && !d.pane("nada"), "o título vem do painel, e o que não existe não tem lugar");
    Dock wrong(Panels, "isto não é uma arrumação");
    wrong.place(Window);
    check(wrong.panes().size() == 1 && wrong.panes()[0].tabs.size() == 5, "com a padrão estragada, todos viram abas de um lugar só");
}
static void docking() {
    Dock d(Panels, Usual);
    d.place(Window);
    const Rect view = at(d, "vista");
    check(d.dock("conversa", "vista", Side::Right) && d.panes().size() == 5 && tiles(d, Window), "um painel sai das abas e ganha lugar ao lado de outro");
    check(same(at(d, "vista"), {view.x, view.y, (view.w - 6) / 2, view.h}) && same(at(d, "conversa"), {view.x + (view.w - 6) / 2 + 6, view.y, (view.w - 6) / 2, view.h}), "ele fica com a metade da direita");
    check(d.pane("arquivos")->tabs == std::vector<std::string>{"arquivos"}, "e some das abas de onde saiu");
    const Rect files = at(d, "arquivos");
    check(d.dock("arquivos", "", Side::Left) && d.panes().size() == 5 && tiles(d, Window) && same(at(d, "arquivos"), {0, 0, 1914 * .25f, 1080}), "na borda da janela, ocupa um quarto dela, de cima a baixo");
    check(near(at(d, "vista").h, 1080) && files.h < 400, "e o lugar que ficou vazio some: o vizinho toma o espaço");
    check(d.dock("pecas", "vista", Side::Middle) && d.pane("pecas") == d.pane("vista") && front(d, "vista") == "pecas" && d.pane("vista")->tabs == std::vector<std::string>{"vista", "pecas"}, "no meio de outro, vira aba dele e vem para a frente");
    const Rect props = at(d, "propriedades");
    check(d.dock("pecas", "propriedades", Side::Top) && same(at(d, "pecas"), {props.x, props.y, props.w, (props.h - 6) / 2}) && near(at(d, "propriedades").y, props.y + (props.h - 6) / 2 + 6), "em cima de outro, fica com a metade de cima");
    check(d.dock("pecas", "", Side::Bottom) && same(at(d, "pecas"), {0, 1080 - 1074 * .25f, 1920, 1074 * .25f}) && tiles(d, Window), "na borda de baixo, fica com a largura inteira");
    const std::string before = d.write();
    check(!d.dock("vista", "vista", Side::Left) && !d.dock("nada", "vista", Side::Left) && !d.dock("vista", "nada", Side::Left) && !d.dock("vista", "", Side::Middle), "encaixe sem sentido é recusado");
    check(!d.dock("vista", "vista", Side::Middle) && d.write() == before, "e não muda nada");
    Dock one({{"so", "Só"}}, "atelie-paineis 1\nabas 0 so\n");
    one.place(Window);
    check(!one.dock("so", "", Side::Left) && one.panes().size() == 1 && same(one.panes()[0].all, Window), "o único painel da janela fica onde está");
    Dock two({{"a", "A"}, {"b", "B"}}, "atelie-paineis 1\nabas 1 a b\n");
    two.place(Window);
    check(two.dock("b", "a", Side::Left) && near(at(two, "b").x, 0) && near(at(two, "a").x, 963) && two.dock("b", "a", Side::Middle) && two.panes().size() == 1 && front(two, "a") == "b", "duas abas viram dois lugares, e voltam a ser duas abas");
    check(two.dock("a", "", Side::Right) && near(at(two, "a").w, 478.5f) && two.dock("a", "", Side::Left) && near(at(two, "a").x, 0), "o que já está numa borda da janela pode ir para a outra");
}
static void dividers() {
    Dock d(Panels, Usual);
    d.place(Window);
    check(pull(d, 385, 500, 600, 500) && same(at(d, "pecas"), {0, 0, 597, 1080}) && near(at(d, "vista").x, 603) && tiles(d, Window), "a divisória anda com o ponteiro, e os dois lados acompanham");
    check(pull(d, 600, 500, 10, 500) && near(at(d, "pecas").w, 160), "ela para quando o lado que encolhe chega ao tamanho mínimo");
    check(d.write().rfind("atelie-paineis 1\nlado 0.08359457\n", 0) == 0, "e a parte que vai para o arquivo é a que se vê, e não a que o ponteiro pediu");
    check(pull(d, 163, 500, 1900, 500) && near(at(d, "pecas").w, 1914 - 326) && near(at(d, "vista").w, 160) && near(at(d, "propriedades").w, 160), "e também do outro lado, onde o mínimo é a soma dos dois que estão ali");
    const float line = d.dividers()[1].rect.y;
    check(d.dividers()[1].stacked && pull(d, 1800, line + 3, 1800, 30) && near(at(d, "vista").h, 154) && near(at(d, "arquivos").y, 160), "a divisória deitada anda para cima e para baixo, e o mínimo conta a faixa das abas");
    const std::string before = d.write();
    check(!pull(d, 100, 500, 900, 700) && d.write() == before, "arrastar pelo miolo de um painel não muda nada");
    d.drag(true, 1591, 300, 1591, 300), d.drag(true, 1591, 300, 900, 300);
    const bool went = d.write() != before;
    d.cancel(), d.drag(true, 1591, 300, 700, 300);
    check(went && !d.drag(false, 0, 0, 0, 0) && d.write() == before, "largada no meio do arrasto, a divisória volta para onde estava");
    Dock tight(Panels, Usual);
    tight.grip = 0, tight.place(Window);
    check(!pull(tight, 381, 500, 700, 500) && pull(tight, 383, 500, 700, 500), "só pega a divisória quem começa em cima dela");
}
static void carrying() {
    Dock d(Panels, Usual);
    d.place(Window);
    const std::string usual = d.write();
    const Rect tab = d.pane("conversa")->tab(1), view = at(d, "vista");
    d.drag(true, middle_x(tab), middle_y(tab), middle_x(tab), middle_y(tab));
    check(d.carried() == "conversa" && front(d, "arquivos") == "conversa" && !d.aim().valid, "quem começa numa aba leva o painel dela, que vem para a frente; em cima do próprio lugar não há onde cair");
    d.drag(true, middle_x(tab), middle_y(tab), view.x + view.w * .9f, middle_y(view));
    check(d.aim().valid && d.aim().side == Side::Right && d.aim().beside == "vista" && same(d.aim().rect, {view.x + (view.w - 6) / 2 + 6, view.y, (view.w - 6) / 2, view.h}) && near(d.pointer_x, view.x + view.w * .9f), "enquanto arrasta, mostra a metade em que vai cair");
    d.drag(true, middle_x(tab), middle_y(tab), middle_x(view), middle_y(view));
    check(d.aim().valid && d.aim().side == Side::Middle && same(d.aim().rect, view), "no miolo de outro, vai virar aba dele");
    d.drag(true, middle_x(tab), middle_y(tab), view.x + 300, view.y + 25);
    check(d.aim().valid && d.aim().side == Side::Middle && d.aim().beside == "vista", "na faixa das abas também");
    d.drag(true, middle_x(tab), middle_y(tab), 5, 500);
    check(d.aim().valid && d.aim().side == Side::Left && d.aim().beside.empty() && same(d.aim().rect, {0, 0, 1914 * .25f, 1080}), "junto da borda da janela, vai para a borda");
    d.drag(true, middle_x(tab), middle_y(tab), 385, 500);
    check(!d.aim().valid, "em cima de uma divisória não cai");
    d.drag(true, middle_x(tab), middle_y(tab), 5000, 500);
    check(!d.aim().valid && d.write() != usual, "nem fora da janela");
    d.drag(true, middle_x(tab), middle_y(tab), middle_x(view), middle_y(view)), d.cancel();
    d.drag(true, middle_x(tab), middle_y(tab), middle_x(view), middle_y(view));
    check(d.carried().empty() && !d.aim().valid && !d.drag(false, 0, 0, 0, 0) && d.pane("conversa") == d.pane("arquivos"), "largado no meio do arrasto, o painel não é pego de novo até o dedo sair, e fica onde estava");

    check(pull(d, middle_x(tab), middle_y(tab), view.x + view.w * .9f, middle_y(view)) && d.carried().empty() && near(at(d, "conversa").x, view.x + (view.w - 6) / 2 + 6) && d.panes().size() == 5, "soltar encaixa onde mostrava");
    const std::string moved = d.write();
    const Rect talk = at(d, "conversa");
    check(!pull(d, talk.x + 20, talk.y + 10, middle_x(talk), middle_y(talk)) && d.write() == moved, "soltar em cima do próprio lugar, sozinho nele, não muda nada");
    check(!pull(d, talk.x + 20, talk.y + 10, 385, 500) && d.write() == moved, "soltar onde não cabe também não");
    const Rect files = at(d, "arquivos");
    check(pull(d, files.x + 900, files.y + 10, talk.x + 50, talk.y + 25) && d.pane("arquivos") == d.pane("conversa") && front(d, "conversa") == "arquivos", "quem pega no resto da faixa leva o painel que está à frente");
    const Rect first = d.pane("conversa")->tab(0);
    check(d.tap(middle_x(first), middle_y(first)) && front(d, "arquivos") == "conversa" && !d.tap(middle_x(first), middle_y(first)) && !d.tap(middle_x(view), middle_y(view)), "um toque na aba a traz para a frente");

    Dock narrow(Panels, Usual);
    narrow.place(Window);
    pull(narrow, 385, 500, 10, 500);
    const Rect pieces = at(narrow, "pecas");
    check(!narrow.aim_at("conversa", pieces.x + 30, 500).valid && narrow.aim_at("conversa", pieces.x + 80, 1050).valid && narrow.aim_at("conversa", pieces.x + 80, 1050).side == Side::Bottom, "num lugar estreito não cabem dois lado a lado, mas cabem um em cima do outro");
    check(!narrow.aim_at("nada", 500, 500).valid, "o que não existe não cai em lugar nenhum");
}
// A aba de trás vem para a frente só enquanto é levada. Se o arrasto não muda nada, volta a que estava: a tela fica igual ao que foi guardado.
static void returning() {
    for (const bool escaped : {false, true}) {
        Dock d(Panels, Usual);
        d.place(Window);
        const Rect tab = d.pane("conversa")->tab(1);
        const bool told = d.drag(true, middle_x(tab), middle_y(tab), middle_x(tab), middle_y(tab)) || d.drag(true, middle_x(tab), middle_y(tab), middle_x(tab) + 3, middle_y(tab));
        const bool came = front(d, "arquivos") == "conversa";
        if (escaped) d.cancel();
        const bool dropped = d.drag(false, 0, 0, 0, 0);
        check(came && !told && !dropped && front(d, "arquivos") == "arquivos" && d.write() == Usual, escaped ? "largado com Esc, volta para a frente a aba que estava, e nada há para guardar" : "solta no próprio lugar, volta para a frente a aba que estava, e nada há para guardar");
    }
    Dock d(Panels, Usual);
    d.place(Window);
    d.dock("pecas", "arquivos", Side::Middle);              // três abas, e a última à frente
    const std::string three = d.write();
    Rect tab = d.pane("arquivos")->tab(0);
    d.drag(true, middle_x(tab), middle_y(tab), middle_x(tab), middle_y(tab));
    const bool came = front(d, "pecas") == "arquivos";
    d.cancel(), d.drag(false, 0, 0, 0, 0);
    check(came && front(d, "arquivos") == "pecas" && d.write() == three, "quem volta é a que estava à frente, e não a primeira");
    tab = d.pane("arquivos")->tab(2);
    d.drag(true, middle_x(tab), middle_y(tab), middle_x(tab), middle_y(tab)), d.cancel(), d.drag(false, 0, 0, 0, 0);
    check(front(d, "arquivos") == "pecas" && d.write() == three, "pegar e largar a que já está à frente não muda nada");
    const Rect view = at(d, "vista");
    tab = d.pane("arquivos")->tab(0);
    check(pull(d, middle_x(tab), middle_y(tab), view.x + view.w * .9f, middle_y(view)) && d.pane("arquivos") != d.pane("pecas") && front(d, "conversa") == "pecas", "solta em outro lugar, a aba sai, e onde ela morava continua à frente a que estava");
}
static std::string slurp(const std::filesystem::path& file) { std::ifstream in(file, std::ios::binary); std::stringstream all; all << in.rdbuf(); return all.str(); }
static void spit(const std::filesystem::path& file, const std::string& text) { std::ofstream(file, std::ios::binary) << text; }
static void files(const std::filesystem::path& folder) {
    Dock d(Panels, Usual);
    d.place(Window);
    check(d.write() == Usual, "a arrumação se escreve com o número da versão na primeira linha e um nó por linha");
    d.dock("conversa", "vista", Side::Right), d.dock("pecas", "", Side::Bottom), pull(d, 1438, 300, 1500, 300), d.dock("arquivos", "propriedades", Side::Middle);
    const std::string text = d.write();
    Dock back(Panels, Usual);
    back.place(Window);
    check(back.read(text) && back.write() == text, "ler e escrever de novo dá o mesmo texto");
    bool equal = back.panes().size() == d.panes().size();
    for (size_t i = 0; equal && i < d.panes().size(); i++) equal = same(back.panes()[i].all, d.panes()[i].all) && back.panes()[i].tabs == d.panes()[i].tabs && back.panes()[i].active == d.panes()[i].active;
    check(equal, "e cada painel volta para o mesmo lugar, com a mesma aba à frente");
    check(d.save(folder / "nova" / "pasta") && slurp(folder / "nova" / "pasta" / "paineis.txt") == text && !std::filesystem::exists(folder / "nova" / "pasta" / "paineis.txt.novo"), "guarda na pasta pedida, criando a que faltar");
    Dock reopened(Panels, Usual);
    reopened.place(Window);
    check(reopened.load(folder / "nova" / "pasta") && reopened.write() == text, "ao reabrir, a arrumação é a que foi guardada");
    spit(folder / "arquivo", "x");
    check(!d.save(folder / "arquivo" / "dentro"), "onde não dá para gravar, diz que não gravou");

    Dock tolerant(Panels, Usual);
    check(tolerant.read("atelie-paineis 1\r\nlado 0.5\r\nabas 0 vista fantasma\r\nabas 1 pecas arquivos conversa\r\n") && tolerant.write() == "atelie-paineis 1\nlado 0.5\n  abas 0 vista propriedades\n  abas 1 pecas arquivos conversa\n",
          "painel que o programa não tem sai, e o que o arquivo não conhecia entra como aba do primeiro lugar");
    check(tolerant.read("atelie-paineis 1\nlado 0.2\nabas 0 pecas\nlado 0.7\nabas 1 vista arquivos\nabas 0 propriedades\n") && tolerant.write() == "atelie-paineis 1\nlado 0.2\n  abas 0 pecas\n  lado 0.7\n    abas 1 vista arquivos conversa\n    abas 0 propriedades\n",
          "painel novo que divide o lugar com outro na arrumação padrão vai para junto dele, sem tomar a frente");
    check(tolerant.read("atelie-paineis 1\n\nlado 0.5\n   abas 1 fantasma vista\n\nlado 0.5\nabas 0 sumido\nabas 0 pecas propriedades arquivos conversa\n") && tolerant.write() == "atelie-paineis 1\nlado 0.5\n  abas 0 vista\n  abas 0 pecas propriedades arquivos conversa\n",
          "lugar que fica vazio some, e linha em branco e recuo não contam");
}
static void broken(const std::filesystem::path& folder) {
    std::string deep = "atelie-paineis 1\n", huge = Usual;
    for (int i = 0; i < 40; i++) deep += "lado 0.5\nabas 0 x" + std::to_string(i) + "\n";
    deep += "abas 0 pecas vista propriedades arquivos conversa\n";
    while (huge.size() <= Dock::MaxFile) huge += "\n\n\n\n\n\n\n\n";
    const std::pair<const char*, std::string> cases[] = {
        {"vazio", ""}, {"lixo", "lixo \x01\xff\xfe qualquer"}, {"com zeros no meio", std::string("atelie-paineis 1\nabas 0 pecas\0vista\n", 35) + std::string(40, '\0')},
        {"de versão que não conhecemos", "atelie-paineis 2\nabas 0 pecas vista propriedades arquivos conversa\n"},
        {"de outra coisa", "atelie-momentos 1\nabas 0 pecas vista propriedades arquivos conversa\n"}, {"só com a primeira linha", "atelie-paineis 1\n"},
        {"cortado no meio", "atelie-paineis 1\nlado 0.2\n  abas 0 pecas\n  pilha 0.72\n    abas 0 vista\n"},
        {"com linha sobrando", "atelie-paineis 1\nabas 0 pecas vista propriedades arquivos\nabas 0 conversa\n"},
        {"com palavra que não existe", "atelie-paineis 1\ngrade 0.5\nabas 0 pecas\nabas 0 vista\n"},
        {"com parte zero", "atelie-paineis 1\nlado 0\nabas 0 pecas\nabas 0 vista\n"}, {"com parte maior que tudo", "atelie-paineis 1\nlado 1.5\nabas 0 pecas\nabas 0 vista\n"},
        {"com parte negativa", "atelie-paineis 1\npilha -0.5\nabas 0 pecas\nabas 0 vista\n"}, {"com parte que não é número", "atelie-paineis 1\nlado nan\nabas 0 pecas\nabas 0 vista\n"},
        {"com parte infinita", "atelie-paineis 1\nlado inf\nabas 0 pecas\nabas 0 vista\n"}, {"com letra na parte", "atelie-paineis 1\nlado 0.5x\nabas 0 pecas\nabas 0 vista\n"},
        {"com parte a mais", "atelie-paineis 1\nlado 0.5 0.5\nabas 0 pecas\nabas 0 vista\n"}, {"com aba à frente que não existe", "atelie-paineis 1\nabas 5 pecas vista propriedades arquivos conversa\n"},
        {"com aba à frente negativa", "atelie-paineis 1\nabas -1 pecas vista\n"}, {"com abas sem painel", "atelie-paineis 1\nlado 0.5\nabas 0\nabas 0 vista\n"},
        {"com o mesmo painel em dois lugares", "atelie-paineis 1\nlado 0.5\nabas 0 pecas vista\nabas 0 vista\n"}, {"com o mesmo painel duas vezes nas abas", "atelie-paineis 1\nabas 0 pecas pecas\n"},
        {"só com painéis que não existem", "atelie-paineis 1\nlado 0.5\nabas 0 fantasma\nabas 0 sumido\n"}, {"fundo demais", deep}, {"grande demais", huge}};
    std::filesystem::create_directories(folder);
    for (const auto& [name, text] : cases) {
        Dock d(Panels, Usual);
        d.place(Window), d.dock("conversa", "", Side::Left);
        const std::string mine = d.write();
        check(!d.read(text) && d.write() == mine, std::string("arquivo ") + name + " é recusado, e quem leu fica como estava");
        spit(folder / "paineis.txt", text);
        check(!d.load(folder) && d.write() == Usual && tiles(d, Window), std::string("ao abrir com arquivo ") + name + ", fica a arrumação padrão");
    }
    Dock d(Panels, Usual);
    d.place(Window), d.dock("conversa", "", Side::Left);
    check(!d.load(folder / "não-existe") && d.write() == Usual, "sem arquivo, fica a arrumação padrão");
    std::filesystem::remove(folder / "paineis.txt"), std::filesystem::create_directories(folder / "paineis.txt");
    d.dock("conversa", "", Side::Left);
    check(!d.load(folder) && d.write() == Usual && !d.save(folder), "com uma pasta no lugar do arquivo, também, e gravar diz que não deu");
}
static void small() {
    Dock d(Panels, Usual);
    d.place(Window);
    const std::string before = d.write();
    const Rect view = at(d, "vista");
    for (const Rect tiny : {Rect{0, 0, 300, 200}, Rect{10, 20, 1, 1}, Rect{0, 0, 0, 0}, Rect{0, 0, 600, 1080}}) {
        d.place(tiny);
        bool sound = true;
        for (const auto& p : d.panes()) sound &= std::isfinite(p.all.x + p.all.y + p.all.w + p.all.h + p.body.h + p.tab_width) && p.all.w >= 0 && p.all.h >= 0 && p.body.h >= 0 && p.all.x + p.all.w <= tiny.x + tiny.w + .05f && p.all.y + p.all.h <= tiny.y + tiny.h + .05f;
        check(sound && d.panes().size() == 4, "numa janela menor que o mínimo de todos, os painéis se apertam sem medida negativa nem fora dela");
        d.drag(true, 1, 1, 2, 2), d.drag(false, 0, 0, 0, 0), d.tap(1, 1), d.aim_at("vista", 1, 1);
    }
    d.place({0, 0, 700, 1080});
    check(near(at(d, "pecas").w, 160) && near(at(d, "vista").w + at(d, "propriedades").w, 700 - 160 - 12), "na janela estreita, cada um guarda o seu mínimo enquanto dá");
    d.place(Window);
    check(d.write() == before && same(at(d, "vista"), view), "e, quando a janela volta ao tamanho, cada um volta ao que tinha");
}

// O desenho, até onde dá para conferir sem placa de vídeo: o que o pincel recebeu.
static void view(const std::string& font) {
    Brush brush;
    check(brush.open({font}), "a letra abre");
    brush.begin(1920, 1080);
    Dock d(Panels, Usual);
    d.place({0, 0, brush.width, brush.height});
    std::vector<std::pair<std::string, Rect>> bodies;
    const auto paint = [&] { brush.begin(1920, 1080), bodies.clear(), draw_dock(brush, d, [&](const std::string& panel, Rect body) { bodies.push_back({panel, body}); }); return brush.quads.size(); };
    const auto covers = [&](Rect r) {                      // há um retângulo liso do tamanho deste?
        for (const Brush::Quad& q : brush.quads) if (q.textured == 0 && std::fabs(q.center[0] - r.x - r.w / 2) <= 1 && std::fabs(q.center[1] - r.y - r.h / 2) <= 1 && std::fabs(q.size[0] - r.w) <= 1 && std::fabs(q.size[1] - r.h) <= 1) return true;
        return false;
    };
    const size_t still = paint();
    check(bodies.size() == 4 && bodies[0].first == "pecas" && bodies[3].first == "arquivos" && same(bodies[3].second, d.pane("arquivos")->body), "o miolo é pedido uma vez por lugar, para o painel que está à frente");
    check(still > 40 && covers(d.pane("vista")->body) && covers(d.pane("vista")->bar) && covers(d.dividers()[0].rect) && covers(d.pane("conversa")->tab(0)) && !covers(d.pane("conversa")->tab(1)), "cada lugar tem fundo, faixa e divisória, e só a aba da frente é destacada");
    const Rect tab = d.pane("conversa")->tab(1), spot = d.pane("vista")->all;
    d.drag(true, middle_x(tab), middle_y(tab), spot.x + spot.w * .9f, middle_y(spot));
    const Rect target = d.aim().rect;
    check(!covers(target) && paint() > still && covers(target) && covers(d.pane("conversa")->tab(1)) && bodies.size() == 4 && bodies[3].first == "conversa", "arrastando, aparece o lugar onde o painel vai cair, e a aba dele vem para a frente");
    d.cancel();
    check(paint() == still && !covers(target), "largado, o desenho volta ao de antes");
    // O miolo sem fundo: para o que a placa de vídeo desenhou por baixo aparecer, como a cena 3D da vista.
    brush.begin(1920, 1080), bodies.clear();
    draw_dock(brush, d, [&](const std::string& panel, Rect body) { bodies.push_back({panel, body}); }, {"vista"});
    check(brush.quads.size() == still - 1 && !covers(d.pane("vista")->body) && covers(d.pane("vista")->bar) && covers(d.pane("pecas")->body) && bodies.size() == 4 && bodies[1].first == "vista", "o painel dito fica sem o fundo do miolo, e o resto igual");
    const Dock::Pane& shared = *d.pane("arquivos");         // o lugar com duas abas
    brush.begin(1920, 1080), draw_dock(brush, d, {}, {shared.tabs[size_t(1 - shared.active)]});
    check(shared.tabs.size() == 2 && brush.quads.size() == still && covers(shared.body), "atrás de outra aba, ele não tira o fundo de quem está à frente");
    d.place({0, 0, 0, 0});
    check(paint() < still && bodies.empty(), "sem tamanho nenhum, nada de miolo");
}

int main(int argc, char** argv) {
    const auto folder = std::filesystem::temp_directory_path() / ("atelie-dock-" + std::to_string(std::hash<std::string>{}(std::filesystem::current_path().string())));
    std::filesystem::remove_all(folder), std::filesystem::create_directories(folder);
    standard(), docking(), dividers(), carrying(), returning(), files(folder), broken(folder / "estragados"), small();
    if (argc > 1) view(argv[1]);
    std::filesystem::remove_all(folder);
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
