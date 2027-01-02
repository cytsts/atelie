// SPDX-License-Identifier: MIT
#include "atelie/screens.h"

#include <filesystem>

namespace atelie {
static constexpr float FirstRepeat = .4f, NextRepeat = .1f;  // segundos com a direção apertada até andar de novo
static constexpr float SlopMm = 2.5f;                       // o dedo que anda mais que isto está arrastando

static bool has(const Region& r, Vec2 p) { return p.x >= r.x && p.x < r.x + r.w && p.y >= r.y && p.y < r.y + r.h; }
static Region common(const Region& a, const Region& b) {
    const float x = std::max(a.x, b.x), y = std::max(a.y, b.y), w = std::min(a.x + a.w, b.x + b.w) - x, h = std::min(a.y + a.h, b.y + b.h) - y;
    return w > 0 && h > 0 ? Region{x, y, w, h} : Region{};
}
static bool on_track(const Region& track, Vec2 p, float u) { return p.x >= track.x - 24 * u && p.x <= track.x + track.w + 24 * u; }  // com folga para o dedo; no nome e no número, não
static Region shrink(const Region& r, float by) { return {r.x + by, r.y + by, std::max(r.w - 2 * by, 0.f), std::max(r.h - 2 * by, 0.f)}; }

// ---- as telas guardadas e as abertas ----
void Screens::put(const std::string& name, GameScreen s) { known.insert_or_assign(name, std::move(s)); }
std::vector<std::string> Screens::load(const std::string& folder) {
    static constexpr std::string_view Ending = ".tela.toml";
    std::vector<std::string> wrong;
    std::vector<std::filesystem::path> files;
    std::error_code error;
    for (const auto& f : std::filesystem::directory_iterator(folder, error)) if (f.path().filename().string().ends_with(Ending)) files.push_back(f.path());
    if (error || files.empty()) wrong.push_back("não achei nenhuma tela em " + folder);
    std::sort(files.begin(), files.end());
    for (const auto& f : files) {
        const std::string file = f.filename().string();
        Flaws flaws;
        if (auto s = GameScreen::load(f.string(), flaws)) put(file.substr(0, file.size() - Ending.size()), std::move(*s));
        for (const Flaw& flaw : flaws) wrong.push_back(file + ", " + flaw.say());
    }
    return wrong;
}
GameScreen* Screens::find(std::string_view name) { const auto i = known.find(name); return i == known.end() ? nullptr : &i->second; }
bool Screens::is_open(std::string_view name) const { return std::any_of(opened.begin(), opened.end(), [&](const Shown& s) { return s.name == name; }); }
std::string Screens::open(const std::string& name) {
    const GameScreen* s = find(name);
    if (!s) return "não há uma tela chamada " + name;
    std::erase_if(opened, [&](const Shown& o) { return o.name == name; });
    opened.push_back({.name = name, .spots = {}, .focus = s->first, .first = s->first}), release_all();
    return "";
}
bool Screens::close(std::string_view name) {
    const std::string which = name.empty() ? top() : std::string(name);
    const bool was = std::erase_if(opened, [&](const Shown& o) { return o.name == which; }) > 0;
    if (was) release_all();
    return was;
}
int Screens::keys() const {
    for (int i = int(opened.size()) - 1; i >= 0; i--) if (const auto s = known.find(opened[size_t(i)].name); s != known.end() && s->second.grabs) return i;
    return -1;
}

// ---- onde cada coisa cai ----
float Screens::unit() const { return std::max(1.f, theme.finger_mm * space.mm / theme.row); }
Region Screens::track(const Region& r) const { const float u = unit(); return {r.x + r.w * .42f, r.y + r.h / 2 - 5 * u, r.w * .4f, 10 * u}; }

const std::vector<std::string>& Screens::wrap(const std::string& text, float letter, float width) {
    if (wrapped.size() > 400) wrapped.clear();
    auto [i, fresh] = wrapped.try_emplace({text, letter, width, space.scale});
    std::vector<std::string>& lines = i->second;
    if (!fresh) return lines;
    const auto wide = [&](const std::string& s) { return space.measure ? space.measure(s, letter).x : float(s.size()) * letter / 2; };
    const float gap = wide(" ");
    for (size_t at = 0; at <= text.size();) {
        const size_t end = std::min(text.find('\n', at), text.size());
        std::string line;
        float used = 0;
        for (size_t from = at; from < end;) {
            const size_t stop = std::min(text.find(' ', from), end);
            std::string word = text.substr(from, stop - from);
            from = stop + 1;
            float w = wide(word);
            if (!line.empty() && used + gap + w > width) lines.push_back(line), line.clear(), used = 0;
            while (w > width) {                             // a palavra que não cabe sozinha quebra no meio, sem partir uma letra
                size_t cut = 0;
                for (size_t next = 1; next <= word.size(); next++) if (next == word.size() || (uint8_t(word[next]) & 0xC0) != 0x80) { if (cut && wide(word.substr(0, next)) > width) break; cut = next; }
                if (cut == word.size()) break;
                lines.push_back(word.substr(0, cut)), word.erase(0, cut), w = wide(word);
            }
            if (!line.empty()) line += ' ', used += gap;
            line += word, used += w;
        }
        lines.push_back(line), at = end + 1;
    }
    return lines;
}
static float letter_of(const Control& c, const ScreenTheme& t, float u) { const std::string size = c.text("tamanho", "corpo"); return (size == "titulo" ? t.title : size == "pequeno" ? t.small : t.body) * u; }
static std::vector<const Control*> inside(const GameScreen& s, const std::string& id) { std::vector<const Control*> o; for (const Control& c : s.controls()) if (c.parent == id && c.seen()) o.push_back(&c); return o; }
static const Control* front_tab(const GameScreen& s, const Control& tabs) {
    const auto list = inside(s, tabs.id);
    for (const Control* t : list) if (t->id == tabs.text("escolhida")) return t;
    return list.empty() ? nullptr : list[0];
}
// A largura de cada um, lado a lado: quem diz a sua fica com ela, e os outros dividem o resto. Vazio se não couber: aí vai um embaixo do outro.
static std::vector<float> columns(const std::vector<const Control*>& list, float width, float gap, float u, float narrow, float squeeze) {
    std::vector<float> o;
    float fixed = 0;
    int free = 0;
    for (const Control* c : list) { const bool own = c->kind == Control::Picture || c->kind == Control::Figure || c->find("largura"); o.push_back(own ? float(c->number("largura", 240)) * u * (c->kind == Control::Grid ? squeeze : 1) : 0), fixed += o.back(), free += !own; }
    const float room = width - gap * float(list.size() - 1) - fixed;
    if (room < (free ? float(free) * narrow * u : -.01f)) return {};
    for (float& w : o) if (w == 0) w = room / float(free);
    return o;
}

// A casa de uma grade: todas iguais, com um número inteiro de pontos da tela, para não sobrar um risco entre duas.
Screens::Cells Screens::cells(const Control& c, float width) const {
    const float u = unit() * squeeze, count = float(c.number("colunas", 3)), wide = std::min(float(c.number("largura", 720)) * u, width), dot = 1 / space.scale;
    const auto whole = [&](float v) { return std::max(1.f, std::floor(v / dot + .01f)) * dot; };
    const float gap = c.number("vao") > 0 ? whole(std::min(float(c.number("vao")) * u, wide / count / 2)) : 0, w = whole((wide - gap * (count - 1)) / count);
    return {w, whole(w / float(c.number("proporcao", 1))), gap};
}
Vec2 Screens::card(const Control& c, float width) const {
    const float u = unit() * squeeze, w = float(c.number("largura", 240)) * u, less = std::min(1.f, width / w);
    return {w * less, float(c.number("altura", 240)) * u * less};
}

float Screens::row_of(const Control& c, float width, std::vector<std::string>* lines) {
    const float u = unit(), row = theme.row * u, letter = theme.body * u;
    if (!c.yes("quebra")) return row;
    size_t most = 1;
    for (const std::string& item : c.items()) {
        const auto& parts = wrap(say(item), letter, std::max(width - 48 * u, 1.f));  // a margem com que ela se desenha
        most = std::max(most, parts.size());
        if (!lines) continue;
        std::string& all = lines->emplace_back();
        for (size_t i = 0; i < parts.size(); i++) all += (i ? "\n" : "") + parts[i];
    }
    return row + float(most - 1) * (space.measure ? space.measure("A", letter).y : letter * 1.4f);
}

bool Screens::aside(const Control& box) const { return box.yes("linha") || (low && box.yes("linha_baixa")); }

float Screens::tall(const GameScreen& s, const Control& c, float width) {
    const float u = unit(), row = theme.row * u, gap = theme.gap * u;
    const auto stacked = [&](const std::vector<const Control*>& list, float w) { float h = 0; for (const Control* k : list) h += tall(s, *k, w) + gap; return list.empty() ? 0 : h - gap; };
    switch (c.kind) {
        case Control::Text: { const float letter = letter_of(c, theme, u); return float(wrap(say(c.text("texto")), letter, width).size()) * (space.measure ? space.measure("A", letter).y : letter * 1.4f); }
        case Control::Button: case Control::Slider: case Control::Switch: return row;
        case Control::List: {                               // linhas mais altas: cabem menos delas, e a lista não cresce mais do que diz `linhas`
            const float each = row_of(c, width);
            return each * float(std::min(std::max(c.items().size(), size_t(1)), std::max(size_t(float(c.number("linhas", 6)) * row / each + .01f), size_t(1))));
        }
        case Control::Picture: case Control::Figure: return float(c.number("altura", 240)) * u * std::min(1.f, width / (float(c.number("largura", 240)) * u));
        case Control::Tabs: { float h = 0; for (const Control* t : inside(s, c.id)) h = std::max(h, tall(s, *t, width)); return row + gap + h; }  // a mais alta: trocar de aba não mexe na caixa
        case Control::Tab: return stacked(inside(s, c.id), width);
        case Control::Grid: { const Cells k = cells(c, width); const float lines = float(c.number("linhas", 3)); return k.h * lines + k.gap * (lines - 1); }
        case Control::Row: { float h = 0; for (const Control* k : inside(s, c.id)) h = std::max(h, card(*k, width).y); return h; }
        case Control::Box: {
            const float pad = c.yes("moldura", true) ? theme.pad * u : 0, room = width - 2 * pad;
            const auto list = inside(s, c.id);
            if (aside(c) && !list.empty()) if (const auto w = columns(list, room, gap, u, theme.narrow, squeeze); !w.empty()) {
                float h = 0;
                for (size_t i = 0; i < list.size(); i++) h = std::max(h, tall(s, *list[i], w[i]));
                return h + 2 * pad;
            }
            return stacked(list, room) + 2 * pad;
        }
    }
    return 0;
}

void Screens::hold(const GameScreen& s, Shown& o, const Control& c, Region all, int box, Region clip) {
    const int self = int(o.spots.size()) - 1;
    const auto list = inside(s, c.id);
    const auto put = [&](const Control& k, const Region& r, int line, int column) {
        Spot p{.id = k.id, .kind = k.kind, .all = r, .seen = common(r, clip), .box = box};
        p.holder = self, p.line = line, p.column = column, o.spots.push_back(std::move(p));
    };
    if (c.kind == Control::Grid) {
        const Cells k = cells(c, all.w);
        const int columns = int(c.number("colunas", 3)), lines = int(c.number("linhas", 3));
        const float w = (k.w + k.gap) * float(columns) - k.gap, dot = 1 / space.scale;
        const Vec2 from{std::floor((all.x + (all.w - w) / 2) / dot + .5f) * dot, std::floor(all.y / dot + .5f) * dot};
        o.spots.back().all = {from.x, from.y, w, all.h}, o.spots.back().seen = common(o.spots.back().all, clip);
        int next = 0;
        for (const Control* i : list) {
            const int at = int(i->number("casa")) > 0 ? int(i->number("casa")) - 1 : next++;
            if (at >= columns * lines) continue;
            Region r{from.x + (k.w + k.gap) * float(at % columns), from.y + (k.h + k.gap) * float(at / columns), k.w, k.h};
            if (i->find("largura") || i->find("altura")) {  // só a proporção conta: a maior que cabe na casa, no meio dela
                const float a = float(i->number("largura", 240) / i->number("altura", 240)), wide = std::min(r.w, r.h * a), high = wide / a;
                r = {r.x + (r.w - wide) / 2, r.y + (r.h - high) / 2, wide, high};
            }
            put(*i, r, at / columns, at % columns);
        }
        return;
    }
    // A fileira: no meio, com o espaço de costume; se não cabem, cada carta cobre um pedaço da anterior.
    float sum = 0, widest = 0;
    for (const Control* i : list) { const float w = card(*i, all.w).x; sum += w, widest = std::max(widest, w); }
    const float between = float(std::max<size_t>(list.size(), 2) - 1), gap = std::min(theme.gap * unit(), (all.w - sum) / between), step = gap < 0 ? (all.w - widest) / between : 0;
    float x = all.x + std::max(0.f, (all.w - sum - gap * between) / 2);
    for (size_t i = 0; i < list.size(); i++) {
        const Vec2 size = card(*list[i], all.w);
        put(*list[i], {x, all.y + (all.h - size.y) / 2, size.x, size.y}, 0, int(i)), x += gap < 0 ? step : size.x + gap;
    }
}

void Screens::place(const GameScreen& s, Shown& o, const Control& c, Region all, int box, Region clip) {
    const float u = unit(), row = theme.row * u, gap = theme.gap * u;
    const size_t self = o.spots.size();
    o.spots.push_back({.id = c.id, .kind = c.kind, .all = all, .seen = common(all, clip), .box = box});
    const auto stack = [&](const std::string& id, Region r, int in, Region shown) {
        for (const Control* k : inside(s, id)) { const float h = tall(s, *k, r.w); place(s, o, *k, {r.x, r.y, r.w, h}, in, shown), r.y += h + gap; }
    };
    Spot& me = o.spots[self];
    switch (c.kind) {
        case Control::Text: me.letter = letter_of(c, theme, u), me.lines = wrap(say(c.text("texto")), me.letter, all.w); break;
        case Control::Picture: case Control::Figure: {                          // no meio do espaço, sem mudar de proporção
            const float w = std::min(float(c.number("largura", 240)) * u, all.w);
            me.all = {all.x + (all.w - w) / 2, all.y, w, all.h}, me.seen = common(me.all, clip);
            break;
        }
        case Control::Grid: case Control::Row: hold(s, o, c, all, box, clip); break;
        case Control::List: {
            const float each = row_of(c, all.w, &me.lines);
            me.row = each, me.letter = theme.body * u, me.content = each * float(c.items().size()), me.view = all;
            float& rolled = o.rolled[c.id];
            rolled = std::clamp(rolled, 0.f, std::max(0.f, me.content - me.view.h));
            int &at = o.rows[c.id], &was = o.chosen[c.id];
            if (const int chosen = int(c.number("escolhido")); chosen != was) {
                was = chosen;
                if (chosen > 0) at = chosen - 1, rolled = std::clamp(rolled, std::max(0.f, float(chosen) * each - me.view.h), float(at) * each);
            }
            at = std::clamp(at, 0, std::max(0, int(c.items().size()) - 1));
            break;
        }
        case Control::Tabs: {
            const auto list = inside(s, c.id);
            for (size_t i = 0; i < list.size(); i++) me.tabs.push_back({list[i]->id, {all.x + all.w * float(i) / float(list.size()), all.y, all.w / float(list.size()), row}});
            me.all.h = std::min(row, all.h), me.seen = common(me.all, clip);  // o que se toca é a faixa; o resto é de quem está na aba
            if (const Control* front = front_tab(s, c)) me.front = front->id, stack(front->id, {all.x, all.y + row + gap, all.w, all.h}, box, clip);
            break;
        }
        case Control::Box: {
            const Region view = shrink(all, c.yes("moldura", true) ? theme.pad * u : 0);
            me.view = view;
            Region in = view, shown = common(view, clip);
            int roller = box;
            if (c.parent.empty()) {                         // só a caixa de fora rola
                me.content = tall(s, c, all.w) - (all.h - view.h), roller = int(self);
                float& rolled = o.rolled[c.id];
                rolled = std::clamp(rolled, 0.f, std::max(0.f, me.content - view.h)), in.y -= rolled;
            }
            const auto list = inside(s, c.id);
            const auto w = aside(c) && !list.empty() ? columns(list, in.w, gap, u, theme.narrow, squeeze) : std::vector<float>{};
            if (w.empty()) { stack(c.id, in, roller, shown); break; }
            float high = 0, used = gap * float(w.size() - 1);
            for (size_t i = 0; i < list.size(); i++) high = std::max(high, tall(s, *list[i], w[i])), used += w[i];
            for (size_t i = 0; i < list.size(); i++) { const float h = tall(s, *list[i], w[i]); place(s, o, *list[i], {in.x + std::max(0.f, (in.w - used) / 2), in.y + (high - h) / 2, w[i], h}, roller, shown), in.x += w[i] + gap; }
            break;
        }
        default: break;
    }
}

// Na mesma casa da grade, quem recebe o foco e o dedo é o que está por cima.
static const Screens::Spot* top_of(const GameScreen& s, const Screens::Shown& o, const Screens::Spot& p) {
    const Screens::Spot* top = &p;
    if (p.holder >= 0) for (const auto& k : o.spots) if (k.holder == p.holder && k.line == p.line && k.column == p.column && s.find(k.id)->on()) top = &k;
    return top;
}

// As caixas de fora: três faixas, a de cima, a do meio e a de baixo, com até três caixas lado a lado em cada uma. Nenhuma passa por cima de outra,
// e nenhuma sai da área segura: a que não cabe rola.
void Screens::lay(Shown& o) {
    o.spots.clear(), squeeze = 1, low = false;
    const GameScreen* s = find(o.name);
    if (!s) return;
    const float u = unit(), gap = theme.gap * u, margin = std::min(theme.margin * u, std::min(space.safe.w, space.safe.h) * .05f);
    const Region room = shrink(space.safe, margin);
    struct Outer { const Control* c = nullptr; float w = 0, h = 0, fit = 1; } grid[3][3];
    float band[3] = {};
    for (const Control* c : inside(*s, "")) {
        const std::string anchor = c->text("ancora", "centro");
        const int line = anchor.starts_with("cima") ? 0 : anchor.starts_with("baixo") ? 2 : 1, column = anchor.ends_with("esquerda") ? 0 : anchor.ends_with("direita") ? 2 : 1;
        grid[line][column] = {c, std::min(float(c->number("largura", 720)) * u, room.w), 0};
    }
    const auto measure = [&] { for (int line = 0; line < 3; line++) {
        auto& g = grid[line];
        const float sides = std::max(g[0].w, g[2].w), half = room.w / 2;
        float fit = 1;
        if (g[1].c && sides > 0) fit = std::min(1.f, (half - gap) / (g[1].w / 2 + sides));
        else if (g[0].c && g[2].c) fit = std::min(1.f, (room.w - gap) / (g[0].w + g[2].w));
        band[line] = 0;
        for (Outer& b : g) if (b.c) b.h = tall(*s, *b.c, b.w * fit), band[line] = std::max(band[line], b.h);
        for (Outer& b : g) b.fit = fit;
    } };
    measure();
    // Ainda falta altura, e há tabuleiro ou cartas: eles encolhem, até um quarto, para tudo aparecer sem rolar. Se nem assim, ficam pela metade, e a caixa rola.
    const auto fits = [&] { float h = 0; for (const float b : band) if (b > 0) h += b + gap; return h - gap <= room.h; };
    if (!fits() && std::any_of(s->controls().begin(), s->controls().end(), [](const Control& c) { return c.yes("linha_baixa"); })) {  // a tela baixa usa a largura
        low = true;
        for (auto& g : grid) for (Outer& b : g) if (b.c && b.c->number("largura_baixa", 0) > 0) b.w = std::min(float(b.c->number("largura_baixa", 0)) * u, room.w);
        measure();
    }
    if (!fits() && std::any_of(s->controls().begin(), s->controls().end(), [](const Control& c) { return (c.kind == Control::Grid || c.kind == Control::Row) && c.seen(); })) {
        float least = .25f, most = 1;
        if (squeeze = least, measure(); fits()) { for (int i = 0; i < 10; i++) squeeze = (least + most) / 2, measure(), (fits() ? least : most) = squeeze; } else least = .5f;
        squeeze = least, measure();
    }
    for (auto& g : grid) for (Outer& b : g) b.w *= b.fit;
    const auto free_for = [&](int line) { float h = room.h; for (int k = 0; k < 3; k++) if (k != line && band[k] > 0) h -= band[k] + gap; return h; };
    if (band[1] > 0 && free_for(1) < band[1]) for (int line : {0, 2}) band[line] = std::min(band[line], room.h * .3f);  // falta altura: as pontas cedem primeiro, e o meio fica com o resto
    else if (free_for(0) < band[0]) { const float half = (room.h - gap) / 2; if (band[2] <= half) band[0] = free_for(0); else if (band[0] <= half) band[2] = free_for(2); else band[0] = band[2] = half; }
    if (band[1] > 0) band[1] = std::min(band[1], free_for(1)); else for (int line : {0, 2}) band[line] = std::min(band[line], room.h);
    const float top = room.y + (band[0] > 0 ? band[0] + gap : 0), bottom = room.y + room.h - (band[2] > 0 ? band[2] + gap : 0);
    for (int line = 0; line < 3; line++) for (int column = 0; column < 3; column++) {
        const Outer& b = grid[line][column];
        if (!b.c) continue;
        const float h = std::min(b.h, band[line]), x = column == 0 ? room.x : column == 2 ? room.x + room.w - b.w : room.x + (room.w - b.w) / 2;
        const float y = line == 0 ? room.y : line == 2 ? room.y + room.h - h : std::clamp(room.y + (room.h - h) / 2, top, std::max(top, bottom - h));
        place(*s, o, *b.c, {x, y, b.w, h}, -1, space.safe);
    }
    if (o.first != s->first) if (o.first = s->first; !o.first.empty()) o.focus = o.first;
    const Control* now = s->find(o.focus);
    if (!now || !now->on() || !o.find(o.focus)) {           // quem tinha o foco sumiu, ou não pode mais ser usado
        o.focus.clear();
        float least = 1e30f;
        bool beside = false;                                // o mais perto na mesma caixa; sem nenhum ali, o primeiro da tela
        for (const Spot& p : o.spots) if (const Control* c = s->find(p.id); c && c->on()) {
            const bool same = !o.focus_in.empty() && c->parent == o.focus_in;
            const float far = std::hypot(p.all.x + p.all.w / 2 - o.focus_at.x - o.focus_at.w / 2, p.all.y + p.all.h / 2 - o.focus_at.y - o.focus_at.h / 2);
            if (same ? far < least : !beside && o.focus.empty()) o.focus = p.id, beside = same, least = same ? far : 1e30f;
        }
    }
    const Spot* p = o.find(o.focus);
    if (!p) return;
    p = top_of(*s, o, *p), o.focus = p->id;
    o.focus_in = s->find(o.focus)->parent, o.focus_at = p->all;
    if (!show_focus || press.on || (o.revealed == o.focus && o.window == space.safe)) return;  // com o dedo, nada rola sozinho
    o.revealed = o.focus, o.window = space.safe;
    const auto was = o.rolled;
    reveal(o, o.focus);
    if (o.rolled != was) lay(o);
}
void Screens::arrange() { for (Shown& o : opened) lay(o); }

// Na fileira, a carta que não atende também fica com o dedo: ela tapa o que está embaixo.
static bool covers(const Screens::Shown& o, const Screens::Spot& p) { return p.holder >= 0 && o.spots[size_t(p.holder)].kind == Control::Row; }
std::vector<Region> Screens::touch_areas() const {
    std::vector<Region> o;
    for (const Shown& s : opened) if (const auto screen = known.find(s.name); screen != known.end()) for (const Spot& p : s.spots) if (const Control* c = screen->second.find(p.id); c && (c->on() || covers(s, p)) && p.seen.w > 0) o.push_back(p.seen);
    return o;
}

// ---- rolar ----
void Screens::roll(Shown& o, const Spot& s, float by) { float& at = o.rolled[s.id]; at = std::clamp(at + by, 0.f, std::max(0.f, s.content - s.view.h)); }
// Traz para dentro da caixa, e da lista, o que acabou de ganhar o foco.
void Screens::reveal(Shown& o, const std::string& id) {
    const Spot* s = o.find(id);
    if (!s) return;
    const auto into = [&](const Spot& outer, float from, float to) { if (from < outer.view.y || to - from > outer.view.h) roll(o, outer, from - outer.view.y); else if (to > outer.view.y + outer.view.h) roll(o, outer, to - outer.view.y - outer.view.h); };
    float from = s->all.y, to = from + s->all.h;
    if (s->kind == Control::List && s->row > 0) {
        const float at = s->row * float(o.rows[id]);
        into(*s, s->view.y + at - o.rolled[id], s->view.y + at - o.rolled[id] + s->row);
        if (s->box >= 0 && s->all.h > o.spots[size_t(s->box)].view.h) from = s->view.y + at - o.rolled[id], to = from + s->row;  // a lista maior que a caixa: basta a linha
    }
    if (s->box >= 0 && o.spots[size_t(s->box)].rolls()) into(o.spots[size_t(s->box)], from, to);
}

bool Screens::in_sight(const Shown& o) const {
    const Spot* s = o.find(o.focus);
    if (!s) return false;
    Region r = s->all;
    if (s->kind == Control::List) r.y += s->row * float(o.rows.find(s->id)->second) - o.rolled.find(s->id)->second, r.h = s->row;
    const float room = s->box >= 0 ? o.spots[size_t(s->box)].view.h : r.h;
    return common(r, s->seen).h >= std::min({r.h, theme.row * unit(), room}) / 2;
}

// ---- acionar ----
void Screens::slide(Shown& o, const Spot& spot, double value, std::vector<ScreenEvent>& out) {
    GameScreen& s = *find(o.name);
    const Control& c = *s.find(spot.id);
    const double from = c.number("de", 0), to = c.number("ate", 100), pace = c.number("passo", 1);
    double next = value >= to ? to : std::clamp(from + std::round((value - from) / pace) * pace, from, to);  // o fim sempre se alcança, mesmo que o passo não caia nele
    next = std::round(next * 1e9) / 1e9;                    // 0.3, e não 0.30000000000000004
    if (next == c.number("valor", from) || !s.change(spot.id, "valor", next).empty()) return;
    out.push_back({o.name, spot.id, next});
}
void Screens::turn_tab(Shown& o, const std::string& id, int by, std::vector<ScreenEvent>& out) {
    GameScreen& s = *find(o.name);
    const Control& c = *s.find(id);
    const auto list = inside(s, id);
    const auto now = std::find(list.begin(), list.end(), front_tab(s, c));
    const int next = int(now - list.begin()) + by;
    if (list.empty() || by == 0 || next < 0 || next >= int(list.size())) return;
    const std::string tab = list[size_t(next)]->id;
    s.change(id, "escolhida", tab), o.focus = id, out.push_back({o.name, id, tab});
}
void Screens::act(Shown& o, const std::string& id, std::optional<Vec2> at, std::vector<ScreenEvent>& out) {
    GameScreen& s = *find(o.name);
    const Control* c = s.find(id);
    const Spot* spot = o.find(id);
    if (!c || !c->on()) return;
    if (c->kind == Control::Button || c->kind == Control::Figure) { out.push_back({o.name, id, true}); return; }
    if (c->kind == Control::Switch) { const bool on = !c->yes("ligado"); s.change(id, "ligado", on), out.push_back({o.name, id, on}); return; }
    if (!spot) return;
    if (c->kind == Control::List) {
        int& row = o.rows[id];
        if (at) row = int((at->y - spot->view.y + o.rolled[id]) / spot->row);
        if (row >= 0 && row < int(c->items().size())) s.change(id, "escolhido", row + 1), out.push_back({o.name, id, row + 1});
    } else if (c->kind == Control::Tabs && at) {
        const Control* front = front_tab(s, *c);
        int was = 0, to = -1;
        for (size_t i = 0; i < spot->tabs.size(); i++) { if (front && spot->tabs[i].first == front->id) was = int(i); if (has(spot->tabs[i].second, *at)) to = int(i); }
        if (to >= 0) turn_tab(o, id, to - was, out);
    } else if (c->kind == Control::Slider && at && on_track(track(spot->all), press.from, unit())) {
        const Region t = track(spot->all);
        const double from = c->number("de", 0), to = c->number("ate", 100);
        slide(o, *spot, from + (to - from) * double(std::clamp((at->x - t.x) / t.w, 0.f, 1.f)), out);
    }
}

// Uma batida de direção: primeiro é de quem tem o foco, como a lista e o controle deslizante; se ele não a quer, o foco anda; se não há para onde, a caixa rola.
void Screens::step(Shown& o, int x, int y, std::vector<ScreenEvent>& out) {
    const GameScreen& s = *find(o.name);
    const Spot* me = o.find(o.focus);
    const Control* c = me ? s.find(o.focus) : nullptr;
    const float row = theme.row * unit();
    const auto roll_box = [&] {
        const Spot* box = me && me->box >= 0 ? &o.spots[size_t(me->box)] : nullptr;
        if (!box || !box->rolls()) { box = nullptr; for (const Spot& p : o.spots) if (p.kind == Control::Box && p.box < 0 && p.rolls()) { box = &p; break; } }
        if (box) roll(o, *box, float(y) * row);
    };
    if (c) {
        if (x && c->kind == Control::Slider) { slide(o, *me, c->number("valor", c->number("de", 0)) + x * c->number("passo", 1), out); return; }
        if (x && c->kind == Control::Tabs) { turn_tab(o, c->id, x, out); return; }
        if (y && me->box >= 0) {                            // rolou e perdeu o foco de vista: a tecla continua rolando até chegar nele
            const Region& view = o.spots[size_t(me->box)].view;
            if (me->seen.h < std::min(me->all.h, row) - .5f && (y > 0 ? me->all.y > view.y : me->all.y < view.y)) { roll_box(); return; }
        }
        if (y && c->kind == Control::List) if (const int next = o.rows[c->id] + y; next >= 0 && next < int(c->items().size())) { o.rows[c->id] = next, reveal(o, c->id); return; }
    }
    if (me && me->holder >= 0) {                            // na grade e na fileira: para o lado, a próxima da mesma linha; para cima e para baixo, a linha seguinte que tem alguma, na coluna mais perto
        const Spot* next = nullptr;
        std::pair<int, int> near{1 << 30, 0};
        for (const Spot& p : o.spots) {
            const int across = std::abs(x ? p.line - me->line : p.column - me->column), ahead = x ? (p.column - me->column) * x : (p.line - me->line) * y;
            if (p.holder == me->holder && ahead > 0 && !(x && across) && std::pair{ahead, across} < near && s.find(p.id)->on()) near = {ahead, across}, next = &p;
        }
        if (next) { const std::string id = top_of(s, o, *next)->id; o.focus = id, reveal(o, id); return; }
    }
    const Spot* best = nullptr;
    float least = 1e30f;
    for (const Spot& p : o.spots) {
        const Control* k = s.find(p.id);
        if (&p == me || !k->on() || (me && me->holder >= 0 && p.holder == me->holder)) continue;
        if (!me) { best = &p; break; }
        const Region &a = me->all, &b = p.all;
        const float ahead = x > 0 ? b.x - (a.x + a.w) : x < 0 ? a.x - (b.x + b.w) : y > 0 ? b.y - (a.y + a.h) : a.y - (b.y + b.h);
        const float aside = x ? std::max({0.f, b.y - (a.y + a.h), a.y - (b.y + b.h)}) : std::max({0.f, b.x - (a.x + a.w), a.x - (b.x + b.w)});
        const float off = x ? std::fabs(b.y + b.h / 2 - a.y - a.h / 2) : std::fabs(b.x + b.w / 2 - a.x - a.w / 2);
        if (ahead < -1 || (x && aside > 0)) continue;       // para o lado, só o que está na mesma altura
        if (const float far = ahead + aside * 2 + off * .1f; far < least) least = far, best = &p;
    }
    if (best) { const std::string id = top_of(s, o, *best)->id; o.focus = id, reveal(o, id); } else if (y) roll_box();
}

// ---- o dedo e o mouse ----
// Quem decide é o último que aparece sob o ponto. Na fileira, a carta que não atende tapa a de baixo, e nada é acionado; na grade, o que não atende
// deixa passar para a casa. A tela de cima vem primeiro, e a que não prende deixa passar onde não tem nada.
Screens::Hit Screens::hit(Vec2 at) {
    for (size_t i = opened.size(); i-- > 0;) {
        Hit h{&opened[i]};
        bool covered = false;
        const GameScreen& s = *find(opened[i].name);
        for (const Spot& p : opened[i].spots) {
            if (!has(p.seen, at)) continue;
            if (p.rolls()) h.roller = &p;                   // a lista vem depois da caixa: fica a de dentro
            if (s.find(p.id)->on()) h.spot = &p;
            else if (covers(opened[i], p)) h.spot = nullptr, covered = true;
        }
        if (h.spot || h.roller || covered || s.grabs) return h;  // a carta que tapa também para aqui: o toque não cai na tela de baixo
    }
    return {};
}
void Screens::touch(const ScreenInput& in, std::vector<ScreenEvent>& out) {
    if (!in.finger) ignore_finger = false;
    if (ignore_finger) return;                              // o dedo que já estava quando a tela abriu não é dela
    const auto screen = [&](const std::string& name) -> Shown* { for (Shown& s : opened) if (s.name == name) return &s; return nullptr; };
    if (in.finger && !press.on) {
        show_focus = false;
        const Hit h = hit(*in.finger);
        if (!h.screen) return;
        press.on = press.inside = true, press.screen = h.screen->name, press.from = press.at = *in.finger;
        if (h.roller) press.roller = h.roller->id;
        if (!h.spot) return;
        press.id = h.screen->focus = h.spot->id;
        if (h.spot->kind == Control::List) h.screen->rows[press.id] = std::max(0, int((in.finger->y - h.spot->view.y + h.screen->rolled[press.id]) / h.spot->row));
        return;
    }
    if (!press.on) return;
    Shown* o = screen(press.screen);
    const Spot* spot = o ? o->find(press.id) : nullptr;
    const Spot* roller = o ? o->find(press.roller) : nullptr;
    const Hit now = hit(in.finger.value_or(press.at));      // ao soltar, de novo: a tela pode ter mudado
    press.inside = spot && now.spot == spot;
    if (in.finger) {
        const Vec2 far{in.finger->x - press.from.x, in.finger->y - press.from.y};
        if (!press.rolling && !press.sliding && std::hypot(far.x, far.y) > SlopMm * space.mm) {
            if (spot && spot->kind == Control::Slider && on_track(track(spot->all), press.from, unit()) && (std::fabs(far.x) >= std::fabs(far.y) || !roller)) press.sliding = true;
            else if (roller && std::fabs(far.y) > std::fabs(far.x)) press.rolling = true;
        }
        if (press.rolling && roller) roll(*o, *roller, press.at.y - in.finger->y);
        if (press.sliding && spot) act(*o, press.id, *in.finger, out);
        press.at = *in.finger;
        return;
    }
    if (spot && !press.rolling && !press.sliding && press.inside) act(*o, press.id, press.at, out);
    press = {};
}

std::vector<ScreenEvent> Screens::update(const ScreenInput& in) {
    std::vector<ScreenEvent> out;
    std::erase_if(opened, [&](const Shown& o) { return !find(o.name); });
    arrange();
    if (in.lost) { release_all(), mouse_was.reset(); return out; }
    touch(in, out);
    const int k = keys();
    if (k < 0 || press.on) { held = in, mouse_was = in.mouse; return out; }
    Shown& o = opened[size_t(k)];
    const GameScreen& s = *find(o.name);
    if (in.mouse && mouse_was && (in.mouse->x != mouse_was->x || in.mouse->y != mouse_was->y)) if (const Hit h = hit(*in.mouse); h.screen == &o && h.spot) {
        const Spot& p = *h.spot;
        o.focus = o.revealed = p.id, show_focus = true;     // já está debaixo do cursor: não rola
        if (p.kind == Control::List && p.row > 0) o.rows[p.id] = std::clamp(int((in.mouse->y - p.view.y + o.rolled[p.id]) / p.row), 0, std::max(0, int(s.find(p.id)->items().size()) - 1));
    }
    mouse_was = in.mouse;
    if (in.wheel != 0) {
        const Spot* under = nullptr;
        if (in.mouse) { if (const Hit h = hit(*in.mouse); h.screen == &o) under = h.roller; }
        else for (const Spot& p : o.spots) if (p.rolls()) under = &p;
        if (under) roll(o, *under, in.wheel * theme.row * unit());
    }
    const auto now = [&](bool ScreenInput::*key) { return in.*key && !(held.*key); };
    const bool turned = (in.x != 0 || in.y != 0) && (in.x != held.x || in.y != held.y);
    const bool stale = held.x == 2;                         // a tela acabou de abrir: o que já estava apertado precisa soltar antes
    bool go = turned && !stale;
    if (go) repeat = FirstRepeat;
    else if ((in.x != 0 || in.y != 0) && !stale && (repeat -= in.seconds) <= 0) go = true, repeat = NextRepeat;
    if (go) show_focus = true, step(o, in.y ? 0 : in.x, in.y, out);
    if (now(&ScreenInput::confirm)) {                       // o que não se vê não se aciona: a primeira batida só o traz à vista
        const auto was = o.rolled;
        show_focus = true;
        if (!in_sight(o)) reveal(o, o.focus);
        if (o.rolled == was) act(o, o.focus, std::nullopt, out);
    }
    for (const auto& [key, by] : {std::pair{&ScreenInput::previous, -1}, std::pair{&ScreenInput::next, 1}}) if (now(key)) for (const Spot& p : o.spots) if (p.kind == Control::Tabs && s.find(p.id)->on()) { const std::string id = p.id; turn_tab(o, id, by, out); break; }
    const bool leave = now(&ScreenInput::back);
    const bool still = stale && (in.x != 0 || in.y != 0);
    held = in;
    if (still) held.x = held.y = 2;
    if (leave && !s.back.empty()) act(o, s.back, std::nullopt, out);
    else if (leave && opened.size() > 1) close(o.name);
    arrange();
    return out;
}
}  // namespace atelie
