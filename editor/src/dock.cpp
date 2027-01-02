// SPDX-License-Identifier: MIT
#include "atelie/dock.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <set>
#include <sstream>

namespace atelie {
struct Dock::Node {
    std::unique_ptr<Node> a, b;                             // os dois lados de uma divisão; sem eles, é um lugar com abas
    bool stacked = false;                                   // `a` em cima de `b`, e não à esquerda
    float share = .5f;                                      // a parte que fica com `a`
    std::vector<std::string> tabs;
    int active = 0;
    Rect rect;
    bool leaf() const { return !a; }
};

template <class T> static bool number(const std::string& s, T& value) {
    const auto read = std::from_chars(s.data(), s.data() + s.size(), value);
    return read.ec == std::errc() && read.ptr == s.data() + s.size();
}

Dock::Dock(std::vector<Panel> list, std::string usual) : panels(std::move(list)), standard(std::move(usual)) { reset(); }
Dock::~Dock() = default;
bool Dock::known(const std::string& panel) const { return std::any_of(panels.begin(), panels.end(), [&](const Panel& p) { return p.id == panel; }); }
const std::string& Dock::title(const std::string& panel) const {
    for (const Panel& p : panels) if (p.id == panel) return p.title;
    return panel;
}
Rect Dock::Pane::tab(int i) const { return {bar.x + tab_width * float(i), bar.y, tab_width, bar.h}; }
const Dock::Pane* Dock::pane(const std::string& panel) const {
    for (const Pane& p : placed) if (std::find(p.tabs.begin(), p.tabs.end(), panel) != p.tabs.end()) return &p;
    return nullptr;
}

// ---- a árvore ----
Dock::Node* Dock::find(Node* top, const std::string& panel) {
    if (!top->leaf()) { Node* in_a = find(top->a.get(), panel); return in_a ? in_a : find(top->b.get(), panel); }
    return std::find(top->tabs.begin(), top->tabs.end(), panel) != top->tabs.end() ? top : nullptr;
}
Dock::Node* Dock::parent_of(Node* top, const Node* child) {
    if (top->leaf()) return nullptr;
    if (top->a.get() == child || top->b.get() == child) return top;
    Node* in_a = parent_of(top->a.get(), child);
    return in_a ? in_a : parent_of(top->b.get(), child);
}
std::unique_ptr<Dock::Node>& Dock::slot(Node* n) {
    Node* parent = parent_of(root.get(), n);
    return !parent ? root : parent->a.get() == n ? parent->a : parent->b;
}

// ---- guardar e ler ----
void Dock::emit(const Node& n, int depth, std::string& out) {
    out.append(size_t(depth) * 2, ' ');                     // o recuo é só para quem lê
    if (n.leaf()) {
        out += "abas " + std::to_string(n.active);
        for (const std::string& tab : n.tabs) out += " " + tab;
        out += "\n";
        return;
    }
    char text[32];                                          // o menor texto que volta ao mesmo número
    out += (n.stacked ? "pilha " : "lado ") + std::string(text, std::to_chars(text, text + sizeof text, n.share).ptr) + "\n";
    emit(*n.a, depth + 1, out), emit(*n.b, depth + 1, out);
}
std::string Dock::write() const {
    std::string out = Header;
    emit(*root, 0, out);
    return out;
}
// Um nó por linha, o pai antes dos dois filhos. Nulo se a linha não se entende, se falta filho ou se a árvore é funda demais para ser de verdade.
std::unique_ptr<Dock::Node> Dock::parse(const std::vector<std::vector<std::string>>& lines, size_t& at, int depth) {
    if (at >= lines.size() || depth > 32) return nullptr;
    const std::vector<std::string>& line = lines[at++];
    auto n = std::make_unique<Node>();
    if (line[0] == "abas") {
        if (line.size() < 3 || !number(line[1], n->active) || n->active < 0 || n->active >= int(line.size()) - 2) return nullptr;
        n->tabs.assign(line.begin() + 2, line.end());
        return n;
    }
    if ((line[0] != "lado" && line[0] != "pilha") || line.size() != 2 || !number(line[1], n->share) || !(n->share > 0 && n->share < 1)) return nullptr;
    n->stacked = line[0] == "pilha";
    if (!(n->a = parse(lines, at, depth + 1)) || !(n->b = parse(lines, at, depth + 1))) return nullptr;
    return n;
}
std::unique_ptr<Dock::Node> Dock::tree(const std::string& text) {
    if (text.size() > MaxFile) return nullptr;
    std::vector<std::vector<std::string>> lines;
    std::istringstream all(text);
    for (std::string line; std::getline(all, line);) {
        std::istringstream words(line);
        std::vector<std::string> found;
        for (std::string word; words >> word;) found.push_back(word);
        if (!found.empty()) lines.push_back(std::move(found));
    }
    if (lines.empty() || lines[0] != std::vector<std::string>{"atelie-paineis", "1"}) return nullptr;  // de outra versão, ou de outra coisa
    size_t at = 1;
    std::unique_ptr<Node> found = parse(lines, at, 0);
    return at == lines.size() ? std::move(found) : nullptr;
}
bool Dock::read(const std::string& text) {
    std::unique_ptr<Node> fresh = tree(text);
    if (!fresh) return false;

    // Painel que este programa não tem sai, e o lugar que ficar vazio some. Painel em dois lugares é arquivo estragado.
    std::set<std::string> seen;
    bool twice = false;
    const auto tidy = [&](const auto& self, std::unique_ptr<Node>& n) -> void {
        if (n->leaf()) {
            const std::string chosen = n->tabs[size_t(n->active)];
            std::erase_if(n->tabs, [&](const std::string& tab) { return !known(tab) || (twice |= !seen.insert(tab).second, false); });
            n->active = std::max(0, int(std::find(n->tabs.begin(), n->tabs.end(), chosen) - n->tabs.begin())) % std::max(1, int(n->tabs.size()));
            if (n->tabs.empty()) n.reset();
            return;
        }
        self(self, n->a), self(self, n->b);
        if (!n->a || !n->b) { std::unique_ptr<Node> kept = std::move(n->a ? n->a : n->b); n = std::move(kept); }
    };
    tidy(tidy, fresh);
    if (twice || !fresh) return false;
    Node* first = fresh.get();
    while (!first->leaf()) first = first->a.get();
    const std::unique_ptr<Node> usual = tree(standard);
    for (const Panel& p : panels) if (!seen.count(p.id)) {  // painel novo, que o arquivo não conhecia: fica com quem ele divide o lugar na arrumação padrão
        const Node* there = usual ? find(usual.get(), p.id) : nullptr;
        Node* to = nullptr;
        for (size_t i = 0; there && !to && i < there->tabs.size(); i++) if (there->tabs[i] != p.id) to = find(fresh.get(), there->tabs[i]);
        (to ? to : first)->tabs.push_back(p.id);
    }
    cancel(), root = std::move(fresh), place(area);
    return true;
}
bool Dock::save(const std::filesystem::path& folder) const {
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    const std::filesystem::path fresh = folder / (File + ".novo");
    {
        std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
        out << write();
        if (!out.flush()) return false;
    }
    std::filesystem::rename(fresh, folder / File, error);   // troca de uma vez: quem cair no meio não deixa arquivo pela metade
    if (!error) return true;
    std::filesystem::remove(fresh, error);
    return false;
}
bool Dock::load(const std::filesystem::path& folder) {
    std::string text(MaxFile + 1, '\0');                    // um a mais, para o arquivo grande demais ser recusado sem ser lido inteiro
    std::ifstream in(folder / File, std::ios::binary);
    in.read(text.data(), std::streamsize(text.size()));
    text.resize(size_t(std::max<std::streamsize>(in.gcount(), 0)));
    if (in.bad() || !read(text)) { reset(); return false; }
    return true;
}
void Dock::reset() {
    if (read(standard)) return;
    cancel(), root = std::make_unique<Node>();              // a padrão não se entende: todos num lugar só
    for (const Panel& p : panels) root->tabs.push_back(p.id);
    place(area);
}

// ---- onde está cada coisa ----
Dock::Size Dock::least(const Node& n) const {
    if (n.leaf()) return {min_width, min_height + bar};
    const Size a = least(*n.a), b = least(*n.b);
    return n.stacked ? Size{std::max(a.w, b.w), a.h + gap + b.h} : Size{a.w + gap + b.w, std::max(a.h, b.h)};
}
void Dock::arrange(Node& n, Rect r) {
    n.rect = r;
    if (n.leaf()) {
        Pane p;
        p.all = r, p.bar = {r.x, r.y, r.w, std::min(bar, r.h)}, p.body = {r.x, r.y + p.bar.h, r.w, r.h - p.bar.h};
        p.tabs = n.tabs, p.active = n.active, p.tab_width = n.tabs.empty() ? 0 : std::min(tab_width, r.w / float(n.tabs.size()));
        placed.push_back(std::move(p));
        return;
    }
    const Size a = least(*n.a), b = least(*n.b);
    const float space = std::min(gap, n.stacked ? r.h : r.w), room = (n.stacked ? r.h : r.w) - space, low = n.stacked ? a.h : a.w, least_b = n.stacked ? b.h : b.w;
    // Cada lado fica pelo menos com o seu mínimo. Se a janela não dá para os dois, eles se apertam na proporção do mínimo de cada um.
    const float first = low <= room - least_b ? std::clamp(n.share * room, low, room - least_b) : room * low / (low + least_b);
    bars.push_back({n.stacked ? Rect{r.x, r.y + first, r.w, space} : Rect{r.x + first, r.y, space, r.h}, n.stacked}), split_of.push_back(&n);
    if (n.stacked) arrange(*n.a, {r.x, r.y, r.w, first}), arrange(*n.b, {r.x, r.y + first + space, r.w, room - first});
    else arrange(*n.a, {r.x, r.y, first, r.h}), arrange(*n.b, {r.x + first + space, r.y, room - first, r.h});
}
void Dock::place(Rect r) {
    area = r, placed.clear(), bars.clear(), split_of.clear();
    arrange(*root, r);
}

// ---- mudar ----
bool Dock::select(const std::string& panel) {
    Node* leaf = find(root.get(), panel);
    const int i = leaf ? int(std::find(leaf->tabs.begin(), leaf->tabs.end(), panel) - leaf->tabs.begin()) : 0;
    if (!leaf || leaf->active == i) return false;
    leaf->active = i, place(area);
    return true;
}
bool Dock::dock(const std::string& panel, const std::string& beside, Side side) {
    Node* from = find(root.get(), panel);
    Node* to = beside.empty() ? root.get() : find(root.get(), beside);
    if (!from || !to || panel == beside) return false;
    if (from == root.get() && from->tabs.size() == 1) return false;                   // o único painel da janela não tem para onde ir
    if (side == Side::Middle && (beside.empty() || from == to)) return false;         // a janela não tem meio, e ele já é aba dali
    cancel();
    const int i = int(std::find(from->tabs.begin(), from->tabs.end(), panel) - from->tabs.begin());
    from->tabs.erase(from->tabs.begin() + i);
    if (i < from->active || from->active >= int(from->tabs.size())) from->active = std::max(from->active - 1, 0);
    if (from->tabs.empty()) {                               // o lugar ficou vazio: o vizinho toma o espaço dos dois
        Node* parent = parent_of(root.get(), from);
        std::unique_ptr<Node>& held = slot(parent);         // antes de mexer: a procura passa pelo pai, que vai ficar sem um lado
        std::unique_ptr<Node> kept = std::move(parent->a.get() == from ? parent->b : parent->a);
        held = std::move(kept);
    }
    to = beside.empty() ? root.get() : find(root.get(), beside);  // a árvore mudou
    if (side == Side::Middle) to->tabs.push_back(panel), to->active = int(to->tabs.size()) - 1;
    else {
        const bool before = side == Side::Left || side == Side::Top;
        const float part = beside.empty() ? .25f : .5f;     // na borda da janela, um quarto dela; ao lado de outro, metade do lugar dele
        auto fresh = std::make_unique<Node>(), split = std::make_unique<Node>();
        fresh->tabs = {panel}, split->stacked = side == Side::Top || side == Side::Bottom, split->share = before ? part : 1 - part;
        std::unique_ptr<Node>& held = slot(to);
        std::unique_ptr<Node> old = std::move(held);
        split->a = std::move(before ? fresh : old), split->b = std::move(before ? old : fresh), held = std::move(split);
    }
    place(area);
    return true;
}

// ---- o ponteiro ----
bool Dock::tap(float x, float y) {
    for (const Pane& p : placed) for (int i = 0; i < int(p.tabs.size()); i++) if (p.tab(i).has(x, y)) return select(std::string(p.tabs[size_t(i)]));
    return false;
}
void Dock::cancel() {
    if (mode == Mode::Sizing) sizing->share = share_before, place(area);
    if (mode == Mode::Carrying) select(front_before);       // a aba veio para a frente só para ser levada: volta a que estava
    if (mode != Mode::Idle) mode = Mode::Ignored;           // o dedo ainda está na tela: até ele sair, não começa outro arrasto
    sizing = nullptr, carrying.clear(), front_before.clear(), target = {};
}
bool Dock::drag(bool held, float from_x, float from_y, float x, float y) {
    if (held && mode == Mode::Idle) {                       // começou agora: o que há onde o dedo encostou?
        mode = Mode::Ignored;
        for (size_t i = 0; i < bars.size() && mode == Mode::Ignored; i++) {
            const Rect r = bars[i].rect, wider = bars[i].stacked ? Rect{r.x, r.y - grip, r.w, r.h + 2 * grip} : Rect{r.x - grip, r.y, r.w + 2 * grip, r.h};
            if (wider.has(from_x, from_y)) mode = Mode::Sizing, sizing = split_of[i], share_before = sizing->share;
        }
        for (const Pane& p : placed) if (mode == Mode::Ignored && !p.tabs.empty() && p.bar.has(from_x, from_y)) {
            const size_t i = size_t((from_x - p.bar.x) / p.tab_width);
            mode = Mode::Carrying, carrying = p.tabs[i < p.tabs.size() ? i : size_t(p.active)];  // no resto da faixa, leva o que está à frente
            front_before = p.tabs[size_t(p.active)];
        }
        if (mode == Mode::Carrying) select(std::string(carrying));
    }
    if (held) {
        pointer_x = x, pointer_y = y;
        if (mode == Mode::Sizing) resize(x, y);
        if (mode == Mode::Carrying) target = aim_at(carrying, x, y);
        return false;
    }
    const std::string panel = carrying;
    const Drop to = target;
    const bool sized = mode == Mode::Sizing;
    if (sized) mode = Mode::Ignored;                        // a divisória fica onde foi solta
    const bool changed = sized || (mode == Mode::Carrying && to.valid && dock(panel, to.beside, to.side));
    cancel(), mode = Mode::Idle;
    return changed;
}
void Dock::resize(float x, float y) {
    Node& n = *sizing;
    const Size a = least(*n.a), b = least(*n.b);
    const float room = (n.stacked ? n.rect.h : n.rect.w) - gap, low = n.stacked ? a.h : a.w, high = room - (n.stacked ? b.h : b.w);
    if (room <= 0 || low > high) return;                    // não há folga: fica onde está
    n.share = std::clamp(std::clamp((n.stacked ? y - n.rect.y : x - n.rect.x) - gap / 2, low, high) / room, .001f, .999f);
    place(area);
}
Dock::Drop Dock::aim_at(const std::string& panel, float x, float y) const {
    Drop d;
    const Node* from = find(root.get(), panel);
    if (!from || !area.has(x, y)) return d;
    const bool alone = from->tabs.size() == 1;
    const auto nearest = [](const float to[4]) { return int(std::min_element(to, to + 4) - to); };  // na ordem de `Side`
    // Do lado que sobra, quanto cabe a cada um: `rect` fica com a parte do painel que chega.
    const auto share = [&](Rect whole, float part, float least_rest) {
        const bool tall = d.side == Side::Top || d.side == Side::Bottom, after = d.side == Side::Right || d.side == Side::Bottom;
        const float room = (tall ? whole.h : whole.w) - gap, mine = room * part;
        d.valid = room - least_rest >= (tall ? min_height + bar : min_width);
        d.rect = tall ? Rect{whole.x, after ? whole.y + whole.h - mine : whole.y, whole.w, mine} : Rect{after ? whole.x + whole.w - mine : whole.x, whole.y, mine, whole.h};
    };
    const float to_border[4] = {x - area.x, area.x + area.w - x, y - area.y, area.y + area.h - y};
    if (const int side = nearest(to_border); to_border[side] < edge) {  // a borda da janela
        if (alone && from == root.get()) return d;
        const Size rest = least(*root);
        d.side = Side(side), share(area, .25f, side < 2 ? rest.w : rest.h);
        return d;
    }
    for (const Pane& p : placed) {
        if (!p.all.has(x, y)) continue;
        const bool mine = std::find(p.tabs.begin(), p.tabs.end(), panel) != p.tabs.end();
        if (mine && alone) return d;                        // sozinho no próprio lugar: daqui não há para onde ir
        const float u = (x - p.all.x) / p.all.w, v = (y - p.all.y) / p.all.h, to_side[4] = {u, 1 - u, v, 1 - v};
        const int side = nearest(to_side);
        d.side = p.bar.has(x, y) || to_side[side] > .3f ? Side::Middle : Side(side);  // na faixa das abas ou no miolo, vira aba
        if (d.side == Side::Middle && mine) return d;       // já é aba dali
        d.beside = *std::find_if(p.tabs.begin(), p.tabs.end(), [&](const std::string& tab) { return tab != panel; });
        if (d.side == Side::Middle) d.valid = true, d.rect = p.all;
        else share(p.all, .5f, side < 2 ? min_width : min_height + bar);
        return d;
    }
    return d;                                               // em cima de uma divisória
}
}  // namespace atelie
