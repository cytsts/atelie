// SPDX-License-Identifier: MIT
#include "atelie/flat_view.h"

#include <algorithm>
#include <cmath>

#include "Common_3/Graphics/Interfaces/IGraphics.h"

namespace atelie {
constexpr float Letter = 15, Small = 13;
static const Color Warning = hex(0xF0B060), Frame = hex(0xFFE060);

void FlatView::show(Rect body, Brush& brush, const Scene* playing) {
    const float s = scale = brush.scale, x = std::round(body.x * s), y = std::round(body.y * s);
    canvas = {x, y, std::round((body.x + body.w) * s) - x, std::round((body.y + body.h) * s) - y};
    desk->resize(int(canvas.w), int(canvas.h)), canvas.w = float(desk->width), canvas.h = float(desk->height);
    desk->unit = s, desk->wide = [&brush](const std::string& text) { return brush.measure(text, Small).x; };
    if (canvas.w < 1 || canvas.h < 1) return;
    desk->show(playing), desk->stage.upload(on_gpu);
    desk->stage.sprites.arrange(desk->stage.camera, on_gpu.sheets, desk->width, desk->height);
}
void FlatView::pull(bool held, std::optional<Vec2> at) {
    if (!held || !at) return pulled.reset();
    if (pulled) desk->pan({at->x - pulled->x, at->y - pulled->y}), pulled = at;
    else if (on_canvas(*at)) pulled = at;
}
std::string FlatView::create(Arrange& arrange, size_t offer, Vec2 at) const {
    const auto p = on_canvas(at);
    return p ? arrange.create(offer, desk->spot(*p)) : "aponte para dentro da vista";
}
void FlatView::keys(const Keyboard& k, float seconds, std::optional<Vec2> pointer) {
    FlatDesk& d = *desk;
    if (const int turn = int(k.down(MOUSE_WHEEL_UP)) - int(k.down(MOUSE_WHEEL_DOWN)); turn) if (const auto at = pointer ? on_canvas(*pointer) : Vec2{canvas.w / 2, canvas.h / 2}) d.zoom(turn, *at);
    if (k.down(K_LCTRL) || k.down(K_RCTRL)) return;
    if (k.pressed(K_F)) d.look_at();
    if (k.pressed(K_C)) d.look_as_game();
    if (k.pressed(K_G)) d.grid = !d.grid;
    if (k.pressed(K_M)) d.named = !d.named;
    const auto held = [&](InputEnum one, InputEnum other) { return float(k.down(one) || k.down(other)); };
    const float pace = 600 * scale * seconds;
    d.pan({(held(K_A, K_LEFTARROW) - held(K_D, K_RIGHTARROW)) * pace, (held(K_W, K_UPARROW) - held(K_S, K_DOWNARROW)) * pace});
}
void FlatView::draw(Cmd* cmd, int frame, int width, int height) {
    if (canvas.w < 1 || canvas.h < 1) return;
    cmdSetViewport(cmd, canvas.x, canvas.y, canvas.w, canvas.h, 0, 1), cmdSetScissor(cmd, uint32_t(canvas.x), uint32_t(canvas.y), uint32_t(canvas.w), uint32_t(canvas.h));
    on_gpu.draw(cmd, frame, desk->stage.sprites, desk->width, desk->height);
    cmdSetViewport(cmd, 0, 0, float(width), float(height), 0, 1), cmdSetScissor(cmd, 0, 0, uint32_t(width), uint32_t(height));
}
void FlatView::paint(Brush& brush, const Arrange& arrange, bool playing, bool placing) const {
    if (canvas.w < 1 || canvas.h < 1) return;
    const FlatDesk& d = *desk;
    const Style& style = brush.style;
    const Rect c{canvas.x / scale, canvas.y / scale, canvas.w / scale, canvas.h / scale};
    const auto point = [&](Vec2 p) { return Vec2{c.x + p.x / scale, c.y + p.y / scale}; };
    const auto line = [&](Vec2 a, Vec2 b, Color ink, float thick) { if (a = point(a), b = point(b); clip(c, a, b)) brush.stroke(ink, a.x, a.y, b.x, b.y, thick); };
    const auto ring = [&](const FlatDesk::Corners& q, Color ink, float thick) { for (size_t i = 0; i < 4; i++) line(q[i], q[(i + 1) % 4], ink, thick); };
    const auto inside = [&](Rect r) { return r.x >= c.x && r.y >= c.y && r.x + r.w <= c.x + c.w && r.y + r.h <= c.y + c.h; };
    float y = c.y + 12;
    const auto warn = [&](const std::string& text) { if (c.h > 120) brush.text(brush.shorten(text, Letter, c.w - 28), Warning, c.x + 14, y, Letter, Face::Body, Align::Left, true), y += Letter + 6; };
    if (!playing) {
        for (const FlatDesk::Line& l : d.grid_lines()) {
            const Color ink = with(hex(0xFFFFFF), l.strong ? .3f : .14f);
            if (l.upright) brush.vline(ink, c.x + l.at / scale, c.y, c.h); else brush.hline(ink, c.x, c.y + l.at / scale, c.w);
        }
        const auto [low, high] = d.game_frame();
        ring({low, Vec2{high.x, low.y}, high, Vec2{low.x, high.y}}, with(Frame, .8f), 1);
        for (const FlatDesk::Mark& m : d.marks()) {
            const Rect r{c.x + m.box.x / scale, c.y + m.box.y / scale, m.box.w / scale, m.box.h / scale};
            if (!inside(r)) continue;
            const bool chosen = m.id == arrange.chosen;
            if (!chosen) for (const auto& area : d.outlines(m.id)) ring(area, with(Frame, .45f), 1);
            brush.box(with(chosen ? style.accent : style.background, chosen ? .8f : .6f), r.x, r.y, r.w, r.h, 3, true);
            brush.diamond(m.kind == "gatilho" ? hex(0x50C8FF) : m.kind == "som" ? hex(0x7CC04B) : m.kind == "script" ? hex(0xC080F0) : Frame, r.x + 7, r.y + r.h / 2, 9);
            brush.text(m.text, style.text, r.x + 18, r.y + (r.h - brush.measure(m.text, Small).y) / 2, Small);
        }
        for (const auto& area : d.outlines(arrange.chosen)) ring(area, style.accent, 2);
        if (const auto k = d.knob()) {
            const Vec2 p = point(*k);
            line(d.pivot(), *k, with(style.accent, .7f), 2);
            if (inside({p.x - 9, p.y - 9, 18, 18})) brush.symbol(Symbol::Disc, style.accent, p.x - 9, p.y - 9, 18, 18), brush.symbol(Symbol::Ring, style.text, p.x - 9, p.y - 9, 18, 18);
        }
        for (size_t i = 0; i < arrange.flaws.size() && i < 3; i++) warn(arrange.flaws[i].say());
    }
    for (size_t i = 0; i < d.stage.troubles.size() && i < 3; i++) warn(d.stage.troubles[i]);
    if (d.stage.sprites.only_middle) warn("De tão longe, só o meio do mapa aparece. Aproxime com a roda para ver o resto.");
    const char* const hint = playing ? "" : placing ? "[Clique] põe a peça  [Esc] desistir"
                             : arrange.chosen.empty() ? "[Clique] escolher  [Arrastar] andar  [Roda] aproximar  [F] enquadrar  [C] ver como o jogo  [G] grade  [M] marcas"
                             : "[Arrastar] mover  [Bolinha] girar  [Ctrl] soltar da grade  [Shift] andar  [Del] apagar  [Ctrl] [D] duplicar  [F] enquadrar";
    if (c.h > 120 && brush.measure_phrase(hint, Letter) < c.w - 28) brush.phrase(hint, with(style.text, .85f), c.x + 14, c.y + c.h - 22, Letter, Align::Left, true);
}
}  // namespace atelie
