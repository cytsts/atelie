// SPDX-License-Identifier: MIT
#include "atelie/ask.h"

#include <algorithm>
#include <utility>

#include "atelie/text_keys.h"

namespace atelie {
constexpr float Letter = 20, Step = 28, Edge = 24, Tall = 38;
constexpr size_t Longest = 4096;                            // letras de um caminho

std::vector<std::string> wrap_text(Brush& brush, const std::string& text, float height, float width) {
    std::vector<std::string> lines;
    std::string line, word;
    const auto put = [&] {
        if (word.empty()) return;
        if (!line.empty() && brush.measure(line + " " + word, height).x > width) lines.push_back(std::exchange(line, {}));
        line += (line.empty() ? "" : " ") + std::exchange(word, {});
    };
    for (const char c : text) {
        if (c != ' ' && c != '\n') { word += c; continue; }
        put();
        if (c == '\n') lines.push_back(std::exchange(line, {}));
    }
    put();
    if (!line.empty()) lines.push_back(std::move(line));
    for (std::string& l : lines) l = brush.shorten(l, height, width);
    return lines;
}
void Ask::write(const std::vector<char32_t>& typed) {
    if (!now || !now->given) return;
    for (const char32_t c : typed) {
        std::string& s = now->field;
        if (std::exchange(marked, false)) { s.clear(); if (c == 8) continue; }
        if (c == 8) { while (!s.empty() && (s.back() & 0xC0) == 0x80) s.pop_back(); if (!s.empty()) s.pop_back(); }
        else if (c >= 32 && c != 127 && s.size() < Longest) put_letter(s, c);
    }
}
void Ask::paste(const std::string& text) {
    if (!now || !now->given) return;
    if (std::exchange(marked, false)) now->field.clear();
    for (const char c : text) if (static_cast<unsigned char>(c) >= 32 && now->field.size() < Longest) now->field += c;
}
void Ask::press(size_t button) {
    if (!now || button >= now->buttons.size()) return;
    Question q = std::move(*now);
    drop();
    if (button || !q.given) { if (q.buttons[button].act) q.buttons[button].act(); return; }
    q.why = q.given(q.field);
    if (!q.why.empty() && !now) now = std::move(q);
}
void Ask::tap(float x, float y) { for (size_t i = 0; i < spots.size(); i++) if (spots[i].has(x, y)) return press(i); }
void Ask::paint(Brush& brush, Rect window) {
    if (!now) return;
    const Style& style = brush.style;
    const float wide = std::min(window.w - 2 * Edge, 860.f), inside = wide - 2 * Edge;
    std::vector<std::string> lines = wrap_text(brush, now->text, Letter, inside), bad = wrap_text(brush, now->why, Letter, inside);
    spots.clear();
    float x = 0, y = 0;
    for (const Button& b : now->buttons) {                  // os botões, lado a lado, e na linha de baixo os que não couberem
        const float w = std::min(brush.measure(b.text, Letter).x + 32, inside);
        if (x > 0 && x + w > inside) x = 0, y += Tall + 10;
        spots.push_back({x, y, w, Tall}), x += w + 12;
    }
    const float field = now->given ? Tall + 14 : 0, below = y + Tall;
    const size_t fit = size_t(std::max(1.f, (window.h - 4 * Edge - field - below) / Step));
    if (lines.size() > fit) lines.resize(fit), lines.back() += " …";
    const float tall = 2 * Edge + float(lines.size() + bad.size()) * Step + 10 + field + below;
    const Rect box{window.x + (window.w - wide) / 2, window.y + std::max(0.f, (window.h - tall) / 2), wide, tall};
    brush.rect(with(style.background, .6f), window.x, window.y, window.w, window.h);
    brush.box(mix(style.background, style.text, .07f), box.x, box.y, box.w, box.h, 8, true), brush.outline(style.accent, box.x, box.y, box.w, box.h);
    float at = box.y + Edge;
    for (const std::string& l : lines) brush.text(l, style.text, box.x + Edge, at, Letter), at += Step;
    if (now->given) {
        std::string seen = now->field + "|";
        while (brush.measure(seen, Letter).x > inside - 20) { size_t n = 1; while (n < seen.size() && (seen[n] & 0xC0) == 0x80) n++; seen.erase(0, n); }  // o fim é o que se escreve
        brush.box(marked ? mix(style.background, style.accent, .45f) : mix(style.background, style.text, .16f), box.x + Edge, at + 2, inside, Tall, 5, true), brush.outline(style.accent, box.x + Edge, at + 2, inside, Tall);
        brush.text(seen, style.text, box.x + Edge + 10, at + 2 + (Tall - brush.measure(seen, Letter).y) / 2, Letter), at += field;
    }
    for (const std::string& l : bad) brush.text(l, hex(0xF0B060), box.x + Edge, at, Letter), at += Step;
    at += 10;
    for (size_t i = 0; i < spots.size(); i++) {
        Rect& r = spots[i];
        r.x += box.x + Edge, r.y += at;
        brush.box(mix(style.background, i ? style.text : style.accent, i ? .14f : .5f), r.x, r.y, r.w, r.h, 5, true);
        const std::string text = brush.shorten(now->buttons[i].text, Letter, r.w - 12);
        brush.text(text, style.text, r.x + r.w / 2, r.y + (r.h - brush.measure(text, Letter).y) / 2, Letter, Face::Body, Align::Center);
    }
}
}  // namespace atelie
