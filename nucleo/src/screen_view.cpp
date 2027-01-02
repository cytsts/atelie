// SPDX-License-Identifier: MIT
#include "atelie/screen_view.h"

#include <algorithm>

namespace atelie {
ScreenSpace screen_space(Brush& brush, Region safe, float mm) {
    const float s = brush.scale;
    return {brush.width, brush.height, {safe.x / s, safe.y / s, safe.w / s, safe.h / s}, s, mm / s, [&brush](const std::string& t, float h) { const auto m = brush.measure(t, h); return Vec2{m.x, m.y}; }};
}

namespace {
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
    void ring(const Region& r, Color c, float width, bool inward = false) {  // encostado na borda, por fora ou por dentro
        for (float i = 0, k = 0; i < width * u * brush.scale; i++, k = (inward ? -i : i) / brush.scale) brush.box(c, r.x - k, r.y - k, r.w + 2 * k, r.h + 2 * k, std::max(t.radius * u + k, 0.f), false);
    }
    // A figura do campo `figura`, com o recorte. Falso se não há.
    bool picture(const Control& c, const Region& r, float alpha = 1) {
        const Value* v = c.find("figura");
        const auto* name = v ? v->as<std::string>() : nullptr;
        std::optional<ScreenPicture> f;
        if (name && !name->empty() && all.figure) f = all.figure(*name);
        else if (v && !name) f = ScreenPicture{int(c.number("figura")), {}};
        if (!f || !brush.has_picture(f->picture)) return false;
        const auto whole = brush.picture_size(f->picture);
        Brush::Cut& cut = f->cut;
        if (cut.w <= 0) cut.w = int(whole.x) - cut.x;
        if (cut.h <= 0) cut.h = int(whole.y) - cut.y;
        if (cut.x < 0 || cut.y < 0 || cut.w <= 0 || cut.h <= 0 || cut.x + cut.w > int(whole.x) || cut.y + cut.h > int(whole.y)) return false;
        if (const Value* w = c.find("recorte")) if (const auto* k = w->as<Value::Numbers>(); k && k->size() == 4) {
            const Brush::Cut in{int((*k)[0]), int((*k)[1]), int((*k)[2]), int((*k)[3])};
            if (in.x + in.w > cut.w || in.y + in.h > cut.h) return false;  // fora da folha, ou do pedaço que quem hospeda deu
            cut = {cut.x + in.x, cut.y + in.y, in.w, in.h};
        }
        brush.picture(f->picture, r.x, r.y, r.w, r.h, false, alpha, f->cut);
        return true;
    }
    // Uma imagem, ou um botão-figura: a figura inteira, o texto por cima e as marcas.
    void figure(const Screens::Spot& s, const Control& c, bool faded, bool pressed) {
        const size_t from = brush.quads.size();
        if (!picture(c, s.all)) {
            const Value* v = c.find("figura");
            if (const std::string name = c.number("figura") > 0 ? v->write() : c.text("figura"); !name.empty()) fill(t.control, s.all), line(name, t.quiet, within(s.all, 4), Align::Center, t.small * u);  // a que não há diz o nome
            else if (s.kind == Control::Figure) fill(t.control, s.all);
        }
        if (pressed) fill(with(t.pressed, .4f), s.all);
        if (c.yes("destaque")) fill(with(t.hint, .4f), s.all);
        if (const std::string text = all.say(c.text("texto")); !text.empty()) {  // do tamanho da figura, e menor se não couber
            const float room = s.all.w * .85f, letter = std::min(s.all.w, s.all.h) * .45f, wide = brush.measure(text, letter).x, fits = std::max(wide > room ? letter * room / wide : letter, t.small * u * .6f);
            const std::string shown = brush.shorten(text, fits, room);
            brush.text(shown, t.text, s.all.x + s.all.w / 2, s.all.y + (s.all.h - brush.measure(shown, fits).y) / 2, fits, Face::Body, Align::Center, true);
        }
        if (faded) for (size_t i = from; i < brush.quads.size(); i++) for (int k = 0; k < 3; k++) brush.quads[i].color[k] *= .45f;  // escura, e não transparente: na mão, não mostra a carta de baixo
        if (c.yes("escolhido")) ring(s.all, t.chosen, 6, true);
    }
    void fill(Color c, const Region& r) { brush.box(c, r.x, r.y, r.w, r.h, t.radius * u, true); }
    Region within(const Region& r, float side) const { return {r.x + side * u, r.y, std::max(r.w - 2 * side * u, 1.f), r.h}; }
    void thumb(const Screens::Spot& s) {                    // quanto falta para rolar
        if (!s.rolls()) return;
        const float w = 6 * u, x = s.view.x + s.view.w + (s.kind == Control::Box ? t.pad * u / 2 : -w * 2), high = std::max(s.view.h * s.view.h / s.content, 24 * u), rolled = o.rolled.find(s.id)->second;
        brush.box(with(t.quiet, .25f), x - w / 2, s.view.y, w, s.view.h, w / 2, true);
        brush.box(with(t.quiet, .8f), x - w / 2, s.view.y + (s.view.h - high) * rolled / (s.content - s.view.h), w, high, w / 2, true);
    }

