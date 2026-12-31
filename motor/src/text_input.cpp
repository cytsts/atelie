// SPDX-License-Identifier: MIT
#include "atelie/text_input.h"

#ifndef __ANDROID__
#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>
#endif

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

void inputGetCharInput(char32_t** letters, uint32_t* count);  // do motor

namespace atelie {
char32_t TextInput::combine(char32_t accent, char32_t c) {
    static const struct { char32_t accent; const char32_t *from, *to; } all[] = {
        {U'´', U"aeiouycAEIOUYC", U"áéíóúýçÁÉÍÓÚÝÇ"}, {U'`', U"aeiouAEIOU", U"àèìòùÀÈÌÒÙ"}, {U'^', U"aeiouAEIOU", U"âêîôûÂÊÎÔÛ"}, {U'~', U"aonAON", U"ãõñÃÕÑ"}, {U'¨', U"aeiouyAEIOU", U"äëïöüÿÄËÏÖÜ"}};
    for (auto& t : all) if (t.accent == accent) for (int i = 0; t.from[i]; i++) if (t.from[i] == c) return t.to[i];
    return c;
}
std::vector<char32_t> TextInput::decode(const std::string& s) {
    std::vector<char32_t> r;
    for (size_t i = 0; i < s.size();) {
        const auto c = uint8_t(s[i]);
        const size_t n = c < 0x80 ? 1 : c >> 5 == 6 ? 2 : c >> 4 == 14 ? 3 : c >> 3 == 30 ? 4 : 0;
        char32_t v = n == 1 ? c : n == 2 ? c & 31u : n == 3 ? c & 15u : c & 7u;
        bool whole = n && i + n <= s.size();
        for (size_t k = 1; whole && k < n; k++) whole = (uint8_t(s[i + k]) & 0xC0) == 0x80, v = v << 6 | (uint8_t(s[i + k]) & 63u);
        r.push_back(whole ? v : c), i += whole ? n : 1;
    }
    return r;
}
std::vector<char32_t> TextInput::read([[maybe_unused]] _XDisplay* d) {
#ifndef __ANDROID__
    char now[32] = {};
    if (d) {
        XQueryKeymap(d, now);
        XkbStateRec e = {};
        bool asked = false;
        for (int k = 8; k < 256; k++) {
            if (!(now[k / 8] >> (k % 8) & 1) || (before[k / 8] >> (k % 8) & 1)) continue;
            if (!asked) XkbGetState(d, XkbUseCoreKbd, &e), asked = true;
            switch (XkbKeycodeToKeysym(d, KeyCode(k), e.group, e.mods & ShiftMask ? 1 : 0)) {
                case XK_dead_acute: accent = U'´'; break;
                case XK_dead_grave: accent = U'`'; break;
                case XK_dead_circumflex: accent = U'^'; break;
                case XK_dead_tilde: accent = U'~'; break;
                case XK_dead_diaeresis: accent = U'¨'; break;
                default: break;
            }
        }
        memcpy(before, now, sizeof before);
    }
#endif
    char32_t* b = nullptr;
    uint32_t n = 0;
    inputGetCharInput(&b, &n);
    std::string bytes;
    for (uint32_t i = 0; i < n; i++) bytes += char(b[i] & 255);
    auto r = decode(bytes);
    return compose(std::move(r));
}

std::vector<char32_t> TextInput::compose(std::vector<char32_t> r) {
    std::erase_if(r, [&](char32_t c) { return accent && c == accent; });  // a tecla morta também chega como letra
    for (auto& c : r) if (accent && c >= 32) c = c == 32 ? accent : combine(accent, c), accent = 0;
    return r;
}

#ifdef __ANDROID__                                          // a área de cópia do Android só se alcança por Java: ainda não
std::string read_clipboard() { return {}; }
bool write_clipboard(const std::string&) { return false; }
#else
static bool on_wayland() { const char* w = getenv("WAYLAND_DISPLAY"); return w && *w; }
std::string read_clipboard() {
    std::string s;
    FILE* f = popen(on_wayland() ? "timeout 2 wl-paste -n 2>/dev/null || timeout 2 xclip -selection clipboard -o 2>/dev/null" : "timeout 2 xclip -selection clipboard -o 2>/dev/null", "r");
    if (!f) return s;
    char b[256];
    for (size_t n; s.size() < 4096 && (n = fread(b, 1, sizeof b, f));) s.append(b, n);
    pclose(f);
    return s;
}
bool write_clipboard(const std::string& s) {
    FILE* f = popen(on_wayland() ? "wl-copy >/dev/null 2>&1" : "xclip -selection clipboard >/dev/null 2>&1", "w");
    if (!f) return false;
    const bool done = fwrite(s.data(), 1, s.size(), f) == s.size();
    return pclose(f) == 0 && done;
}
#endif
}  // namespace atelie
