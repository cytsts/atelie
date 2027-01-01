// SPDX-License-Identifier: MIT
#include "atelie/screen_view.h"

#include <algorithm>

namespace atelie {
ScreenSpace screen_space(Brush& brush, Region safe, float mm) {
    const float s = brush.scale;
    return {brush.width, brush.height, {safe.x / s, safe.y / s, safe.w / s, safe.h / s}, s, mm / s, [&brush](const std::string& t, float h) { const auto m = brush.measure(t, h); return Vec2{m.x, m.y}; }};
}

// O que uma coisa da tela precisa para se desenhar.
struct Painter {
    Brush& brush;
    const Screens& all;
    const Screens::Shown& o;
    const GameScreen& screen;
    const ScreenTheme& t = all.theme;
    const float u = all.unit();

    // Uma linha de texto no meio da altura de `r`, encurtada se não couber.
    void line(const std::string& text, Color c, const Region& r, Align side = Align::Left, float letter = 0) {
        if (!letter) letter = t.body * u;
        const std::string fits = brush.shorten(text, letter, r.w);
        brush.text(fits, c, side == Align::Left ? r.x : side == Align::Right ? r.x + r.w : r.x + r.w / 2, r.y + (r.h - brush.measure(fits, letter).y) / 2, letter, Face::Body, side);
    }
    void ring(const Region& r) {
        const float w = 4 * u;
        for (float k = 0; k < w; k += 1 / brush.scale) brush.box(t.accent, r.x - k, r.y - k, r.w + 2 * k, r.h + 2 * k, t.radius * u + k, false);
    }
    void fill(Color c, const Region& r) { brush.box(c, r.x, r.y, r.w, r.h, t.radius * u, true); }
    Region within(const Region& r, float side) const { return {r.x + side * u, r.y, std::max(r.w - 2 * side * u, 1.f), r.h}; }
    void thumb(const Screens::Spot& s) {                    // quanto falta para rolar
        if (!s.rolls()) return;
        const float w = 6 * u, x = s.view.x + s.view.w + (s.kind == Control::Box ? t.pad * u / 2 : -w * 2), high = std::max(s.view.h * s.view.h / s.content, 24 * u), rolled = o.rolled.find(s.id)->second;
        brush.box(with(t.quiet, .25f), x - w / 2, s.view.y, w, s.view.h, w / 2, true);
        brush.box(with(t.quiet, .8f), x - w / 2, s.view.y + (s.view.h - high) * rolled / (s.content - s.view.h), w, high, w / 2, true);
    }

