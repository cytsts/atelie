// SPDX-License-Identifier: MIT
#include "atelie/focus.h"

#include <algorithm>
#include <utility>

namespace atelie {
static bool in_front(const Dock& dock, const std::string& panel) {
    const Dock::Pane* p = dock.pane(panel);
    return p && !p->tabs.empty() && p->tabs[size_t(p->active)] == panel;
}
Focus::Focus(std::vector<Desk> d) : desks(std::move(d)) {}
const Focus::Desk* Focus::desk_of(const std::string& panel) const {
    for (const Desk& d : desks) if (d.main == panel || std::find(d.helpers.begin(), d.helpers.end(), panel) != d.helpers.end()) return &d;
    return nullptr;
}
void Focus::touch(const Dock& dock, float x, float y) {
    for (const Dock::Pane& p : dock.panes()) if (p.all.has(x, y) && !p.tabs.empty())
        if (const std::string& panel = p.tabs[size_t(p.active)]; desk_of(panel)) touched = panel;
}
std::string Focus::owner(const Dock& dock) const {
    if (const Desk* d = desk_of(touched); d && in_front(dock, touched)) return d->main;
    for (const Desk& d : desks) if (in_front(dock, d.main)) return d.main;
    for (const Desk& d : desks) if (std::any_of(d.helpers.begin(), d.helpers.end(), [&](const std::string& panel) { return in_front(dock, panel); })) return d.main;
    return "";
}
}  // namespace atelie
