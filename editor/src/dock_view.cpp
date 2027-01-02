// SPDX-License-Identifier: MIT
#include "atelie/dock_view.h"

#include <algorithm>

namespace atelie {
void draw_dock(Brush& brush, const Dock& dock, const std::function<void(const std::string&, Rect)>& body, const std::vector<std::string>& bare) {
    constexpr float Letter = 17, Margin = 14;
    const Style& style = brush.style;
    const Color between = mix(style.background, hex(0x000000), .55f), strip = mix(style.background, style.text, .035f), inside = mix(style.background, style.text, .085f);
    const auto label = [&](const std::string& title, Color ink, Rect r) {  // à esquerda e no meio da altura, cortado se não couber
        const std::string fits = brush.shorten(title, Letter, r.w - 2 * Margin);
        brush.text(fits, ink, r.x + Margin, r.y + (r.h - brush.measure(fits, Letter).y) / 2, Letter);
    };
    for (const Dock::Pane& p : dock.panes()) {
        brush.rect(strip, p.bar.x, p.bar.y, p.bar.w, p.bar.h);
        if (p.tabs.empty() || std::find(bare.begin(), bare.end(), p.tabs[size_t(p.active)]) == bare.end()) brush.rect(inside, p.body.x, p.body.y, p.body.w, p.body.h);
        for (int i = 0; i < int(p.tabs.size()); i++) {
            const Rect tab = p.tab(i);
            const bool front = i == p.active;
            if (front) brush.rect(inside, tab.x, tab.y, tab.w, tab.h), brush.rect(style.accent, tab.x, tab.y, tab.w, 2);
            if (tab.w > 2 * Margin + Letter) label(dock.title(p.tabs[size_t(i)]), with(style.text, front ? 1 : .55f), tab);
        }
        if (body && !p.tabs.empty() && p.body.w > 0 && p.body.h > 0) body(p.tabs[size_t(p.active)], p.body);
    }
    for (const Dock::Divider& d : dock.dividers()) brush.rect(between, d.rect.x, d.rect.y, d.rect.w, d.rect.h);
    if (dock.carried().empty()) return;
    if (const Dock::Drop& to = dock.aim(); to.valid) {      // onde ele cai se for solto agora
        brush.rect(with(style.accent, .28f), to.rect.x, to.rect.y, to.rect.w, to.rect.h);
        brush.outline(style.accent, to.rect.x, to.rect.y, to.rect.w, to.rect.h);
    }
    const std::string& title = dock.title(dock.carried());  // o nome dele vai junto do ponteiro
    const Rect tag = {dock.pointer_x + 16, dock.pointer_y + 16, brush.measure(title, Letter).x + 2 * Margin, 32};
    brush.box(mix(style.background, style.accent, .45f), tag.x, tag.y, tag.w, tag.h, 6, true), label(title, style.text, tag);
}
}  // namespace atelie