    void paint(const Screens::Spot& s, const Control& c) {
        const bool on = c.on(), pressed = all.is_pressed(o, s.id), focus = all.focused() == &o && o.focus == s.id;
        const Color ink = on || !c.acts() ? t.text : with(t.quiet, .55f);
        switch (s.kind) {
            case Control::Box: break;                       // o fundo vem antes de tudo, e não leva corte
            case Control::Text: {
                const std::string side = c.text("lado", "esquerda");
                const Align align = side == "centro" ? Align::Center : side == "direita" ? Align::Right : Align::Left;
                const bool framed = s.box >= 0 && screen.find(o.spots[size_t(s.box)].id)->yes("moldura", true);
                const float high = s.all.h / float(std::max(s.lines.size(), size_t(1)));
                for (size_t i = 0; i < s.lines.size(); i++) brush.text(s.lines[i], c.text("tamanho") == "pequeno" && framed ? t.quiet : t.text, s.all.x + (align == Align::Center ? s.all.w / 2 : align == Align::Right ? s.all.w : 0), s.all.y + high * float(i), s.letter, c.text("tamanho") == "titulo" ? Face::Title : Face::Body, align, !framed);
                break;
            }
            case Control::Picture: if (const int which = int(c.number("figura")); brush.has_picture(which)) brush.picture(which, s.all.x, s.all.y, s.all.w, s.all.h, false); break;
            case Control::Button: {
                fill(on ? pressed ? t.pressed : t.control : with(t.control, .5f), s.all);
                Region r = within(s.all, 20);
                if (c.find("figura") && brush.has_picture(int(c.number("figura")))) { const float side = s.all.h * .7f; brush.picture(int(c.number("figura")), r.x, r.y + (r.h - side) / 2, side, side, false), r.x += side + 12 * u, r.w -= side + 12 * u; }
                line(c.text("texto"), ink, r, Align::Center);
                break;
            }
            case Control::Switch: {
                fill(pressed ? t.pressed : t.control, s.all);
                const float h = 34 * u, w = 64 * u, x = s.all.x + s.all.w - w - 20 * u, y = s.all.y + (s.all.h - h) / 2, dot = h - 8 * u;
                line(c.text("texto"), ink, {s.all.x + 20 * u, s.all.y, std::max(x - s.all.x - 32 * u, 1.f), s.all.h});
                const bool lit = c.yes("ligado");
                brush.box(lit ? with(t.accent, on ? 1 : .4f) : with(t.quiet, .35f), x, y, w, h, h / 2, true);
                brush.symbol(Symbol::Disc, lit ? t.on_accent : t.text, lit ? x + w - dot - 4 * u : x + 4 * u, y + 4 * u, dot, dot);
                break;
            }
            case Control::Slider: {
                fill(pressed ? t.pressed : t.control, s.all);
                const Region k = all.track(s.all);
                const double from = c.number("de", 0), to = c.number("ate", 100), at = c.number("valor", from);
                const float part = float((at - from) / (to - from)), dot = 30 * u;
                line(c.text("texto"), ink, {s.all.x + 20 * u, s.all.y, std::max(k.x - s.all.x - 40 * u, 1.f), s.all.h});
                brush.box(with(t.quiet, .35f), k.x, k.y, k.w, k.h, k.h / 2, true), brush.box(with(t.accent, on ? 1 : .4f), k.x, k.y, std::max(k.w * part, k.h), k.h, k.h / 2, true);
                brush.symbol(Symbol::Disc, on ? t.text : t.quiet, k.x + k.w * part - dot / 2, k.y + k.h / 2 - dot / 2, dot, dot);
                std::string number = Value(at).write();
                std::replace(number.begin(), number.end(), '.', ',');
                line(number, ink, {k.x + k.w + dot / 2, s.all.y, std::max(s.all.x + s.all.w - k.x - k.w - dot / 2 - 16 * u, 1.f), s.all.h}, Align::Right);
                break;
            }
            case Control::Tabs: {
                const std::string chosen = c.text("escolhida");
                for (size_t i = 0; i < s.tabs.size(); i++) {
                    const auto& [id, r] = s.tabs[i];
                    const bool front = id == chosen || (chosen.empty() && i == 0);
                    if (front) fill(t.control, r);
                    line(screen.find(id)->text("texto"), front ? ink : t.quiet, within(r, 12), Align::Center);
                    if (front) brush.rect(t.accent, r.x + 16 * u, r.y + r.h - 5 * u, r.w - 32 * u, 5 * u);
                }
                break;
            }
            case Control::List: {
                fill(with(t.control, .55f), s.all);
                const auto items = c.items();
                const int chosen = int(c.number("escolhido")) - 1, at = o.rows.find(s.id)->second;
                const float rolled = o.rolled.find(s.id)->second;
                const size_t from = brush.quads.size();
                for (int i = int(rolled / s.row); i < int(items.size()) && float(i) * s.row - rolled < s.view.h; i++) {
                    const Region r{s.view.x, s.view.y + float(i) * s.row - rolled, s.view.w, s.row};
                    if (i == at && (focus || pressed)) fill(t.pressed, r);
                    if (i == chosen) brush.rect(t.accent, r.x + 6 * u, r.y + r.h * .2f, 5 * u, r.h * .6f);
                    line(items[size_t(i)], i == chosen ? t.accent : ink, within(r, 24));
                }
                brush.cut(from, s.view.x, s.view.y, s.view.w, s.view.h), thumb(s);
                break;
            }
            case Control::Tab: break;
        }
        if (focus) ring(s.all);
    }
};

void draw_screens(Brush& brush, Screens& screens) {
    screens.arrange();
    for (const Screens::Shown& o : screens.shown()) {
        const GameScreen* s = screens.find(o.name);
        if (!s) continue;
        Painter p{brush, screens, o, *s};
        const ScreenTheme& t = screens.theme;
        if (s->veil > 0 && s->grabs) brush.rect(with(t.veil, s->veil), 0, 0, brush.width, brush.height);
        for (const Screens::Spot& spot : o.spots) {
            const Control& c = *s->find(spot.id);
            const size_t from = brush.quads.size();
            if (spot.kind == Control::Box && c.yes("moldura", true) && spot.box < 0) brush.box(t.box, spot.all.x, spot.all.y, spot.all.w, spot.all.h, t.radius * p.u * 1.5f, true), brush.box(t.line, spot.all.x, spot.all.y, spot.all.w, spot.all.h, t.radius * p.u * 1.5f, false), p.thumb(spot);
            if (spot.box < 0 || spot.seen.h <= 0) continue;
            if (spot.kind == Control::Box && c.yes("moldura", true)) brush.box(t.line, spot.all.x, spot.all.y, spot.all.w, spot.all.h, t.radius * p.u, false);
            p.paint(spot, c);
            const Region& view = o.spots[size_t(spot.box)].view;
            const float ring = (o.spots[size_t(spot.box)].rolls() ? 4 : 6) * p.u;  // o anel do foco passa um pouco da borda
            brush.cut(from, view.x - ring, view.y - ring, view.w + 2 * ring, view.h + 2 * ring);
        }
    }
}
}  // namespace atelie