    bool focused(const Screens::Spot& s) const { return all.focused() == &o && o.focus == s.id; }
    bool main(const Control& c) const {                     // o botão principal: o primeiro com `destaque` que pode ser usado
        for (const Control& k : screen.controls()) if (k.kind == Control::Button && k.yes("destaque") && k.on()) return &k == &c;
        return false;
    }
    void paint(const Screens::Spot& s, const Control& c) {
        const bool on = c.on(), pressed = all.is_pressed(o, s.id), focus = focused(s);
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
            case Control::Picture: case Control::Figure: figure(s, c, c.acts() && !on, pressed); break;
            case Control::Button: {
                const bool first = main(c);
                fill(first ? with(t.accent, pressed ? .75f : 1) : on ? pressed ? t.pressed : t.control : with(t.control, .5f), s.all);
                Region r = within(s.all, 20);
                if (const float side = s.all.h * .7f; picture(c, {r.x, r.y + (r.h - side) / 2, side, side}, on ? 1 : .4f)) r.x += side + 12 * u, r.w -= side + 12 * u;
                const std::string words = all.say(c.text("texto"));
                const float letter = t.body * u, wide = brush.measure(words, letter).x;
                line(words, first ? t.on_accent : ink, r, Align::Center, wide > r.w ? std::max(letter * r.w / wide * .98f, t.small * u) : letter);  // a letra encolhe um pouco antes de o texto ser cortado
                break;
            }
            case Control::Switch: {
                fill(pressed ? t.pressed : t.control, s.all);
                const float h = 34 * u, w = 64 * u, x = s.all.x + s.all.w - w - 20 * u, y = s.all.y + (s.all.h - h) / 2, dot = h - 8 * u;
                line(all.say(c.text("texto")), ink, {s.all.x + 20 * u, s.all.y, std::max(x - s.all.x - 32 * u, 1.f), s.all.h});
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
                line(all.say(c.text("texto")), ink, {s.all.x + 20 * u, s.all.y, std::max(k.x - s.all.x - 40 * u, 1.f), s.all.h});
                brush.box(with(t.quiet, .35f), k.x, k.y, k.w, k.h, k.h / 2, true), brush.box(with(t.accent, on ? 1 : .4f), k.x, k.y, std::max(k.w * part, k.h), k.h, k.h / 2, true);
                brush.symbol(Symbol::Disc, on ? t.text : t.quiet, k.x + k.w * part - dot / 2, k.y + k.h / 2 - dot / 2, dot, dot);
                std::string number = Value(at).write();
                std::replace(number.begin(), number.end(), '.', ',');
                line(number, ink, {k.x + k.w + dot / 2, s.all.y, std::max(s.all.x + s.all.w - k.x - k.w - dot / 2 - 16 * u, 1.f), s.all.h}, Align::Right);
                break;
            }
            case Control::Tabs: {
                for (size_t i = 0; i < s.tabs.size(); i++) {
                    const auto& [id, r] = s.tabs[i];
                    const bool front = id == s.front;
                    if (front) fill(t.control, r);
                    line(all.say(screen.find(id)->text("texto")), front ? ink : t.quiet, within(r, 12), Align::Center);
                    if (front) brush.rect(t.accent, r.x + 16 * u, r.y + r.h - 5 * u, r.w - 32 * u, 5 * u);
                }
                break;
            }
            case Control::List: {
                fill(with(t.control, .55f), s.all);
                const auto& items = c.items();
                const int chosen = int(c.number("escolhido")) - 1, at = o.rows.find(s.id)->second;
                const float rolled = o.rolled.find(s.id)->second;
                const size_t from = brush.quads.size();
                for (int i = int(rolled / s.row); i < int(items.size()) && float(i) * s.row - rolled < s.view.h; i++) {
                    const Region r{s.view.x, s.view.y + float(i) * s.row - rolled, s.view.w, s.row};
                    if (i == at && (focus || pressed)) fill(t.pressed, r);
                    if (i == chosen) brush.rect(t.accent, r.x + 6 * u, r.y + r.h * .2f, 5 * u, r.h * .6f);
                    if (size_t(i) >= s.lines.size()) { line(all.say(items[size_t(i)]), i == chosen ? t.accent : ink, within(r, 24)); continue; }
                    const std::string& text = s.lines[size_t(i)];
                    const float high = brush.measure("A", s.letter).y;
                    float y = r.y + (r.h - high * float(1 + std::count(text.begin(), text.end(), '\n'))) / 2;
                    for (size_t at_letter = 0; at_letter <= text.size(); y += high) { const size_t end = std::min(text.find('\n', at_letter), text.size()); brush.text(text.substr(at_letter, end - at_letter), i == chosen ? t.accent : ink, r.x + 24 * u, y, s.letter); at_letter = end + 1; }
                }
                brush.cut(from, s.view.x, s.view.y, s.view.w, s.view.h), thumb(s);
                break;
            }
            case Control::Tab: case Control::Grid: case Control::Row: break;
        }
    }
};
}

