// SPDX-License-Identifier: MIT
#include "atelie/log_desk.h"

#include <algorithm>
#include <cstdint>

namespace atelie {
static std::string lower(std::string s) {                   // as do alfabeto e as acentuadas do português, que em UTF-8 são C3 80 a C3 9E
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] >= 'A' && s[i] <= 'Z') s[i] = char(s[i] + 32);
        else if (uint8_t(s[i]) == 0xC3 && i + 1 < s.size()) { if (const auto next = uint8_t(s[++i]); next >= 0x80 && next <= 0x9E && next != 0x97) s[i] = char(next + 32); }
    }
    return s;
}
bool LogDesk::passes(const Row& r) const { return kinds[r.what.kind] && (low.empty() || lower(r.what.text).find(low) != std::string::npos || lower(r.what.file).find(low) != std::string::npos); }
void LogDesk::add(LogLine l) {
    if (!rows.empty()) if (Row& last = rows.back(); last.what.kind == l.kind && last.what.line == l.line && last.what.text == l.text && last.what.file == l.file) { last.times++; return; }
    counts[l.kind]++, rows.push_back({std::move(l)});
    if (passes(rows.back())) shown.push_back(gone + rows.size() - 1);
    if (rows.size() <= Most) return;
    counts[rows.front().what.kind]--, rows.pop_front();
    if (!shown.empty() && shown.front() == gone) shown.pop_front();
    gone++;
}
void LogDesk::clear() { gone += rows.size(), rows.clear(), shown.clear(), counts = {}, chosen = 0, follows = true; }
void LogDesk::sift() {
    shown.clear();
    for (size_t i = 0; i < rows.size(); i++) if (passes(rows[i])) shown.push_back(gone + i);
}
void LogDesk::search(const std::string& text) { if (text != wanted) wanted = text, low = lower(text), sift(); }
void LogDesk::toggle(LogLine::Kind k) { kinds[k] = !kinds[k], sift(); }
void LogDesk::fits(size_t lines) { fit = std::max<size_t>(lines, 1); }
size_t LogDesk::top() const {
    const size_t last = size() > fit ? size() - fit : 0;
    return follows ? last : std::min(last, size_t(std::lower_bound(shown.begin(), shown.end(), held) - shown.begin()));
}
void LogDesk::scroll(long by) {
    const size_t last = size() > fit ? size() - fit : 0, to = size_t(std::clamp(long(top()) + by, 0L, long(last)));
    follows = to == last;
    if (!follows) held = shown[to];
}
}  // namespace atelie