void draw_screens(Brush& brush, Screens& screens) {
    screens.arrange();
    for (const Screens::Shown& o : screens.shown()) {
        const GameScreen* s = screens.find(o.name);
        if (!s) continue;
        Painter p{brush, screens, o, *s};
        const ScreenTheme& t = screens.theme;
        if (s->veil > 0 && s->grabs) brush.rect(with(t.veil, s->veil), 0, 0, brush.width, brush.height);
        const auto cut = [&](size_t from, const Screens::Spot& spot) {
            const Screens::Spot& box = o.spots[size_t(spot.box)];
            const float ring = (box.rolls() ? 4 : 6) * p.u;  // o anel do foco passa um pouco da borda
            brush.cut(from, box.view.x - ring, box.view.y - ring, box.view.w + 2 * ring, box.view.h + 2 * ring);
        };
        for (const Screens::Spot& spot : o.spots) {
            const Control& c = *s->find(spot.id);
            const size_t from = brush.quads.size();
            if (spot.kind == Control::Box && c.yes("moldura", true) && spot.box < 0) brush.box(t.box, spot.all.x, spot.all.y, spot.all.w, spot.all.h, t.radius * p.u * 1.5f, true), brush.box(t.line, spot.all.x, spot.all.y, spot.all.w, spot.all.h, t.radius * p.u * 1.5f, false), p.thumb(spot);
            if (spot.box < 0 || spot.seen.h <= 0) continue;
            if (spot.kind == Control::Box && c.yes("moldura", true)) brush.box(t.line, spot.all.x, spot.all.y, spot.all.w, spot.all.h, t.radius * p.u, false);
            p.paint(spot, c), cut(from, spot);
        }
        // O anel do foco por último: na grade e na mão, a vizinha o cobriria.
        for (const Screens::Spot& spot : o.spots) if (p.focused(spot) && spot.box >= 0 && spot.seen.h > 0) { const size_t from = brush.quads.size(); p.ring(spot.all, p.main(*s->find(spot.id)) ? t.text : t.accent, 4), cut(from, spot); }
    }
}
}  // namespace atelie
